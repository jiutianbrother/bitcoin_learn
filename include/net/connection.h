#pragma

#include <boost/asio.hpp>
#include <memory>

#include "utils/boost_alias.h"
#include "utils/buffer.h"

struct Message;

class Connection: public std::enable_shared_from_this<Connection> {
public:
    using DisconnectCallback = std::function<void(
        std::shared_ptr<Connection> conn, std::string reason)>;

    explicit Connection(const address& remote,
        asio::io_context& ctx, DisconnectCallback callback);
    ~Connection();

    void Connect();

    address GetRemoteAddress() {
        return remote_;
    }

    address GetLocalAddress() {
        return local_;
    }

    uint64_t GetVersionNonce() {
        return sendVersionNonce_;
    }

    uint64_t GetPingNonce() {
        return sendPingNonce_;
    }

    uint64_t GetPongNonce() {
        return recvPingNonce_;
    }

    std::string GetConnectionInfo() {
        return "local:" + local_.to_string() + ",remote:" + remote_.to_string();
    }

    bool operator==(const address& remote) {
        return remote_ == remote;
    }

    bool operator==(const Connection& other) {
        return local_ == other.local_ &&
            remote_ == other.remote_;
    }

private:
    void OnConnectDone(const boost_ec& error);
    void Handshake();
    void OnHandshakeSuccess();
    void RecvSome();
    void OnRecvData(const boost_ec& error, std::shared_ptr<Buffer::Buf> buf, std::size_t byteSize);
    void ProcessMessage();

    void SendSome();
    void OnSendDataDone(const boost_ec& error, std::size_t byteSize);

    void Ping();
    void OnPingTimeout(const boost_ec& error);
    void StartPingTimer();

    /* Recv Message Event */
    void OnRecvVersionMsg(std::shared_ptr<Message>& msg);
    void OnRecvVerackMsg(std::shared_ptr<Message>& msg);
    void OnRecvPingMsg(std::shared_ptr<Message>& msg);
    void OnRecvPongMsg(std::shared_ptr<Message>& msg);

    uint64_t GenerateNonce();

    asio::io_context& ctx_;

    address local_;
    address remote_;

    std::unique_ptr<tcp::socket> socket_;
    Buffer ibuf_;
    Buffer obuf_;

    bool isSending_ = false;
    bool isRecvVersion = false;
    bool isRecvVerack = false;
    uint64_t sendVersionNonce_; // send version msg nonce
    uint64_t recvVersionNonce_; // recv version msg nonce

    uint64_t sendPingNonce_; // send ping msg nonce
    uint64_t recvPingNonce_; // recv ping msg nonce
    std::unique_ptr<asio::steady_timer> pingTimeout_;
    std::unique_ptr<asio::steady_timer> pingInterval_;

    DisconnectCallback disconnCb_;
};
