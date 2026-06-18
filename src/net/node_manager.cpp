#include "net/node_manager.h"

#include <boost/endian/conversion.hpp>

#include "adapter/net_adapter.h"
#include "env.h"
#include "utils/log.h"
#include "utils/random.h"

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

std::vector<Address> NodeManager::GetAvailableAddr()
{
    std::vector<Address> addrs;

    std::lock_guard lock(addrBookMutex_);
    for (auto& it : addressBook_) {
        if (!it.Avaiable()) {
            continue;
        }
        addrs.push_back(it);
    }
    return addrs;
}

void NodeManager::OnFindNode(const Address& addr)
{
    LOGD(LOG_TAG) << "OnFindNode: " << addr.ToAsioAddress();
    {
        std::lock_guard lock(addrBookMutex_);
        addressBook_.emplace(addr);
    }
    if (conns_.size() < Enviroment::NODE_CONN_NUM) {
        StartConnect();
    }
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
        auto port = ep.endpoint().port();
        LOGI(LOG_TAG) << "find node, IP: " << address.to_string() << ", port: " << port;
        Address addr(address, boost::endian::native_to_big(port));
        this->OnFindNode(addr);
    }
}

void NodeManager::StartConnect()
{
    std::lock_guard lock(addrBookMutex_);
    while (true) {
        int index = Random::GetInstance().GetUniformRandom(
            0, static_cast<int>(addressBook_.size() - 1));
        // LOGD(LOG_TAG) << "AddressBook random index: " << index << ", size: " << addressBook_.size();
        auto it = addressBook_.begin();
        for (int i = 0; i < index; ++i, ++it);
        if (HasConnection(*it)) {
            continue;
        }
        // setup connecton
        auto conn = std::make_shared<Connection>(*it, netConnCtx_,
            [this](std::shared_ptr<Connection> conn, std::string reason) {
                this->OnConnDisconnect(conn, reason);
        });
        conn->Connect();

        {
            std::lock_guard connLock(connMutex_);
            conns_.push_back(conn);
        }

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
    auto work = asio::require(netConnCtx_.get_executor(),
        asio::execution::outstanding_work.tracked);
    netConnCtx_.run();
}
