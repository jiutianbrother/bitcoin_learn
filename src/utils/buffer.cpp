#include "utils/buffer.h"

#include "utils/log.h"

#define LOG_TAG "Buffer"

void Buffer::AddBuf(std::shared_ptr<Buf> buf)
{
    if (!buf) {
        return;
    }
    buffers_.push_back(buf);
    count_ += buf->size();

    // LOGD(LOG_TAG) << "AddBuf bytes: " << buf->size() << ", count: " << count_;
}

void Buffer::Consume(size_t byteSize)
{
    size_t remain = byteSize;
    while (remain > 0) {
        if (buffers_.empty()) {
            return;
        }
        auto buf = buffers_.front();
        size_t removeSize = std::min(buf->size(), remain);
        if (buf->size() <= remain) {
            buffers_.pop_front();
        } else {
            buf->erase(buf->begin(), buf->begin() + remain);
        }
        remain -= removeSize;
        count_ -= removeSize;
    }
    // LOGD(LOG_TAG) << "Consume bytes: " << byteSize << ", count: " << count_;
}
