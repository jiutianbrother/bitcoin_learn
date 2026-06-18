#pragma once

#include <cstdint>
#include <vector>

#include "utils/boost_alias.h"
#include "utils/buffer.h"

/* Reference BIP155 */
enum class NetworkId: uint8_t {
    IPV4 = 0x01,
    IPV6 = 0x02,
    TORV2 = 0x03,
    TORV3 = 0x04,
    I2P = 0x05,
    CJDNS = 0x06,
    YGGDRASIL = 0x07,
    INVALID,
};

/*
 * 构造场景：
 *  1. DNS种子查询结果，通过asio::address构造;
 *  2. addr和addr2消息返回，通过消息内容逐字段构造;
 * 使用场景：
 *  1. 发起网络连接，需要给出asio::address
 *  2. addr和addr2消息构造，需要填充字段
*/
/* This class is abstract of bitcoin node communition address*/
struct Address {
    uint32_t time_;
    uint64_t services_;
    NetworkId networkId_;
    std::vector<uint8_t> address_; // network byte order
    uint16_t port_; // network byte order

    /* Meta info */
    uint32_t failCount_ = 0;

    static Address MakeAddress(const Buffer::Buf& buf, size_t& offset, bool isV2 = false);
    explicit Address() = default;
    explicit Address(const ip::address& addr, uint16_t port);

    ip::address ToAsioAddress() const;
    bool Avaiable() const;

    bool operator==(const Address& other) const {
        return networkId_ == other.networkId_ &&
            address_ == other.address_ &&
            port_ == other.port_;
    }
    bool operator!=(const Address& other) const {
        return !(*this == other);
    }
    bool operator<(const Address& other) const {
        return address_ < other.address_;
    }
    bool operator<=(const Address& other) const {
        return address_ <= other.address_;
    }
    bool operator>(const Address& other) const {
        return !(*this <= other);
    }
    bool operator>=(const Address& other) const {
        return !(*this < other);
    }
};
