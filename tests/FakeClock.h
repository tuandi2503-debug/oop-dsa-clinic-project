
#pragma once
#include "../IClock.h"

// Dong ho gia dung cho unit test: chu dong dat va tua thoi gian.

class FakeClock : public clinic::IClock {
public:
    explicit FakeClock(long long initialTime = 1000) : current_(initialTime) {}

    long long now() const override {
        return current_;
    }

    // Tua nhanh thoi gian them `seconds` giay
    void advance(long long seconds) {
        current_ += seconds;
    }

    void setTime(long long newTime) {
        current_ = newTime;
    }

private:
    long long current_;
};