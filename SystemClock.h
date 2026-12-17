#ifndef CLINIC_SYSTEM_CLOCK_H
#define CLINIC_SYSTEM_CLOCK_H

// Tầng: Infrastructure (Adapter cho đồng hồ hệ thống).
// Cài đặt bản thật của clinic::IClock dựa trên std::chrono::system_clock.

#include "VisitStatus.h"

#include <chrono>

namespace clinic {

class SystemClock final : public IClock {
public:
    Timestamp now() const override {
        const auto current = std::chrono::system_clock::now().time_since_epoch();
        return static_cast<Timestamp>(
            std::chrono::duration_cast<std::chrono::seconds>(current).count()
        );
    }
};

} // namespace clinic

#endif // CLINIC_SYSTEM_CLOCK_H