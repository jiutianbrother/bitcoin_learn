#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

class Buffer {
public:
    using Buf = std::vector<uint8_t>;

    void AddBuf(std::shared_ptr<Buf> buf);
    std::shared_ptr<Buf> GetBuf() {
        return buffers_.empty() ? nullptr : buffers_.front();
    }
    void Consume(size_t byteSize);
    template<typename T>
    int ReadBuf(size_t offset, T* data, size_t dataCount);

    size_t Size() const {
        return count_;
    }
    bool Avaiable(size_t count) {
        return Size() >= count;
    }

private:
    std::deque<std::shared_ptr<Buf>> buffers_;
    size_t count_ = 0;
};

template<typename T>
int Buffer::ReadBuf(size_t offset, T* data, size_t dataCount)
{
    auto* ptr = reinterpret_cast<uint8_t *>(data);

    if (!Avaiable(offset + dataCount)) {
        return -1;
    }

    /* Move to offset */
    size_t pos = 0;
    auto it = buffers_.begin();
    auto buf = **it;
    for(; (pos + buf.size()) < offset; ++it, buf = *(*it)) {
        pos += buf.size();
    }

    /* Read*/
    int readLen = 0;
    size_t startOffset = offset - pos;
    while (dataCount > 0) {
        size_t copySize = std::min(buf.size() - startOffset, dataCount);
        std::copy(buf.data() + startOffset, buf.data() + startOffset + copySize, ptr + readLen);
        if (copySize < dataCount) {
            ++it;
            buf = **it;
            startOffset = 0;
        }
        readLen += copySize;
        dataCount -= copySize;
    }
    return readLen;
}

template<typename T>
void WriteBuf(Buffer::Buf& buf, const T* data, size_t dataCount)
{
    const auto* ptr = reinterpret_cast<const uint8_t*>(data);
    buf.insert(buf.end(), ptr, ptr + dataCount);
}

template<typename OutputIt, typename T>
void UpdateBuf(OutputIt dstFirst, const T* data, size_t dataCount)
{
    const auto* ptr = reinterpret_cast<const uint8_t*>(data);
    std::copy(ptr, ptr + dataCount, dstFirst);
}

template<typename T>
int ReadBuf(const Buffer::Buf& buf, size_t offset, T* data, size_t dataCount)
{
    auto* ptr = reinterpret_cast<uint8_t *>(data);
    std::copy(buf.begin() + offset, buf.begin() + offset + dataCount, ptr);
    return dataCount;
}
