#include <cassert>
#include <iostream>
#include "FakeClock.h"

int main() {
    FakeClock clock(1000);
    assert(clock.now() == 1000);

    clock.advance(1800); // Tua nhanh 30 phut (1800 giay)
    assert(clock.now() == 2800);

    std::cout << "IClock & FakeClock OK!\n";
    return 0;
}