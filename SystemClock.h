#pragma once
#include "VisitStatus.h"
#include <chrono>

namespace clinic {

class SystemClock : public IClock {
public:
    long long now() const override {
        auto currentTime = std::chrono::system_clock::now();
        return std::chrono::duration_cast<std::chrono::seconds>(
                   currentTime.time_since_epoch())
            .count();
    }
};

} // namespace clinic