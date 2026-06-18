#pragma once

#include <algorithm>
#include <boost/asio.hpp>
#include <list>
#include <set>
#include <vector>

#include "net/address.h"
#include "net/connection.h"
#include "utils/boost_alias.h"

class NodeManager {
public:
    static NodeManager& GetInstance() {
        static NodeManager sInstace_;
        return sInstace_;
    }

    void StartNode();
    std::vector<Address> GetAvailableAddr();
    void OnFindNode(const Address& addr);

private:
    NodeManager();
    ~NodeManager();

    void StartNetPoll();
    void StartMainPoll();

    void Bootstripping();
    /* Find other node */
    void StartDiscovery();
    void OnDnsSeedResponse(const boost_ec& ec, tcp::resolver::results_type& results);

    /* Connect remote node*/
    void StartConnect();
    void OnConnDisconnect(std::shared_ptr<Connection> conn, std::string reason);

    void RemoveConnection(Connection& conn) {
        std::lock_guard lock(connMutex_);
        conns_.remove_if([&conn](std::shared_ptr<Connection> ptr) {
            return *ptr == conn;
        });
    };

    bool HasConnection(const Address& addr) {
        std::lock_guard lock(connMutex_);
        return std::find_if(conns_.begin(), conns_.end(),
            [&addr](std::shared_ptr<Connection> conn) {
                return *conn == addr;
            }) != conns_.end();
    };

    /* Maybe there are multi local address */
    std::vector<ip::address> localAddrs_;

    /* Remote node address book */
    std::mutex addrBookMutex_;
    std::set<Address> addressBook_;
    /* All connections with remote node */
    std::mutex connMutex_;
    std::list<std::shared_ptr<Connection>> conns_;

    asio::io_context netConnCtx_;
    std::unique_ptr<asio::thread_pool> threadPool_;
};
