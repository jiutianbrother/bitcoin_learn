#include "net/node.h"

#include "adapter/net_adapter.h"
#include "env.h"
#include "net/node_manager.h"
#include "utils/log.h"

#define LOG_TAG "Node"

bool Node::operator==(const Node& other) const {
    return (nodeType_ == other.nodeType_) &&
        (addr_ == other.addr_);
}

void LocalNode::Bootstripping() {
    std::vector<address> locals;
    GetAllLocalAddress(locals);
    for (auto it = locals.begin(); it != locals.end();) {
        if (it->is_loopback() || it->is_multicast()) {
            it = locals.erase(it);
            continue;
        }
        LOGI(LOG_TAG) << "Local ip addr: " << it->to_string();
        ++it;
    }
    auto localNode = std::make_shared<LocalNode>(locals);
    NodeManager::GetInstance().AddNode(localNode);
}

void LocalNode::StartDiscovery()
{
    auto& env = Enviroment::GetInstance();
    std::vector<std::string>& seeds = env.dnsSeeds_;

    for (auto it = seeds.begin(); it != seeds.end(); ++it) {
        auto resolver = std::make_shared<tcp::resolver>(env.io_ctx_);
        std::weak_ptr<LocalNode> weak_self = weak_from_this();
        resolver->async_resolve(*it, std::to_string(env.SERVICE_PORT),
            [weak_self, resolver](const boost::system::error_code& ec,
                tcp::resolver::results_type results) {
            auto self = weak_self.lock();
            if (!self) {
                LOGE(LOG_TAG) << "LocalNode is destroy, ignore dns seed response";
                return;
            }
            self->OnDnsSeedResponse(ec, results);
        });
    }
}

void LocalNode::OnDnsSeedResponse(const boost::system::error_code& ec,
    tcp::resolver::results_type& results)
{
    if (ec) {
        LOGE(LOG_TAG) << "dns query failed, ec: " << ec.value() << "(" << ec.message() << ")";
        return;
    }

    for (const auto& ep : results) {
        LOGI(LOG_TAG) << "find node, IP: " << ep.endpoint().address().to_string()
            << ", port: " << ep.endpoint().port();
        addrBook_.try_emplace(ep.endpoint().address(), true);
    }
    if (addrBook_.size() > 0) {
        StartConnect();
    }
}

void LocalNode::StartConnect()
{
    for (auto it = addrBook_.begin(); it != addrBook_.end(); ++it) {
        if (!it->second || HasConnection(it->first)) {
            continue;
        }
        // 建立连接
        auto weak = weak_from_this();
        auto conn = std::make_shared<Connection>(it->first,
            [weak](Connection& conn, std::string reason) {
            auto self = weak.lock();
            if (!self) {
                LOGE(LOG_TAG) << "LocalNode is destroy, ignore Connection disconnection";
                return;
            }
            self->OnConnDisconnect(conn, reason);
        });
        conn->Connect();
        conns_.push_back(conn);
    }
}

void LocalNode::OnConnDisconnect(Connection &conn, std::string reason)
{
    LOGI(LOG_TAG) << "Connection(" << conn.GetRemoteAddress() << ") disconnect, reason: " << reason;
    RemoveConnection(conn);
}

/* Global functions */
void StartNode() {
    /* 1. Find local ip address */
    LocalNode::Bootstripping();

    /* 2. Find remote nodes */
    auto local = NodeManager::GetInstance().GetLocalNode();
    if (!local || !local->HasAddress()) {
        LOGE(LOG_TAG) << "No avaliable local address";
        return;
    }
    (dynamic_cast<LocalNode *>(local.get()))->StartDiscovery();
}