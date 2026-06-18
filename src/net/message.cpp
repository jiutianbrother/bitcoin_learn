#include "net/message.h"

#include <boost/endian/conversion.hpp>
#include <iomanip>
#include <sstream>

#include "env.h"
#include "net/connection.h"
#include "net/node_manager.h"
#include "utils/log.h"
#include "utils/sha256.h"
#include "utils/time.h"

#define LOG_TAG "Message"

/*----------------------CompactSize--------------------------*/
CompactSize CompactSize::MakeCompactSize(const Buffer::Buf& buf, size_t& offset)
{
    uint8_t byte;
    offset += ReadBuf(buf, offset, &byte, sizeof(byte));
    if (byte < 0xFD) {
        return CompactSize(byte);
    }
    switch (byte) {
        case 0xFD:
            uint16_t shortVal;
            offset += ReadBuf(buf, offset, &shortVal, sizeof(shortVal));
            boost::endian::little_to_native_inplace(shortVal);
            return CompactSize(shortVal);
        case 0xFE:
            uint32_t intVal;
            offset += ReadBuf(buf, offset, &intVal, sizeof(intVal));
            boost::endian::little_to_native_inplace(intVal);
            return CompactSize(intVal);
        case 0xFF:
            uint64_t longVal;
            offset += ReadBuf(buf, offset, &longVal, sizeof(longVal));
            boost::endian::little_to_native_inplace(longVal);
            return CompactSize(longVal);
        default:
            LOGE(LOG_TAG) << "CompactSize invalid first byte: " << byte;
            return CompactSize(0);
    }
}

std::vector<uint8_t> CompactSize::Bytes()
{
    std::vector<uint8_t> bytes;

    bytes.reserve(9); // max bytes
    if (value_ < 0xFD) {
        bytes.push_back(static_cast<uint8_t>(value_));
    } else if (value_ <= 0xFFFF) {
        bytes.push_back(0xFD);
        uint16_t shortVal = static_cast<uint16_t>(value_);
        boost::endian::native_to_little_inplace(shortVal);
        WriteBuf(bytes, &shortVal, sizeof(shortVal));
    } else if (value_ <= 0xFFFFFFFF) {
        bytes.push_back(0xFE);
        uint32_t intVal = static_cast<uint32_t>(value_);
        boost::endian::native_to_little_inplace(intVal);
        WriteBuf(bytes, &intVal, sizeof(intVal));
    } else {
        bytes.push_back(0xFF);
        uint64_t val = boost::endian::native_to_little(value_);
        WriteBuf(bytes, &val, sizeof(val));
    }
    return bytes;
}

/*----------------------Message--------------------------*/
std::shared_ptr<Message> Message::ParseMessage(Buffer& buffer, bool& shouldContinue)
{
    using MessageCreateFunc = std::function<std::shared_ptr<Message>()>;
    static std::map<std::string, MessageCreateFunc> createMap = {
        { VersionMsg::NAME, []() { return std::make_shared<VersionMsg>(); } },
        { VerackMsg::NAME, []() { return std::make_shared<VerackMsg>(); } },
        { PingMsg::NAME, []() { return std::make_shared<PingMsg>(); } },
        { PongMsg::NAME, []() { return std::make_shared<PongMsg>(); } },
        { GetAddrMsg::NAME, []() { return std::make_shared<GetAddrMsg>(); } },
        { AddrMsg::NAME, []() { return std::make_shared<AddrMsg>(); } },
        { AddrV2Msg::NAME, []() { return std::make_shared<AddrV2Msg>(); } },
        { SendAddrV2Msg::NAME, []() { return std::make_shared<SendAddrV2Msg>(); } },
    };

    if (!buffer.Avaiable(Header::SIZE)) {
        shouldContinue = false;
        return nullptr;
    }
    auto payloadSize = Header::ParsePayloadSize(buffer);
    auto msgSize = Header::SIZE + payloadSize;
    if (!buffer.Avaiable(msgSize)) {
        shouldContinue = false;
        return nullptr;
    }

    auto cmd = Header::ParseCommand(buffer);
    if (createMap.find(cmd) == createMap.end()) {
        LOGE(LOG_TAG) << "Unsupported command: " << cmd << ", payloadSize: " << payloadSize;
        buffer.Consume(msgSize);
        shouldContinue = true;
        return nullptr;
    }
    Buffer::Buf msgContent(msgSize);
    buffer.ReadBuf(0, msgContent.data(), msgContent.size());
    buffer.Consume(msgSize);

    auto msg = createMap[cmd]();
    msg->Rebuild(msgContent);
    shouldContinue = true;
    return msg->Validate() ? msg : nullptr;
}

void Message::Rebuild(const Buffer::Buf& buf)
{
    hdr_.UnPack(buf);
    UnPack(buf);

    checksum_.resize(Sha256::HASH_SIZE);
    Sha256::GetInstance().Hash(buf.data() + Header::SIZE,
        hdr_.payloadSize_, checksum_, 2);

    LOGD(LOG_TAG) << "Rebuild " << hdr_.command_ << " msg";
    // LogHex(LOG_TAG, buf.data(), buf.size());
}

bool Message::Validate()
{
    uint32_t prefix = *reinterpret_cast<uint32_t *>(checksum_.data());
    return prefix == hdr_.checksum_;
}

void Message::FillIPv6Bytes(const ip::address& addr, uint8_t* bytes) {
    ip::address_v6 v6Addr;
    
    if (addr.is_v4()) {
        v6Addr = ip::make_address_v6(ip::v4_mapped, addr.to_v4());
    } else {
        v6Addr = addr.to_v6();
    }
    
    auto bytes_vec = v6Addr.to_bytes();
    std::copy(bytes_vec.begin(), bytes_vec.end(), bytes);
}

/*----------------------Header--------------------------*/
std::string Header::ParseCommand(Buffer& buffer) {
    char name[12];
    buffer.ReadBuf(Header::OFFSET_COMMAND, name, sizeof(name));
    return name;
}

uint32_t Header::ParsePayloadSize(Buffer& buffer) {
    uint32_t payloadSize;
    buffer.ReadBuf(Header::OFFSET_PAYLOADSIZE, &payloadSize, sizeof(payloadSize));
    boost::endian::little_to_native_inplace(payloadSize);
    return payloadSize;
}

int Header::Pack(Buffer::Buf& buf)
{
    WriteBuf(buf, startString_, sizeof(startString_));
    WriteBuf(buf, command_, sizeof(command_));
    boost::endian::native_to_little_inplace(payloadSize_);
    WriteBuf(buf, &payloadSize_, sizeof(payloadSize_));
    boost::endian::native_to_little_inplace(checksum_);
    WriteBuf(buf, &checksum_, sizeof(checksum_));

    return Header::SIZE;
}

void Header::UpdatePack(Buffer::Buf& buf)
{
    /* Calculate the payloadSize and checkSum */
    payloadSize_ = buf.size() - Header::SIZE;
    Buffer::Buf hash(Sha256::HASH_SIZE, 0);
    Sha256::GetInstance().Hash(buf.data() + Header::SIZE, payloadSize_, hash, 2);
    checksum_ = *reinterpret_cast<int32_t *>(hash.data());

    boost::endian::native_to_little_inplace(payloadSize_);
    UpdateBuf(buf.begin() + 16, &payloadSize_, sizeof(payloadSize_));
    boost::endian::native_to_little_inplace(checksum_);
    UpdateBuf(buf.begin() + 20, &checksum_, sizeof(checksum_));
}

void Header::UnPack(const Buffer::Buf& buf)
{
    size_t offset = 0;
    offset += ReadBuf(buf, offset, startString_, sizeof(startString_));
    offset += ReadBuf(buf, offset, command_, sizeof(command_));
    offset += ReadBuf(buf, offset, &payloadSize_, sizeof(payloadSize_));
    boost::endian::little_to_native_inplace(payloadSize_);
    offset += ReadBuf(buf, offset, &checksum_, sizeof(checksum_));
    boost::endian::little_to_native_inplace(checksum_);

    // LOGD(LOG_TAG) << "Header::UnPack: " << ToString();
}

std::string Header::ToString()
{
    std::stringstream oss;
    oss << "StartString: " << HexString(startString_, sizeof(startString_))
        << ", command: " << command_ << ", payloadSize: " << payloadSize_
        << ", checkSum: " << HexString(&checksum_, sizeof(checksum_));
    return oss.str();
}

/*----------------------VersionMsg--------------------------*/
VersionMsg::VersionMsg()
    : Message(VersionMsg::NAME)
{
    type_ = MessageType::VERSION;
}

std::shared_ptr<Buffer::Buf> VersionMsg::Build(Connection& conn)
{
    std::shared_ptr<Buffer::Buf> buf = std::make_shared<Buffer::Buf>();
    buf->reserve(Header::SIZE + VersionMsg::SIZE);

    hdr_.Pack(*buf);

    timestamp_ = Now();
    FillIPv6Bytes(conn.GetRemoteAddress().ToAsioAddress(), addrRecvIP_);
    FillIPv6Bytes(conn.GetLocalAddress(), addrTransIP_);
    addrRecvPort_ = Enviroment::GetInstance().SERVICE_PORT;
    addrTransPort_ = addrRecvPort_;
    nonce_ = conn.GetVersionNonce();
    userAgent_ = Enviroment::GetInstance().USER_AGENT;
    userAgentBytes_ = userAgent_.length();
    Pack(*buf);

    hdr_.UpdatePack(*buf);

    LOGI(LOG_TAG) << "Build version msg";
    // LogHex(LOG_TAG, buf->data(), buf->size());
    return buf;
}

void VersionMsg::Pack(Buffer::Buf& buf)
{
    boost::endian::native_to_little_inplace(version_);
    WriteBuf(buf, &version_, sizeof(version_));

    auto service = boost::endian::native_to_little(static_cast<uint64_t>(service_));
    WriteBuf(buf, &service, sizeof(service_));

    boost::endian::native_to_little_inplace(timestamp_);
    WriteBuf(buf, &timestamp_, sizeof(timestamp_));

    auto addrRecvService = boost::endian::native_to_little(static_cast<uint64_t>(addrRecvService_));
    WriteBuf(buf, &addrRecvService, sizeof(addrRecvService_));

    WriteBuf(buf, addrRecvIP_, sizeof(addrRecvIP_));
    boost::endian::native_to_big_inplace(addrRecvPort_);
    WriteBuf(buf, &addrRecvPort_, sizeof(addrRecvPort_));

    auto addrTransService = boost::endian::native_to_little(static_cast<uint64_t>(addrTransService_));
    WriteBuf(buf, &addrTransService, sizeof(addrTransService));

    WriteBuf(buf, addrTransIP_, sizeof(addrTransIP_));
    boost::endian::native_to_big_inplace(addrTransPort_);
    WriteBuf(buf, &addrTransPort_, sizeof(addrTransPort_));

    boost::endian::native_to_little_inplace(nonce_);
    WriteBuf(buf, &nonce_, sizeof(nonce_));

    auto userAgentBytes = userAgentBytes_.Bytes();
    WriteBuf(buf, userAgentBytes.data(), userAgentBytes.size());
    if (userAgentBytes_.Value() > 0) {
        WriteBuf(buf, userAgent_.c_str(), userAgentBytes_.Value());
    }

    boost::endian::native_to_little_inplace(startHeight_);
    WriteBuf(buf, &startHeight_, sizeof(startHeight_));

    WriteBuf(buf, &relay_, sizeof(relay_));
}

void VersionMsg::UnPack(const Buffer::Buf& buf)
{
    size_t offset = Header::SIZE;

    offset += ReadBuf(buf, offset, &version_, sizeof(version_));
    boost::endian::little_to_native_inplace(version_);

    uint64_t service;
    offset += ReadBuf(buf, offset, &service, sizeof(service));
    service_ = static_cast<Service>(boost::endian::little_to_native(service));

    offset += ReadBuf(buf, offset, &timestamp_, sizeof(timestamp_));
    boost::endian::little_to_native_inplace(timestamp_);

    uint64_t addrRecvService;
    offset += ReadBuf(buf, offset, &addrRecvService, sizeof(addrRecvService));
    addrRecvService_ = static_cast<Service>(boost::endian::little_to_native(addrRecvService));

    offset += ReadBuf(buf, offset, addrRecvIP_, sizeof(addrRecvIP_));
    offset += ReadBuf(buf, offset, &addrRecvPort_, sizeof(addrRecvPort_));
    boost::endian::big_to_native_inplace(addrRecvPort_);

    uint64_t addrTransService;
    offset += ReadBuf(buf, offset, &addrTransService, sizeof(addrTransService));
    addrTransService_ = static_cast<Service>(boost::endian::little_to_native(addrTransService));

    offset += ReadBuf(buf, offset, addrTransIP_, sizeof(addrTransIP_));

    offset += ReadBuf(buf, offset, &addrTransPort_, sizeof(addrTransPort_));
    boost::endian::big_to_native_inplace(addrTransPort_);

    offset += ReadBuf(buf, offset, &nonce_, sizeof(nonce_));
    boost::endian::little_to_native_inplace(nonce_);

    userAgentBytes_ = CompactSize::MakeCompactSize(buf, offset);
    uint64_t value = userAgentBytes_.Value();
    if (value > 0 && value <= 0xFF) {
        userAgent_.resize(userAgentBytes_.Value());
        offset += ReadBuf(buf, offset, userAgent_.data(), userAgentBytes_.Value());
    }

    offset += ReadBuf(buf, offset, &startHeight_, sizeof(startHeight_));
    boost::endian::native_to_little_inplace(startHeight_);

    if (buf.size() > offset) {
        ReadBuf(buf, offset, &relay_, sizeof(relay_));
    }
}

bool VersionMsg::Validate()
{
    auto& env = Enviroment::GetInstance();
    int64_t now = Now();
    if (std::abs(now - timestamp_) > Enviroment::MAX_TIMESTAMP_DIFF) {
        LOGE(LOG_TAG) << "Too diferent timestamp, now: " << now << ", recv: " << timestamp_;
        return false; 
    }
    return Message::Validate();
}

/*----------------------VerAckMsg--------------------------*/
VerackMsg::VerackMsg()
    : Message(VerackMsg::NAME)
{
    type_ = MessageType::VERACK;
}

std::shared_ptr<Buffer::Buf> VerackMsg::Build(Connection& conn)
{
    std::shared_ptr<Buffer::Buf> buf = std::make_shared<Buffer::Buf>();
    buf->reserve(Header::SIZE);

    hdr_.Pack(*buf);
    hdr_.UpdatePack(*buf);

    LOGD(LOG_TAG) << "Build verack msg";
    // LogHex(LOG_TAG, buf->data(), buf->size());
    return buf;
}

/*----------------------PingMsg--------------------------*/
PingMsg::PingMsg()
    : Message(PingMsg::NAME)
{
    type_ = MessageType::PING;
}

std::shared_ptr<Buffer::Buf> PingMsg::Build(Connection& conn)
{
    std::shared_ptr<Buffer::Buf> buf = std::make_shared<Buffer::Buf>();
    buf->reserve(Header::SIZE + PingMsg::SIZE);

    hdr_.Pack(*buf);

    nonce_ = conn.GetPingNonce();
    Pack(*buf);

    hdr_.UpdatePack(*buf);

    LOGD(LOG_TAG) << "Build ping msg";
    // LogHex(LOG_TAG, buf->data(), buf->size());
    return buf;
}

void PingMsg::Pack(Buffer::Buf& buf)
{
    boost::endian::native_to_little_inplace(nonce_);
    WriteBuf(buf, &nonce_, sizeof(nonce_));
}

void PingMsg::UnPack(const Buffer::Buf& buf)
{
    size_t offset = Header::SIZE;
    offset += ReadBuf(buf, offset, &nonce_, sizeof(nonce_));
    boost::endian::little_to_native_inplace(nonce_);
}

/*----------------------PongMsg--------------------------*/
PongMsg::PongMsg()
    : Message(PongMsg::NAME)
{
    type_ = MessageType::PONG;
}

std::shared_ptr<Buffer::Buf> PongMsg::Build(Connection& conn)
{
    std::shared_ptr<Buffer::Buf> buf = std::make_shared<Buffer::Buf>();
    buf->reserve(Header::SIZE + PongMsg::SIZE);

    hdr_.Pack(*buf);

    nonce_ = conn.GetPongNonce();
    Pack(*buf);

    hdr_.UpdatePack(*buf);

    LOGD(LOG_TAG) << "Build pong msg";
    // LogHex(LOG_TAG, buf->data(), buf->size());
    return buf;
}

void PongMsg::Pack(Buffer::Buf& buf)
{
    boost::endian::native_to_little_inplace(nonce_);
    WriteBuf(buf, &nonce_, sizeof(nonce_));
}

void PongMsg::UnPack(const Buffer::Buf& buf)
{
    size_t offset = Header::SIZE;
    offset += ReadBuf(buf, offset, &nonce_, sizeof(nonce_));
    boost::endian::little_to_native_inplace(nonce_);
}

/*----------------------GetAddrMsg--------------------------*/
GetAddrMsg::GetAddrMsg()
    : Message(GetAddrMsg::NAME)
{
    type_ = MessageType::GETADDR;
}

std::shared_ptr<Buffer::Buf> GetAddrMsg::Build(Connection& conn)
{
    std::shared_ptr<Buffer::Buf> buf = std::make_shared<Buffer::Buf>();
    buf->reserve(Header::SIZE);

    hdr_.Pack(*buf);
    hdr_.UpdatePack(*buf);

    LOGD(LOG_TAG) << "Build getaddr msg";
    // LogHex(LOG_TAG, buf->data(), buf->size());
    return buf;
}

/*----------------------AddrMsg--------------------------*/
AddrMsg::AddrMsg()
    : Message(AddrMsg::NAME)
{
    type_ = MessageType::ADDR;
}

std::shared_ptr<Buffer::Buf> AddrMsg::Build(Connection& conn)
{
    std::shared_ptr<Buffer::Buf> buf = std::make_shared<Buffer::Buf>();
    buf->reserve(Header::SIZE + AddrMsg::SIZE);

    hdr_.Pack(*buf);

    addr_ = NodeManager::GetInstance().GetAvailableAddr();
    Pack(*buf);

    hdr_.UpdatePack(*buf);

    LOGD(LOG_TAG) << "Build addr msg";
    // LogHex(LOG_TAG, buf->data(), buf->size());
    return buf;
}

void AddrMsg::Pack(Buffer::Buf& buf)
{
    CompactSize count(addr_.size());
    auto bytes = count.Bytes();
    WriteBuf(buf, bytes.data(), bytes.size());

    for (const auto& addr : addr_) {
        auto time = boost::endian::native_to_little(addr.time_);
        WriteBuf(buf, &time, sizeof(time));

        auto services = boost::endian::native_to_little(addr.services_);
        WriteBuf(buf, &services, sizeof(services));

        uint8_t ip[16];
        FillIPv6Bytes(addr.ToAsioAddress(), ip);
        WriteBuf(buf, ip, sizeof(ip));

        WriteBuf(buf, &addr.port_, sizeof(addr.port_));
    }
}

void AddrMsg::UnPack(const Buffer::Buf& buf)
{
    size_t offset = Header::SIZE;

    CompactSize count = CompactSize::MakeCompactSize(buf, offset);
    for (int i = 0; i < count.Value(); ++i) {
        addr_.push_back(Address::MakeAddress(buf, offset));
    }
}

/*----------------------AddrV2Msg--------------------------*/
AddrV2Msg::AddrV2Msg()
    : Message(AddrV2Msg::NAME)
{
    type_ = MessageType::ADDRV2;
}

std::shared_ptr<Buffer::Buf> AddrV2Msg::Build(Connection& conn)
{
    std::shared_ptr<Buffer::Buf> buf = std::make_shared<Buffer::Buf>();
    buf->reserve(Header::SIZE + AddrV2Msg::SIZE);

    hdr_.Pack(*buf);

    addr_ = NodeManager::GetInstance().GetAvailableAddr();
    Pack(*buf);

    hdr_.UpdatePack(*buf);

    LOGD(LOG_TAG) << "Build addrv2 msg";
    // LogHex(LOG_TAG, buf->data(), buf->size());
    return buf;
}

void AddrV2Msg::Pack(Buffer::Buf& buf)
{
    CompactSize count(addr_.size());
    auto ipCountBytes = count.Bytes();
    WriteBuf(buf, ipCountBytes.data(), ipCountBytes.size());

    for (const auto& addr : addr_) {
        auto time = boost::endian::native_to_little(addr.time_);
        WriteBuf(buf, &time, sizeof(time));

        CompactSize service(addr.services_);
        auto serviceBytes = service.Bytes();
        WriteBuf(buf, serviceBytes.data(), serviceBytes.size());

        auto networkId = static_cast<uint8_t>(addr.networkId_);
        WriteBuf(buf, &networkId, sizeof(networkId));

        auto ipBytes = CompactSize(addr.address_.size()).Bytes();
        WriteBuf(buf, ipBytes.data(), ipBytes.size());

        WriteBuf(buf, addr.address_.data(), addr.address_.size());

        WriteBuf(buf, &addr.port_, sizeof(addr.port_));
    }
}

void AddrV2Msg::UnPack(const Buffer::Buf& buf)
{
    size_t offset = Header::SIZE;

    CompactSize count = CompactSize::MakeCompactSize(buf, offset);
    for (int i = 0; i < count.Value(); ++i) {
        addr_.push_back(Address::MakeAddress(buf, offset));
    }
}

/*----------------------SendAddrV2Msg--------------------------*/
SendAddrV2Msg::SendAddrV2Msg()
    : Message(SendAddrV2Msg::NAME)
{
    type_ = MessageType::SENDADDRV2;
}

std::shared_ptr<Buffer::Buf> SendAddrV2Msg::Build(Connection& conn)
{
    std::shared_ptr<Buffer::Buf> buf = std::make_shared<Buffer::Buf>();
    buf->reserve(Header::SIZE);

    hdr_.Pack(*buf);
    hdr_.UpdatePack(*buf);

    LOGD(LOG_TAG) << "Build sendaddrv2 msg";
    // LogHex(LOG_TAG, buf->data(), buf->size());
    return buf;
}