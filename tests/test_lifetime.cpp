// tests/test_lifetime.cpp
#include <cassert>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

struct TrackedPatient {
    std::string id;
    explicit TrackedPatient(std::string pid) : id(std::move(pid)) {
        std::cout << "[CREATE]  id=" << id << "  addr=" << this << "\n";
    }
    ~TrackedPatient() {
        std::cout << "[DESTROY] id=" << id << "  addr=" << this << "\n";
    }
};

int main() {
    std::cout << "=== BAT DAU LIFETIME LOG (MC2) ===\n";
    {
        std::vector<std::unique_ptr<TrackedPatient>> patients;
        patients.reserve(1); // Ep vector chi co capacity = 1

        // 1. Tao BN001 va luu con tro quan sat (giong idIndex_ / cccdIndex_)
        patients.push_back(std::make_unique<TrackedPatient>("BN001"));
        TrackedPatient* observerPtr = patients[0].get();
        std::cout << "[OBSERVE] observerPtr tro toi addr=" << observerPtr << "\n";

        // 2. Them BN002 -> vector se reallocate (doi vung nho mang con tro)
        patients.push_back(std::make_unique<TrackedPatient>("BN002"));

        // 3. Chung minh dia chi doi tuong goc tren Heap KHONG DOI (khong dangling)
        assert(patients[0].get() == observerPtr);
        std::cout << "[CHECK]   Sau khi vector reallocate, patients[0].get() == "
                  << patients[0].get() << " (KHONG DOI!)\n";
    } // Ra khoi scope -> unique_ptr tu dong goi destructor (RAII)
    std::cout << "=== KET THUC LIFETIME LOG (khong ro ri bo nho) ===\n";
    return 0;
}