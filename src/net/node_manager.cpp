#include "net/node_manager.h"

#include "adapter/net_adapter.h"
#include "env.h"
#include "utils/log.h"

#define LOG_TAG "NodeManager"

NodeManager::NodeManager()
{
    threadPool_ = std::make_unique<asio::thread_pool>(Enviroment::NET_THREAD_NUM);
}

NodeManager::~NodeManager()
{
    if (threadPool_) {
        netConnCtx_.stop();
        threadPool_->stop();
        threadPool_->join();
    }

    mainCtx_.stop();
}

void NodeManager::StartNode() {
    /* 1. Find local ip address */
    Bootstripping();
    if (!localAddrs_.size()) {
        LOGE(LOG_TAG) << "No avaliable local address";
        return;
    }

    /* 2. Find remote nodes */
    StartDiscovery();

    /* 3. Start network pool */
    StartNetPoll();

    /* 4. main thread loop */
    StartMainPoll();
}

void NodeManager::Bootstripping() {
    GetAllLocalAddress(localAddrs_);
    for (auto it = localAddrs_.begin(); it != localAddrs_.end();) {
        if (it->is_loopback() || it->is_multicast()) {
            it = localAddrs_.erase(it);
            continue;
        }
        LOGI(LOG_TAG) << "Local ip addr: " << it->to_string();
        ++it;
    }
}

void NodeManager::StartDiscovery()
{
    std::vector<std::string>& seeds = Enviroment::GetInstance().dnsSeeds_;
    for (auto it = seeds.begin(); it != seeds.end(); ++it) {
        auto resolver = std::make_shared<tcp::resolver>(netConnCtx_);
        resolver->async_resolve(*it, std::to_string(Enviroment::SERVICE_PORT),
            [this, resolver](const boost_ec& ec, tcp::resolver::results_type results) {
            this->OnDnsSeedResponse(ec, results);
        });
    }
}

void NodeManager::OnDnsSeedResponse(const boost_ec& ec,
    tcp::resolver::results_type& results)
{
    if (ec) {
        LOGE(LOG_TAG) << "dns query failed, ec: " << ec.value() << "(" << ec.message() << ")";
        return;
    }

    for (const auto& ep : results) {
        auto address = ep.endpoint().address();
        LOGI(LOG_TAG) << "find node, IP: " << address.to_string()
            << ", port: " << ep.endpoint().port();
        asio::post(mainCtx_, [this, address]() {
            this->OnFindNode(address);
        });
    }
}

void NodeManager::OnFindNode(const address& addr)
{
    addressBook_.emplace(addr);
    if (conns_.size() < Enviroment::NODE_CONN_NUM) {
        StartConnect();
    }
}

void NodeManager::StartConnect()
{
    for (auto it = addressBook_.begin(); it != addressBook_.end(); ++it) {
        if (HasConnection(*it)) {
            continue;
        }
        // setup connecton
        auto conn = std::make_shared<Connection>(*it, netConnCtx_,
            [this](std::shared_ptr<Connection> conn, std::string reason) {
            asio::post(this->mainCtx_, [this, conn, reason]() {
                this->OnConnDisconnect(conn, reason);
            });
        });
        conn->Connect();
        conns_.push_back(conn);
        
        if (conns_.size() >= Enviroment::NODE_CONN_NUM) {
            break;
        }
    }
}

void NodeManager::OnConnDisconnect(std::shared_ptr<Connection> conn, std::string reason)
{
    LOGI(LOG_TAG) << "Connection(" << conn->GetConnectionInfo()
        << ") disconnect, reason: " << reason;
    RemoveConnection(*conn);

    if (conns_.size() < Enviroment::NODE_CONN_NUM) {
        StartConnect();
    }
}

void NodeManager::StartNetPoll()
{
    for (int i = 0; i < Enviroment::NET_THREAD_NUM; ++i) {
        asio::post(*threadPool_, [this]() {
            auto work = asio::require(this->netConnCtx_.get_executor(),
                asio::execution::outstanding_work.tracked);
            this->netConnCtx_.run();
        });
    }
}

void NodeManager::StartMainPoll()
{
    auto work = asio::require(mainCtx_.get_executor(),
        asio::execution::outstanding_work.tracked);
    mainCtx_.run();
}
