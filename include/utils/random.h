#pragma once

#include <random>

class Random {
public:
    static Random& GetInstance() {
        static Random random_;
        return random_;
    }

    template<typename T = int>
    T GetUniformRandom() {
        T a = 0;
        return GetUniformRandom(a);
    }

    template<typename T = int>
    T GetUniformRandom(T a, T b = std::numeric_limits<T>::max()) {
        std::uniform_int_distribution<T> dis(a, b);
        return dis(gen_);
    }

private:
    Random() {
        gen_.seed(rd_());
    }
    Random(const Random&) = delete;

    std::random_device rd_;
    std::mt19937_64 gen_;
};
