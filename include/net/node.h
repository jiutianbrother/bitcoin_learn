#pragma once

#include <algorithm>
#include <boost/asio.hpp>
#include <list>
#include <vector>

#include "net/connection.h"
#include "utils/boost_alias.h"

enum NodeType {
    NODE_TYPE_LOCAL,
    NODE_TYPE_REMOTE
};

enum NodeState {
    NODE_STATE_BOOTSTRAP,
    NODE_STATE_HANDSHAKE,
    NODE_STATE_CONNECTED,
    NODE_STATE_DISCONNECTED,
};

/* Bitcoin Node abstract */
class Node {
public:
    Node() = default;
    virtual ~Node() = default;

    bool IsLocal() {
        return nodeType_ == NODE_TYPE_LOCAL;
    }

    void SetState(NodeState state) {
        nodeState_ = state;
    }

    bool HasAddress() {
        return addr_.to_string() != "";
    }

    bool operator==(const Node& other) const;
    bool operator!=(const Node& other) const {
        return !(*this == other);
    }

    friend std::ostream& operator<<(std::ostream& os, const Node& node) {
        os << "type:" << node.nodeType_ << ",addr:" << node.addr_;
        return os;
    }

protected:
    address addr_;

    NodeType nodeType_ = NODE_TYPE_REMOTE;

    NodeState nodeState_ = NODE_STATE_BOOTSTRAP;
};

class LocalNode: public Node, public std::enable_shared_from_this<LocalNode> {
public:
    explicit LocalNode(std::vector<address>& addrs)
        : addrs_(addrs) {
        if (addrs_.size() > 0)
            addr_ = addrs[0];
        nodeType_ = NODE_TYPE_LOCAL;
    }
    virtual ~LocalNode() = default;

    /* Find other node */
    void StartDiscovery();
    void OnDnsSeedResponse(const boost::system::error_code& ec,
        tcp::resolver::results_type& results);

    /* Connect remote node*/
    void StartConnect();
    void OnConnDisconnect(Connection &conn, std::string reason);

    bool HasConnection(const address &addr) {
        return std::find_if(conns_.begin(), conns_.end(),
            [&addr](std::shared_ptr<Connection> conn) {
                return *conn == addr;   
            }) != conns_.begin();
    };

    static void Bootstripping();

private:
    void RemoveConnection(Connection& conn) {
            conns_.remove_if([&conn](std::shared_ptr<Connection> ptr) {
                return *ptr == conn;
        });
    };

    /* Maybe there are multi local address */
    std::vector<address> addrs_;

    /* Remote node address book */
    std::map<address, bool> addrBook_;
    /* All connections with remote node */
    std::list<std::shared_ptr<Connection>> conns_;
};

void StartNode();