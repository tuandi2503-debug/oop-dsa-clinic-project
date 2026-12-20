#include <cassert>
#include <iostream>
#include "../ITriagePolicy.h"
#include "FakeClock.h"

int main() {
    // Gia lap benh nhan A (muc 3, den luc t = 1000) va benh nhan B (muc 2, den luc t = 4600)
    long long arrivalA = 1000;
    long long arrivalB = 4600;

    // 1. Dung Standard: B (muc 2) luon uu tien hon A (muc 3)
    StandardTriagePolicy stdPolicy;
    assert(stdPolicy.computePriority(2, arrivalB) < stdPolicy.computePriority(3, arrivalA));

    // 2. Dung Aging + FakeClock: tua nhanh 1 tieng (3600s) sau khi A den -> t = 4600
    FakeClock clock(arrivalA);
    clock.advance(3600); // A da cho 60 phut -> duoc giam 2 bac (3 -> 1)
    AgingTriagePolicy agingPolicy(clock.now(), 30);

    // Luc nay A (cho 60p, effectiveLevel = 1) duoc uu tien hon B (moi den, effectiveLevel = 2)
    assert(agingPolicy.computePriority(3, arrivalA) < agingPolicy.computePriority(2, arrivalB));

    std::cout << "ITriagePolicy (Standard & Aging) OK!\n";
    return 0;
}