#include "utils/sha256.h"

Sha256::Sha256()
{
    ctx_ = EVP_MD_CTX_new();
    md_ = EVP_sha256(); 
}

Sha256::~Sha256()
{
    if (ctx_) {
        EVP_MD_CTX_free(ctx_);
    }
}

bool Sha256::Hash(const uint8_t* data, size_t dataLen, std::vector<uint8_t>& result, int hashCount)
{
    if (result.size() != Sha256::HASH_SIZE || hashCount <= 0)
        return false;

    for (int i = 0; i < hashCount; ++i) {
        bool ret;
        if (i == 0)
            ret = HashInternal(data, dataLen, result);
        else
            ret = HashInternal(result.data(), result.size(), result);
        if (!ret)
            return false;
    }
    return true;
}

bool Sha256::HashInternal(const uint8_t* data, size_t dataLen, std::vector<uint8_t>& result)
{
    unsigned int length = 0;

    if (EVP_DigestInit_ex(ctx_, md_, nullptr) != 1)
        return false;
    if (EVP_DigestUpdate(ctx_, data, dataLen) != 1)
        return false;
    if (EVP_DigestFinal_ex(ctx_, result.data(), &length) != 1)
        return false;
    if (length != Sha256::HASH_SIZE)
        return false;
    return true;
}
