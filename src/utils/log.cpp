#include "utils/log.h"

void LogHex(std::string tag, const uint8_t* data, size_t dataLen, size_t startAddress)
{
    const int bytesPerLine = 16;
    
    for (size_t i = 0; i < dataLen; i += bytesPerLine) {
        std::ostringstream oss;
        // 输出地址偏移
        oss << std::hex << std::setw(8) << std::setfill('0')
                  << (startAddress + i) << ": ";
        
        // 输出十六进制内容
        size_t lineEnd = std::min(i + bytesPerLine, dataLen);
        for (size_t j = i; j < lineEnd; ++j) {
            oss << std::uppercase << std::setw(2) << std::setfill('0')
                      << static_cast<int>(data[j]) << std::nouppercase;
            
            // 每两个字节后加一个空格（可选）
            if ((j - i + 1) % 2 == 0 && j != lineEnd - 1) {
                oss << ' ';
            } else if (j != lineEnd - 1) {
                oss << ' ';
            }
        }
        
        // 填充不足16字节的空格（保持对齐）
        if (lineEnd - i < bytesPerLine) {
            int remaining = (bytesPerLine - (lineEnd - i)) * 3;
            if ((bytesPerLine - (lineEnd - i)) % 2 != 0) {
                remaining += 1;
            }
            oss << std::string(remaining, ' ');
        }
        
        // 输出ASCII表示（可选）
        oss << " |";
        for (size_t j = i; j < lineEnd; ++j) {
            char c = static_cast<char>(data[j]);
            oss << (std::isprint(c) ? c : '.');
        }
        oss << "|";

        // 打印日志
        BOOST_LOG_TRIVIAL(info) << tag << ": " << oss.str();
    }
}