#include "BenchmarkRunner.h"
#include "CsvLoader.h"
#include <chrono>
#include <iomanip>
#include <iostream>

// =========================================================================
// [TÍCH HỢP] Bỏ comment các dòng include dưới đây khi 6 thành viên nộp file .h
// #include "Patient.h"           // Tuấn Dĩ
// #include "WaitingQueue.h"      // Minh Phúc
// #include "IndexedQueue.h"      // Kim Hậu
// #include "TimeIndex.h"         // Tường Vi
// #include "DepartmentManager.h" // Hùng
// #include "VisitStatus.h"       // Thư
// =========================================================================

namespace clinic {

BenchmarkResult BenchmarkRunner::runOnFile(const std::string& filePath) {
    using Clock = std::chrono::high_resolution_clock;
    using Ms = std::chrono::duration<double, std::milli>;

    BenchmarkResult res{};

    // 1. Đo thời gian nạp dữ liệu từ tầng Persistence (CsvLoader)
    auto t0 = Clock::now();
    std::vector<ClinicRecord> records = CsvLoader::loadFromFile(filePath);
    auto t1 = Clock::now();
    res.recordCount = records.size();
    res.csvLoadMs = Ms(t1 - t0).count();

    if (records.empty()) {
        return res;
    }

    // 2. Đo MC1: Nạp và tra cứu O(1) trên CustomHashTable (Tuấn Dĩ - Patient.h)
    auto t2 = Clock::now();
    // [TÍCH HỢP]
    // CustomHashTable patientTable(records.size() * 2);
    // for (const auto& r : records) { patientTable.insert(r); }
    auto t3 = Clock::now();
    res.hashInsertMs = Ms(t3 - t2).count();

    auto t4 = Clock::now();
    // [TÍCH HỢP] Tra cứu thử 1.000 khóa ngẫu nhiên theo patient_id & cccd
    // for (size_t i = 0; i < records.size(); i += 10) {
    //     auto found = patientTable.findById(records[i].patient_id);
    //     (void)found;
    // }
    auto t5 = Clock::now();
    res.hashLookupMs = Ms(t5 - t4).count();

    // 3. Đo MC2 (Cực trị): Đẩy và rút toàn bộ hàng đợi Binary Heap (Minh Phúc - WaitingQueue.h)
    auto t6 = Clock::now();
    // [TÍCH HỢP]
    // WaitingQueue wq;
    // for (const auto& r : records) { wq.push(r); }
    auto t7 = Clock::now();
    res.heapPushMs = Ms(t7 - t6).count();

    auto t8 = Clock::now();
    // [TÍCH HỢP]
    // while (!wq.empty()) { wq.popNext(); }
    auto t9 = Clock::now();
    res.heapPopMs = Ms(t9 - t8).count();

    // 4. Đo Xung đột (Mục 5.4): Cập nhật đột xuất triage_level (Kim Hậu - IndexedQueue.h)
    auto t10 = Clock::now();
    // [TÍCH HỢP]
    // IndexedQueue iq;
    // for (const auto& r : records) { iq.insert(r); }
    // for (size_t i = 0; i < records.size(); i += 20) {
    //     iq.updatePriority(records[i].patient_id, 1); // Nâng lên cấp cứu tối khẩn
    // }
    auto t11 = Clock::now();
    res.indexedUpdateMs = Ms(t11 - t10).count();

    // 5. Đo MC2 (Khoảng): Truy vấn theo khoảng arrival_time (Tường Vi - TimeIndex.h)
    long long minTime = records.front().arrival_time;
    long long maxTime = records.back().arrival_time;
    long long midTime = minTime + (maxTime - minTime) / 2;

    auto t12 = Clock::now();
    // [TÍCH HỢP]
    // TimeIndex timeIdx;
    // timeIdx.build(records);
    // auto rangeRes = timeIdx.queryRange(minTime, midTime);
    // (void)rangeRes;
    auto t13 = Clock::now();
    res.timeRangeQueryMs = Ms(t13 - t12).count();

    return res;
}

void BenchmarkRunner::runComparativeBenchmark(const std::string& file10k, const std::string& file100k) {
    std::cout << "\n====================================================================\n";
    std::cout << "  CHAY BENCHMARK HIEU NANG (DOI CHIEU QUY MO 10.000 VS 100.000)\n";
    std::cout << "====================================================================\n";

    try {
        BenchmarkResult res10k = runOnFile(file10k);
        printSingleReport(res10k);

        BenchmarkResult res100k = runOnFile(file100k);
        printSingleReport(res100k);

        if (res10k.recordCount > 0 && res100k.recordCount > 0) {
            std::cout << "\n--- HE SO TANG THOI GIAN KHI DU LIEU TANG GAP 10 LAN ---\n";
            if (res10k.hashLookupMs > 0)
                std::cout << "  * Tra cuu Hash Table (Ky vong ~1x - O(1))      : "
                          << std::fixed << std::setprecision(2)
                          << (res100k.hashLookupMs / res10k.hashLookupMs) << "x\n";
            if (res10k.heapPushMs > 0)
                std::cout << "  * Nap Binary Heap (Ky vong ~11x - O(N log N))  : "
                          << std::fixed << std::setprecision(2)
                          << (res100k.heapPushMs / res10k.heapPushMs) << "x\n";
        }
    } catch (const std::exception& e) {
        std::cerr << "[Loi Benchmark] " << e.what() << "\n";
    }
}

void BenchmarkRunner::printSingleReport(const BenchmarkResult& res) {
    std::cout << "\n[Ket qua cho " << res.recordCount << " ban ghi]\n";
    std::cout << std::left << std::setw(42) << "  1. Nap file CSV (Persistence)"
              << ": " << std::fixed << std::setprecision(3) << res.csvLoadMs << " ms\n";
    std::cout << std::left << std::setw(42) << "  2. Nap Hash Table (Tuan Di)"
              << ": " << res.hashInsertMs << " ms\n";
    std::cout << std::left << std::setw(42) << "  3. Tra cuu Hash Table (MC1)"
              << ": " << res.hashLookupMs << " ms\n";
    std::cout << std::left << std::setw(42) << "  4. Nap Binary Heap (Minh Phuc)"
              << ": " << res.heapPushMs << " ms\n";
    std::cout << std::left << std::setw(42) << "  5. Rut tat ca Binary Heap (MC2)"
              << ": " << res.heapPopMs << " ms\n";
    std::cout << std::left << std::setw(42) << "  6. Cap nhat IndexedQueue (Kim Hau)"
              << ": " << res.indexedUpdateMs << " ms\n";
    std::cout << std::left << std::setw(42) << "  7. Truy van khoang TimeIndex (Tuong Vi)"
              << ": " << res.timeRangeQueryMs << " ms\n";
}

} // namespace clinic