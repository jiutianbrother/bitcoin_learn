#pragma once

#include <boost/log/core.hpp>
#include <boost/log/trivial.hpp>
#include <boost/log/expressions.hpp>
#include <iomanip>
#include <string>
#include <sstream>

#define LOGD(TAG)    BOOST_LOG_TRIVIAL(debug) << TAG << ": "
#define LOGI(TAG)    BOOST_LOG_TRIVIAL(info) << TAG << ": "
#define LOGW(TAG)    BOOST_LOG_TRIVIAL(warning) << TAG << ": "
#define LOGE(TAG)    BOOST_LOG_TRIVIAL(error) << TAG << ": "
#define LOGF(TAG)    BOOST_LOG_TRIVIAL(fatal) << TAG << ": "

template<typename T>
std::string HexString(const T* data, size_t dataLen)
{
    auto* ptr = reinterpret_cast<const uint8_t *>(data);
    std::stringstream ss;
    for (int i = 0; i < dataLen; ++i) {
        ss << std::hex << std::uppercase << std::setw(2) << std::setfill('0') << static_cast<int>(ptr[i]);
    }
    return ss.str();
}

void LogHex(std::string tag, const uint8_t* data, size_t dataLen, size_t startAddress = 0);
