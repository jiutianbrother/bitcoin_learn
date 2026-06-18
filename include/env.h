#pragma once

#include <string>
#include <vector>

#include "utils/boost_alias.h"

struct Enviroment {
public:
    static Enviroment& GetInstance() {
        static Enviroment env_;
        return env_;
    }

    void Setup();

    /* Data Memebers */

    std::vector<std::string> dnsSeeds_;

    asio::io_context io_ctx_;

    // const uint16_t SERVICE_PORT = 8333;
    constexpr static uint16_t SERVICE_PORT = 48333;
    constexpr static int SOCKET_OBUF_SIZE = 1500;

    constexpr static int32_t NET_THREAD_NUM = 8;
    constexpr static int32_t NODE_CONN_NUM = 1;

    constexpr static int32_t ADDR_EXPIRE_TIME = 12 * 60; // 12h

    /* p2p message info */
    const std::string USER_AGENT = "/bitcoin-learn:0.1/";
    const static int64_t MAX_TIMESTAMP_DIFF = 90 * 60;
    constexpr static int64_t PING_INTERVAL = 120;
    constexpr static int64_t PING_TIMEOUT = 60;

private:
    Enviroment() = default;
    ~Enviroment() = default;
};