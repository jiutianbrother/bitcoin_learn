#include "net/node_manager.h"

#include "env.h"
#include "utils/log.h"

#define LOG_TAG "NodeManager"

void NodeManager::AddNode(std::shared_ptr<Node> node)
{
    if (!node) {
        LOGE(LOG_TAG) << "Add Null node";
        return;
    }
    if (node->IsLocal()) {
        if (local_) {
            LOGE(LOG_TAG) << "Already has local node";
            return;
        }
        local_ = node;
    } else {
        auto it = find(remotes_.begin(), remotes_.end(), node);
        if (it != remotes_.end()) {
            LOGE(LOG_TAG) << "Already has remote node: " << *node;
            return;
        }
        remotes_.push_back(node);
    }
    LOGI(LOG_TAG) << "Add node: " << *node;
}

void NodeManager::Loop() {
    Enviroment::GetInstance().io_ctx_.run();
}