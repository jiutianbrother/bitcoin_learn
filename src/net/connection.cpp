#include "net/connection.h"

#include "env.h"
#include "net/message.h"
#include "net/node_manager.h"
#include "utils/log.h"
#include "utils/random.h"

#define LOG_TAG "Connection"

Connection::Connection(const Address& remote, asio::io_context& ctx,
    DisconnectCallback callback)
    : ctx_(ctx)
    , remote_(remote)
    , disconnCb_(callback)
{
    auto strand = asio::make_strand(ctx_.get_executor());
    socket_ = std::make_unique<tcp::socket>(strand);

    pingTimeout_ = std::make_unique<asio::steady_timer>(ctx_);
    pingInterval_ = std::make_unique<asio::steady_timer>(ctx_);

    InitMessageProcMap();
}

Connection::~Connection()
{
    LOGI(LOG_TAG) << "Connection(" + GetConnectionInfo() << ") destroyed";
}

void Connection::Connect()
{
    auto& env = Enviroment::GetInstance();
    auto&& peer = remote_.ToAsioAddress();
    tcp::endpoint ep(peer, env.SERVICE_PORT);

    auto weak = weak_from_this();
    socket_->async_connect(ep, [weak](const boost_ec& error) {
        auto self = weak.lock();
        if (!self) {
            LOGE(LOG_TAG) << "Connection is destroy";
            return;
        }
        self->OnConnectDone(error);
    });
    LOGD(LOG_TAG) << "Start setup connection with: " << peer;
}

void Connection::OnConnectDone(const boost_ec& error)
{
    if (error) {
        std::string msg = error.message();
        LOGE(LOG_TAG) << "Connection(" << GetConnectionInfo() << ") failed, ec: "
            << error.value() << ", msg: " << msg;
        disconnCb_(shared_from_this(), msg);
        return;
    }
    LOGI(LOG_TAG) << "Connection(" << GetConnectionInfo() << ") success";

    boost::system::error_code ec;
    auto ep = socket_->local_endpoint(ec);
    if (ec) {
        LOGE(LOG_TAG) << "Get local ep failed, ec: " << ec.value() << ", msg: " << ec.message();
        return;
    }
    local_ = ep.address();
    LOGI(LOG_TAG) << "Connection used local address: " << local_;

    sendVersionNonce_ = GenerateNonce();

    /* Start receive data */
    RecvSome();

    Handshake();
}

uint64_t Connection::GenerateNonce()
{
    return Random::GetInstance().GetUniformRandom<uint64_t>();
}

void Connection::Handshake()
{
    VersionMsg version;
    auto buf = version.Build(*this);
    if (!buf) {
        return;
    }
    obuf_.AddBuf(buf);
    SendSome();
}

void Connection::SendSome()
{
    if (isSending_) {
        return;
    }

    auto buf = obuf_.GetBuf();
    if (!buf) {
        return;
    }
    auto weak = weak_from_this();
    socket_->async_send(boost::asio::buffer(buf->data(), buf->size()),
        [weak](const boost_ec& error, std::size_t byteSize) {
            auto self = weak.lock();
            if (!self) {
                LOGE(LOG_TAG) << "When send some data, connection is destroy. msg: "
                    << error.message() << ", bytes: " << byteSize;
                return;
            }
            self->OnSendDataDone(error, byteSize);
    });
    isSending_ = true;
}

void Connection::OnSendDataDone(const boost_ec& error, std::size_t byteSize)
{
    if (error) {
        std::string msg = error.message();
        LOGE(LOG_TAG) << "Send data on Connection(" << GetConnectionInfo() << ") failed, ec: "
            << error.value() << ", msg: " << msg;
        disconnCb_(shared_from_this(), msg);
        return;
    }
    // LOGD(LOG_TAG) << "Send data on Connection(" << GetConnectionInfo() << ") success, byteSize:" << byteSize;
    
    auto size = obuf_.Size();
    obuf_.Consume(byteSize);
    // LOGD(LOG_TAG) << "Count before: " << size << ", after: " << obuf_.Size();

    isSending_ = false;
    SendSome();
}

void Connection::RecvSome()
{
    auto &env = Enviroment::GetInstance();
    auto buf = std::make_shared<Buffer::Buf>();
    buf->resize(env.SOCKET_OBUF_SIZE);
    auto weak = weak_from_this();
    socket_->async_receive(asio::buffer(buf->data(), buf->capacity()),
        [weak, buf](const boost_ec& error, std::size_t byteSize) {
            auto self = weak.lock();
            if (!self) {
                LOGE(LOG_TAG) << "When recv some data, connection is destroy. msg: "
                    << error.message() << ", bytes: " << byteSize;
                return;
            }
            self->OnRecvData(error, buf, byteSize);
        });
}

void Connection::OnRecvData(const boost_ec& ec,
    std::shared_ptr<Buffer::Buf> buf, std::size_t byteSize)
{
    if (ec) {
        std::string msg = ec.message();
        LOGE(LOG_TAG) << "Recv data on Connection(" << GetConnectionInfo()
            << ") failed, ec: " << ec.value() << ", msg: " << msg;
        disconnCb_(shared_from_this(), msg);
        return;
    }

    // LOGD(LOG_TAG) << "Recv data on Connection(" << GetConnectionInfo() << "), byteSize: " << byteSize;
    buf->resize(byteSize);
    ibuf_.AddBuf(buf);

    /* Try process complete message */
    ProcessMessage();

    /* Read data continue */
    RecvSome();
}

void Connection::ProcessMessage()
{
    bool shouldContinue = true;
    while (shouldContinue) {
        auto msg = Message::ParseMessage(ibuf_, shouldContinue);
        if (!msg) {
            continue;
        }
        auto it = msgProcMap_.find(static_cast<uint32_t>(msg->Type()));
        if (it == msgProcMap_.end()) {
            LOGE(LOG_TAG) << "Recv unsupport msg, type: " << static_cast<uint32_t>(msg->Type());
            continue;
        }
        it->second(msg);
    }
}

void Connection::InitMessageProcMap()
{
    msgProcMap_[static_cast<uint32_t>(MessageType::VERSION)] = [this](std::shared_ptr<Message>& msg) {
        this->OnRecvVersionMsg(msg);
    };
    msgProcMap_[static_cast<uint32_t>(MessageType::VERACK)] = [this](std::shared_ptr<Message>& msg) {
        this->OnRecvVerackMsg(msg);
    };
    msgProcMap_[static_cast<uint32_t>(MessageType::PING)] = [this](std::shared_ptr<Message>& msg) {
        this->OnRecvPingMsg(msg);
    };
    msgProcMap_[static_cast<uint32_t>(MessageType::PONG)] = [this](std::shared_ptr<Message>& msg) {
        this->OnRecvPongMsg(msg);
    };
    msgProcMap_[static_cast<uint32_t>(MessageType::GETADDR)] = [this](std::shared_ptr<Message>& msg) {
        this->OnRecvGetAddrMsg(msg);
    };
    msgProcMap_[static_cast<uint32_t>(MessageType::ADDR)] = [this](std::shared_ptr<Message>& msg) {
        this->OnRecvAddrMsg(msg);
    };
    msgProcMap_[static_cast<uint32_t>(MessageType::ADDRV2)] = [this](std::shared_ptr<Message>& msg) {
        this->OnRecvAddrMsg(msg);
    };
    msgProcMap_[static_cast<uint32_t>(MessageType::SENDADDRV2)] = [this](std::shared_ptr<Message>& msg) {
        this->OnRecvSendAddrV2Msg(msg);
    };
}

void Connection::OnRecvVersionMsg(std::shared_ptr<Message>& msg)
{
    LOGD(LOG_TAG) << "Recv version msg on Connection(" << GetConnectionInfo() << ")";
    isRecvVersion = true;

    VerackMsg verack;
    auto buf = verack.Build(*this);
    if (!buf) {
        return;
    }
    obuf_.AddBuf(buf);
    SendSome();
    LOGD(LOG_TAG) << "Send verack msg on Connection(" << GetConnectionInfo() << ")";

    OnHandshakeSuccess();
}

void Connection::OnRecvVerackMsg(std::shared_ptr<Message>& msg)
{
    LOGD(LOG_TAG) << "Recv verack msg on Connection(" << GetConnectionInfo() << ")";
    isRecvVerack = true;

    OnHandshakeSuccess();
}

void Connection::OnHandshakeSuccess()
{
    if (!isRecvVersion || !isRecvVerack) {
        return;
    }
    LOGI(LOG_TAG) << "Connection(" << GetConnectionInfo() << ") handshake success";
    
    /* Start ping pong check */
    Ping();
    StartPingTimer();

    /* Getaddr */
    // EnableAddrV2();
    GetNodeAddr();
}

void Connection::OnRecvPingMsg(std::shared_ptr<Message>& msg)
{
    LOGD(LOG_TAG) << "Recv ping msg on Connection(" << GetConnectionInfo() << ")";

    /* Send pong message */
    auto* pingMsg = reinterpret_cast<PingMsg *>(msg.get());
    recvPingNonce_ = pingMsg->nonce_;
    PongMsg pong;
    auto buf = pong.Build(*this);
    if (!buf) {
        return;
    }
    obuf_.AddBuf(buf);
    SendSome();
    LOGD(LOG_TAG) << "Send pong msg on Connection(" << GetConnectionInfo() << "), nonce: " << recvPingNonce_;
}

void Connection::OnRecvPongMsg(std::shared_ptr<Message>& msg)
{
    LOGD(LOG_TAG) << "Recv pong msg on Connection(" << GetConnectionInfo() << ")";

    auto* pongMsg = reinterpret_cast<PingMsg *>(msg.get());
    if (pongMsg->nonce_ != sendPingNonce_) {
        LOGW(LOG_TAG) << "Recv not matched pong(send: " << sendPingNonce_ << ", recv: "
            << pongMsg->nonce_ << ") on Connection(" << GetConnectionInfo() << ")";
        return;
    }

    /* Cancel the timer */
    pingTimeout_->cancel();
}

void Connection::OnRecvGetAddrMsg(std::shared_ptr<Message>& msg)
{
    LOGD(LOG_TAG) << "Recv getaddr msg on Connection(" << GetConnectionInfo() << ")";

    if (enableAddrV2_) {
        auto addrMsg = AddrV2Msg();
        ReplyGetAddrMsg(addrMsg);
    } else {
        auto addrMsg = AddrMsg();
        ReplyGetAddrMsg(addrMsg);
    }
}

void Connection::ReplyGetAddrMsg(Message& msg)
{
    auto buf = msg.Build(*this);
    if (!buf) {
        return;
    }
    obuf_.AddBuf(buf);
    SendSome();
    LOGD(LOG_TAG) << "Send " << (enableAddrV2_ ? "addrv2" : "addr")
        << " msg on Connection(" << GetConnectionInfo() << ")";
}

void Connection::OnRecvAddrMsg(std::shared_ptr<Message>& msg)
{
    if (msg->Type() == MessageType::ADDR) {
        LOGD(LOG_TAG) << "Recv addr msg on Connection(" << GetConnectionInfo() << ")";

        auto* addrMsg = reinterpret_cast<AddrMsg *>(msg.get());
        for (auto& addr : addrMsg->addr_) {
            NodeManager::GetInstance().OnFindNode(addr);
        }
    } else {
        LOGD(LOG_TAG) << "Recv addrv2 msg on Connection(" << GetConnectionInfo() << ")";

        auto* addrMsg = reinterpret_cast<AddrV2Msg *>(msg.get());
        for (auto& addr : addrMsg->addr_) {
            NodeManager::GetInstance().OnFindNode(addr);
        }
    }
}

void Connection::OnRecvSendAddrV2Msg(std::shared_ptr<Message>& msg)
{
    LOGD(LOG_TAG) << "Recv sendaddrv2 msg on Connection(" << GetConnectionInfo() << ")";
    enableAddrV2_ = true;
}

void Connection::Ping()
{
    sendPingNonce_ = GenerateNonce();

    PingMsg ping;
    auto buf = ping.Build(*this);
    if (!buf) {
        return;
    }
    obuf_.AddBuf(buf);
    SendSome();
    LOGD(LOG_TAG) << "Send ping msg on Connection(" << GetConnectionInfo() << "), nonce: " << sendPingNonce_;

    /* Start timeout timer */
    auto weak = weak_from_this();
    pingTimeout_->expires_after(std::chrono::seconds(Enviroment::PING_TIMEOUT));
    pingTimeout_->async_wait([weak](const boost_ec& error) {
        auto self = weak.lock();
        if (!self) {
            LOGE(LOG_TAG) << "When ping timeout, connection is destroy";
            return;
        }
        self->OnPingTimeout(error);
    });
}

void Connection::OnPingTimeout(const boost_ec& error)
{
    if (error == asio::error::operation_aborted) {
        return;
    }
    LOGI(LOG_TAG) << "Ping timeout on Connection(" << GetConnectionInfo() << "), nonce: " << sendPingNonce_;
    disconnCb_(shared_from_this(), "PingTimeout");
}

void Connection::StartPingTimer()
{
    auto weak = weak_from_this();
    pingInterval_->expires_after(std::chrono::seconds(Enviroment::PING_INTERVAL));
    pingInterval_->async_wait([weak](const boost_ec& error) {
        auto self = weak.lock();
        if (!self) {
            LOGE(LOG_TAG) << "When ping interval timeout, connection is destroy";
            return;
        }
        self->Ping();
        self->StartPingTimer();
    });
}

void Connection::EnableAddrV2()
{
    SendAddrV2Msg msg;
    auto buf = msg.Build(*this);
    if (!buf) {
        return;
    }
    obuf_.AddBuf(buf);
    SendSome();
    LOGD(LOG_TAG) << "Send sendaddrv2 msg on Connection(" << GetConnectionInfo() << ")";
}

void Connection::GetNodeAddr()
{
    GetAddrMsg msg;
    auto buf = msg.Build(*this);
    if (!buf) {
        return;
    }
    obuf_.AddBuf(buf);
    SendSome();
    LOGD(LOG_TAG) << "Send getaddr msg on Connection(" << GetConnectionInfo() << ")";
}