#pragma once

#include <algorithm>
#include <memory>

#include "net/address.h"
#include "utils/boost_alias.h"
#include "utils/buffer.h"

class Connection;

class CompactSize {
public:
    static CompactSize MakeCompactSize(const Buffer::Buf& buf, size_t& offset);

    CompactSize() = default;
    CompactSize(uint64_t size) : value_(size) {};
    CompactSize& operator=(uint64_t size) {
        value_ = size;
        return *this;
    };

    std::vector<uint8_t> Bytes();
    uint64_t Value() const {
        return value_;
    }

private:
    uint64_t value_ = 0;
};

enum class Service: uint64_t {
    UNNAMED = 0,
    NODE_NETWORK = 0x01,
    NODE_GETUTXO = 0x02,
    NODE_BLOOM = 0x04,
    NODE_WITNESS = 0x08,
    NODE_XTHIN = 0x10,
    NODE_NETWORK_LIMITED = 0x0400,
};

enum class MessageType: uint32_t {
    VERSION = 0,
    VERACK,
    PING,
    PONG,
    GETADDR,
    ADDR,
    ADDRV2,
    SENDADDRV2,
};

struct Header {
    static const int SIZE = 24;
    static const int OFFSET_COMMAND = 4;
    static const int OFFSET_PAYLOADSIZE = 16;

    // uint8_t startString_[4] = { 0xf9, 0xbe, 0xb4, 0xd9 };
    uint8_t startString_[4] = { 0x1c, 0x16, 0x3f, 0x28 };
    char command_[12];
    uint32_t payloadSize_;
    uint32_t checksum_;

    static std::string ParseCommand(Buffer& buffer);
    static uint32_t ParsePayloadSize(Buffer& buffer);

    Header(std::string name) {
        std::copy(name.begin(), name.end(), command_);
        std::fill(command_ + name.size(), command_ + 12, 0);
    }

    int Pack(Buffer::Buf& buf);
    void UpdatePack(Buffer::Buf& buf);
    void UnPack(const Buffer::Buf& buf);

    std::string ToString();
};

class Message {
public:
    Message(std::string name)
        : hdr_(name) { }
    virtual ~Message() = default;

    static std::shared_ptr<Message> ParseMessage(Buffer& buffer, bool& shouldContinue);

    MessageType Type() const {
        return type_;
    }

    virtual std::shared_ptr<Buffer::Buf> Build(Connection& conn) = 0;

protected:
    virtual void Pack(Buffer::Buf& buf) {}
    virtual void Rebuild(const Buffer::Buf& buf);
    virtual void UnPack(const Buffer::Buf& buf) {}
    virtual bool Validate();

    void FillIPv6Bytes(const ip::address& addr, uint8_t* bytes);

    Header hdr_;
    std::vector<uint8_t> checksum_; // double sha256 of payload

    MessageType type_;
};

struct VersionMsg: public Message {
    inline static std::string NAME = "version";
    static const int SIZE = 100;

    VersionMsg();
    ~VersionMsg() = default;

    int32_t version_ = 70015;
    Service service_ = Service::NODE_NETWORK;
    int64_t timestamp_;
    Service addrRecvService_ = Service::NODE_NETWORK;
    uint8_t addrRecvIP_[16];
    uint16_t addrRecvPort_;
    Service addrTransService_ = service_;
    uint8_t addrTransIP_[16];
    uint16_t addrTransPort_;
    uint64_t nonce_ = 0;
    CompactSize userAgentBytes_;
    std::string userAgent_;
    int32_t startHeight_ = 1;
    uint8_t relay_ = 0;

    std::shared_ptr<Buffer::Buf> Build(Connection& conn) override;

protected:
    void Pack(Buffer::Buf& buf) override;
    void UnPack(const Buffer::Buf& buf) override;
    bool Validate() override;
};

struct VerackMsg: public Message {
    inline static std::string NAME = "verack";

    VerackMsg();
    ~VerackMsg() = default;

    std::shared_ptr<Buffer::Buf> Build(Connection& conn) override;
};

struct PingMsg: public Message {
    inline static std::string NAME = "ping";
    static constexpr int SIZE = sizeof(uint64_t);

    PingMsg();
    ~PingMsg() = default;

    std::shared_ptr<Buffer::Buf> Build(Connection& conn) override;

    uint64_t nonce_;

protected:
    void Pack(Buffer::Buf& buf) override;
    void UnPack(const Buffer::Buf& buf) override;
};

struct PongMsg: public Message {
    inline static std::string NAME = "pong";
    static constexpr int SIZE = sizeof(uint64_t);

    PongMsg();
    ~PongMsg() = default;

    std::shared_ptr<Buffer::Buf> Build(Connection& conn) override;

    uint64_t nonce_;

protected:
    void Pack(Buffer::Buf& buf) override;
    void UnPack(const Buffer::Buf& buf) override;
};

struct GetAddrMsg: public Message {
    inline static std::string NAME = "getaddr";

    GetAddrMsg();
    ~GetAddrMsg() = default;

    std::shared_ptr<Buffer::Buf> Build(Connection& conn) override;
};

struct AddrMsg: public Message {
    inline static std::string NAME = "addr";
    static constexpr int SIZE = 150; // forecast size, about 30 addresses

    AddrMsg();
    ~AddrMsg() = default;

    std::shared_ptr<Buffer::Buf> Build(Connection& conn) override;

    std::vector<Address> addr_;

protected:
    void Pack(Buffer::Buf& buf) override;
    void UnPack(const Buffer::Buf& buf) override;
};

struct AddrV2Msg: public Message {
    inline static std::string NAME = "addrv2";
    static constexpr int SIZE = 150; // forecast size, about 30 addresses

    AddrV2Msg();
    ~AddrV2Msg() = default;

    std::shared_ptr<Buffer::Buf> Build(Connection& conn) override;

    std::vector<Address> addr_;

protected:
    void Pack(Buffer::Buf& buf) override;
    void UnPack(const Buffer::Buf& buf) override;
};

struct SendAddrV2Msg: public Message {
    inline static std::string NAME = "sendaddrv2";

    SendAddrV2Msg();
    ~SendAddrV2Msg() = default;

    std::shared_ptr<Buffer::Buf> Build(Connection& conn) override;
};