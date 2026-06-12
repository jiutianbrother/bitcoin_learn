#pragma once

#include <algorithm>
#include <boost/asio.hpp>
#include <list>
#include <set>
#include <vector>

#include "net/connection.h"
#include "utils/boost_alias.h"

class NodeManager {
public:
    static NodeManager& GetInstance() {
        static NodeManager sInstace_;
        return sInstace_;
    }

    void StartNode();

private:
    NodeManager();
    ~NodeManager();

    void StartNetPoll();
    void StartMainPoll();

    void Bootstripping();
    /* Find other node */
    void StartDiscovery();
    void OnDnsSeedResponse(const boost_ec& ec, tcp::resolver::results_type& results);
    void OnFindNode(const address& addr); // run in mainCtx_

    /* Connect remote node*/
    void StartConnect(); // run in mainCtx_
    void OnConnDisconnect(std::shared_ptr<Connection> conn, std::string reason); // run in mainCtx_

    void RemoveConnection(Connection& conn) {
        conns_.remove_if([&conn](std::shared_ptr<Connection> ptr) {
            return *ptr == conn;
        });
    };

    bool HasConnection(const address &addr) {
        return std::find_if(conns_.begin(), conns_.end(),
            [&addr](std::shared_ptr<Connection> conn) {
                return *conn == addr;   
            }) != conns_.end();
    };

    /* Maybe there are multi local address */
    std::vector<address> localAddrs_;

    /* Remote node address book */
    std::set<address> addressBook_;
    /* All connections with remote node */
    std::list<std::shared_ptr<Connection>> conns_;

    asio::io_context mainCtx_;
    asio::io_context netConnCtx_;
    std::unique_ptr<asio::thread_pool> threadPool_;
};
