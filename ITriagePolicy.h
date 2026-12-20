// ITriagePolicy.h
#pragma once
#include <string>

// Interface thuan cho chinh sach tinh do uu tien (MC3 - da hinh).
// Nho interface nay, khi them chinh sach moi (VD: VIP, tre em...)
// khong can sua code dung no (khong dung switch/if theo loai).
class ITriagePolicy {
public:
    virtual ~ITriagePolicy() = default;

    // Tra ve diem uu tien: so cang nho cang duoc kham truoc.
    virtual int computePriority(int triageLevel, long long arrivalTime) const = 0;

    virtual std::string name() const = 0;
};

// Bien the 1: Chinh sach chuan (Standard)
// Uu tien triage_level truoc (1 -> 5); cung muc thi ai den truoc kham truoc.
class StandardTriagePolicy : public ITriagePolicy {
public:
    int computePriority(int triageLevel, long long arrivalTime) const override {
        return triageLevel * 1000000 + static_cast<int>(arrivalTime % 1000000);
    }

    std::string name() const override {
        return "Standard";
    }
};

// Bien the 2: Chinh sach chong cho lau (Aging)
// Benh nhan cho lau (moi `minutesPerStep` phut) se duoc giam 1 bac uu tien (khong nho hon 1).
class AgingTriagePolicy : public ITriagePolicy {
public:
    explicit AgingTriagePolicy(long long currentTime, int minutesPerStep = 30)
        : currentTime_(currentTime), minutesPerStep_(minutesPerStep) {}

    int computePriority(int triageLevel, long long arrivalTime) const override {
        long long waited = (currentTime_ > arrivalTime) ? (currentTime_ - arrivalTime) : 0;
        int bonus = static_cast<int>(waited / (minutesPerStep_ * 60));
        int effectiveLevel = (triageLevel - bonus > 1) ? (triageLevel - bonus) : 1;
        return effectiveLevel * 1000000 + static_cast<int>(arrivalTime % 1000000);
    }

    std::string name() const override {
        return "Aging";
    }

private:
    long long currentTime_;
    int minutesPerStep_;
};