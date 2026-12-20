#include "BenchmarkRunner.h"

#include "CsvLoader.h"
#include "IndexedQueue.h"
#include "Patient.h"
#include "TimeIndex.h"
#include "WaitingQueue.h"

#include <chrono>
#include <cstdio>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace clinic {

namespace {

using Clock = std::chrono::steady_clock;

double elapsedMs(Clock::time_point from, Clock::time_point to) {
    return std::chrono::duration<double, std::milli>(to - from).count();
}

// So thao tac co dinh cho cac phep do O(1) / O(log N): neu cau truc dung thi
// thoi gian KHI N TANG 10 LAN phai gan nhu khong doi (he so ~1x).
constexpr std::size_t kLookups = 20000;
constexpr std::size_t kUpdates = 5000;
constexpr std::size_t kRangeQueries = 20000;

const char* kTempCsv = "benchmark_tmp.csv";

} // namespace

BenchmarkResult BenchmarkRunner::runOnFile(const std::string& filePath) {
    BenchmarkResult res{};

    // 1. Tang Persistence: doc / ghi CSV bang CsvLoader
    auto t0 = Clock::now();
    std::vector<ClinicRecord> records = CsvLoader::loadFromFile(filePath);  // nem loi neu khong mo duoc file
    auto t1 = Clock::now();
    res.recordCount = records.size();
    res.csvLoadMs = elapsedMs(t0, t1);

    if (records.empty()) {
        return res;
    }
    const std::size_t n = records.size();

    auto s0 = Clock::now();
    CsvLoader::saveToFile(kTempCsv, records);
    auto s1 = Clock::now();
    res.csvSaveMs = elapsedMs(s0, s1);
    std::remove(kTempCsv);

    // 2. MC1: bang bam (PatientManager: tra cuu O(1) theo ma BN va CCCD)
    PatientManager patients;
    patients.reserve(n);

    auto h0 = Clock::now();
    for (const auto& r : records) {
        patients.addPatient(Patient(r.patient_id, r.full_name, r.cccd, r.dob, r.address));
    }
    auto h1 = Clock::now();
    res.hashInsertMs = elapsedMs(h0, h1);

    std::size_t hits = 0;
    auto l0 = Clock::now();
    for (std::size_t i = 0; i < kLookups; ++i) {
        const std::size_t idx = (i * 7919ULL) % n;
        if (patients.findById(records[idx].patient_id) != nullptr) ++hits;
    }
    auto l1 = Clock::now();
    res.hashLookupMs = elapsedMs(l0, l1);
    volatile std::size_t sinkHits = hits;
    (void)sinkHits;

    // 3. MC2: Binary Heap (WaitingQueue) - day roi rut toan bo
    std::vector<WaitingEntry> entries;
    entries.reserve(n);
    for (const auto& r : records) {
        entries.push_back(WaitingEntry{r.patient_id, r.full_name, r.triage_level,
                                       r.arrival_time, r.department, 0});
    }

    WaitingQueue wq(n);
    auto p0 = Clock::now();
    for (const auto& e : entries) wq.push(e);
    auto p1 = Clock::now();
    res.heapPushMs = elapsedMs(p0, p1);

    auto q0 = Clock::now();
    while (!wq.isEmpty()) wq.pop();
    auto q1 = Clock::now();
    res.heapPopMs = elapsedMs(q0, q1);

    // 4. Xung dot (muc 5.4): IndexedQueue - cap nhat dot xuat triage_level
    IndexedQueue iq(n);
    auto i0 = Clock::now();
    for (const auto& r : records) iq.push(r.patient_id, r.triage_level, r.arrival_time);
    auto i1 = Clock::now();
    res.indexedBuildMs = elapsedMs(i0, i1);

    const std::size_t updates = kUpdates < n ? kUpdates : n;
    auto u0 = Clock::now();
    for (std::size_t i = 0; i < updates; ++i) {
        const std::string& id = records[(i * 7919ULL) % n].patient_id;
        const int newLevel = (iq.getTriage(id) == 1) ? 2 : 1;  // luon la thay doi that su
        iq.updateTriage(id, newLevel);
    }
    auto u1 = Clock::now();
    res.indexedUpdateMs = elapsedMs(u0, u1);

    // 5. MC2 (khoang): TimeIndex - MergeSort + tim nhi phan theo arrival_time
    SimpleArray<PatientRecord> data;
    data.reserve(static_cast<int>(n));
    for (const auto& r : records) data.push_back(r);

    TimeIndex timeIdx;
    auto b0 = Clock::now();
    timeIdx.buildFromRecords(data);
    auto b1 = Clock::now();
    res.timeIndexBuildMs = elapsedMs(b0, b1);

    // Do thuan tuy phan tim nhi phan O(log N): dem so ban ghi trong khoang
    // (khong sao chep ban ghi, nen khong bi nhieu boi cap phat bo nho / cache).
    const SimpleArray<PatientRecord>& sorted = timeIdx.getAllRecords();
    const std::size_t k = n > 100 ? 100 : n - 1;  // moi khoang phu ~100 ban ghi lien tiep
    const std::size_t room = n - k;

    std::size_t found = 0;
    auto r0 = Clock::now();
    for (std::size_t i = 0; i < kRangeQueries; ++i) {
        const std::size_t from = (i * 7919ULL) % room;
        const long long start = sorted[static_cast<int>(from)].arrival_time;
        const long long end = sorted[static_cast<int>(from + k)].arrival_time;
        found += static_cast<std::size_t>(timeIdx.countInRange(start, end));
    }
    auto r1 = Clock::now();
    res.timeRangeQueryMs = elapsedMs(r0, r1);
    volatile std::size_t sinkFound = found;
    (void)sinkFound;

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
            auto ratio = [](double big, double small) { return small > 0 ? big / small : 0.0; };
            std::cout << "\n--- HE SO TANG THOI GIAN KHI DU LIEU TANG GAP 10 LAN ---\n"
                      << std::fixed << std::setprecision(2);
            std::cout << "  * Doc file CSV           (Ky vong ~10x - O(N))        : "
                      << ratio(res100k.csvLoadMs, res10k.csvLoadMs) << "x\n";
            std::cout << "  * Tra cuu Hash Table     (Ky vong ~1x  - O(1))        : "
                      << ratio(res100k.hashLookupMs, res10k.hashLookupMs) << "x\n";
            std::cout << "  * Nap Binary Heap        (Ky vong ~11x - O(N log N))  : "
                      << ratio(res100k.heapPushMs, res10k.heapPushMs) << "x\n";
            std::cout << "  * Rut het Binary Heap    (Ky vong ~11x - O(N log N))  : "
                      << ratio(res100k.heapPopMs, res10k.heapPopMs) << "x\n";
            std::cout << "  * Cap nhat IndexedQueue  (Ky vong ~1x  - O(log N))    : "
                      << ratio(res100k.indexedUpdateMs, res10k.indexedUpdateMs) << "x\n";
            std::cout << "  * Xay TimeIndex (Sort)   (Ky vong ~11x - O(N log N))  : "
                      << ratio(res100k.timeIndexBuildMs, res10k.timeIndexBuildMs) << "x\n";
            std::cout << "  * Dem trong khoang      (Ky vong ~1x  - O(log N))    : "
                      << ratio(res100k.timeRangeQueryMs, res10k.timeRangeQueryMs) << "x\n";
            std::cout << "  (Cac moc ~1x co the nhinh hon ly thuyet do cache CPU khi du lieu lon hon.)\n";
        }
    } catch (const std::exception& e) {
        std::cerr << "[Loi Benchmark] " << e.what() << "\n";
    }
}

void BenchmarkRunner::printSingleReport(const BenchmarkResult& res) {
    auto line = [](const char* label, double ms) {
        std::cout << std::left << std::setw(52) << label << ": "
                  << std::right << std::setw(10) << ms << " ms\n";
    };

    std::cout << "\n[Ket qua cho " << res.recordCount << " ban ghi]\n"
              << std::fixed << std::setprecision(3);
    line("  1. Doc file CSV (CsvLoader)", res.csvLoadMs);
    line("  2. Ghi file CSV (CsvLoader)", res.csvSaveMs);
    line("  3. Nap Hash Table (PatientManager)", res.hashInsertMs);
    line("  4. Tra cuu Hash Table, 20.000 luot (MC1)", res.hashLookupMs);
    line("  5. Nap Binary Heap (WaitingQueue)", res.heapPushMs);
    line("  6. Rut tat ca Binary Heap (MC2)", res.heapPopMs);
    line("  7. Nap IndexedQueue", res.indexedBuildMs);
    line("  8. Cap nhat triage IndexedQueue, 5.000 luot", res.indexedUpdateMs);
    line("  9. Xay TimeIndex (MergeSort)", res.timeIndexBuildMs);
    line(" 10. Dem trong khoang TimeIndex, 20.000 truy van", res.timeRangeQueryMs);
}

} // namespace clinic