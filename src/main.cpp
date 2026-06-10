#include "env.h"
#include "net/node.h"
#include "net/node_manager.h"
#include "utils/log.h"

#define LOG_TAG "main"

int main(int argc, char *argv[])
{
    LOGI(LOG_TAG) << "Wellcom, this is bitcoin learn project!";

    Enviroment::GetInstance().Setup();

    StartNode();

    NodeManager::GetInstance().Loop();
    return 0;
}
