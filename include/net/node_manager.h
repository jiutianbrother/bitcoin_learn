#pragma once

#include <list>

#include "node.h"

class NodeManager {
public:
    static NodeManager& GetInstance() {
        static NodeManager sInstace_;
        return sInstace_;
    }

    // remove other constructors
    NodeManager(const NodeManager&) = delete;
    NodeManager& operator=(const NodeManager&) = delete;
    NodeManager(NodeManager&&) = delete;
    NodeManager& operator=(NodeManager&&) = delete;

    void AddNode(std::shared_ptr<Node> node);
    std::shared_ptr<Node> GetLocalNode() {
        return local_;
    }

    void Loop();

private:
    NodeManager() = default;
    ~NodeManager() = default;

private:
    std::list<std::shared_ptr<Node>> remotes_;
    std::shared_ptr<Node> local_;
};