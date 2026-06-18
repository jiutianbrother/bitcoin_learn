#include "net/address.h"

#include <boost/endian/conversion.hpp>
#include <chrono>

#include "env.h"
#include "net/message.h"
#include "utils/log.h"
#include "utils/time.h"

#define LOG_TAG "Address"

Address Address::MakeAddress(const Buffer::Buf& buf, size_t& offset, bool isV2)
{
    Address addr;
    offset += ReadBuf(buf, offset, &addr.time_, sizeof(addr.time_));
    boost::endian::little_to_native_inplace(addr.time_);

    if (isV2) {
        auto services = CompactSize::MakeCompactSize(buf, offset);
        addr.services_ = services.Value();

        offset += ReadBuf(buf, offset, &addr.networkId_, sizeof(addr.networkId_));

        auto ipBytesCount = CompactSize::MakeCompactSize(buf, offset);
        addr.address_.reserve(ipBytesCount.Value());
        offset += ReadBuf(buf, offset, addr.address_.data(), ipBytesCount.Value());

        offset += ReadBuf(buf, offset, &addr.port_, sizeof(addr.port_));
    } else {
        offset += ReadBuf(buf, offset, &addr.services_, sizeof(addr.services_));
        boost::endian::little_to_native_inplace(addr.services_);

        std::array<uint8_t, 16> ip;
        offset += ReadBuf(buf, offset, ip.data(), ip.size());
        ip::address_v6 addrV6 = ip::make_address_v6(ip);
        if (addrV6.is_v4_mapped()) {
            addr.networkId_ = NetworkId::IPV4;
            ip::address_v4 addrV4 = ip::make_address_v4(ip::v4_mapped, addrV6);
            auto bytes = addrV4.to_bytes();
            addr.address_.assign(bytes.begin(), bytes.end());
        } else {
            addr.networkId_ = NetworkId::IPV6;
            auto bytes = addrV6.to_bytes();
            addr.address_.assign(bytes.begin(), bytes.end());
        }

        offset += ReadBuf(buf, offset, &addr.port_, sizeof(addr.port_));
    }
    return addr;
}

Address::Address(const ip::address& addr, uint16_t port)
{
    time_ = static_cast<uint32_t>(Now());
    services_ = static_cast<uint64_t>(Service::NODE_NETWORK);
    if (addr.is_v4()) {
        networkId_ = NetworkId::IPV4;
        auto v4 = addr.to_v4().to_bytes();
        address_.assign(v4.begin(), v4.end());
    } else {
        networkId_ = NetworkId::IPV6;
        auto v6 = addr.to_v6().to_bytes();
        address_.assign(v6.begin(), v6.end());
    }
    port_ = port;
}

ip::address Address::ToAsioAddress() const
{
    if (networkId_ == NetworkId::IPV4) {
        ip::address_v4::bytes_type bytes;
        std::copy(address_.begin(), address_.end(), bytes.begin());
        return ip::make_address_v4(bytes);
    } else if (networkId_ == NetworkId::IPV6) {
        ip::address_v6::bytes_type bytes;
        std::copy(address_.begin(), address_.end(), bytes.begin());
        return ip::make_address_v6(bytes);
    } else {
        LOGE(LOG_TAG) << "Not ip address";
        return ip::address();
    }
}

bool Address::Avaiable() const
{
    auto born = std::chrono::time_point<std::chrono::system_clock>(
        std::chrono::seconds(time_));
    auto now = std::chrono::system_clock::now();
    auto last = now - std::chrono::minutes(Enviroment::ADDR_EXPIRE_TIME);
    return (born >= last) && (failCount_ == 0);
}
