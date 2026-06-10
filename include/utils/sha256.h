#pragma once

#include <openssl/evp.h>
#include <string>
#include <vector>

class Sha256 {
public:
    static Sha256& GetInstance() {
        static Sha256 instance_;
        return instance_;
    }

    static const int HASH_SIZE = 32;

    bool Hash(const uint8_t* data, size_t dataLen, std::vector<uint8_t>& result, int hashCount = 1);

private:
    Sha256();
    ~Sha256();

    bool HashInternal(const uint8_t* data, size_t dataLen, std::vector<uint8_t>& result);

    EVP_MD_CTX* ctx_ = nullptr;
    const EVP_MD* md_ = nullptr;
};
