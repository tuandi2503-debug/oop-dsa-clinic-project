#ifndef CLINIC_BENCHMARK_RUNNER_H
#define CLINIC_BENCHMARK_RUNNER_H

#include "Record.h"
#include <cstddef>
#include <string>
#include <vector>

namespace clinic {

struct BenchmarkResult {
    std::size_t recordCount;
    double csvLoadMs;        // CsvLoader::loadFromFile
    double csvSaveMs;        // CsvLoader::saveToFile
    double hashInsertMs;     // PatientManager::addPatient (2 bang bam: ma BN + CCCD)
    double hashLookupMs;     // so luot tra cuu CO DINH, khong phu thuoc N
    double heapPushMs;       // WaitingQueue::push tung phan tu
    double heapPopMs;        // WaitingQueue::pop toi khi rong
    double indexedBuildMs;   // IndexedQueue::push tung phan tu
    double indexedUpdateMs;  // so luot updateTriage CO DINH, khong phu thuoc N
    double timeIndexBuildMs; // TimeIndex::buildFromRecords (MergeSort)
    double timeRangeQueryMs; // so truy van countInRange CO DINH, khong phu thuoc N
};

class BenchmarkRunner {
public:
    // Chạy đo hiệu năng trên một file CSV cụ thể (VD: patients_10k.csv).
    // Ném std::runtime_error nếu không mở được file.
    static BenchmarkResult runOnFile(const std::string& filePath);

    // Chạy so sánh đối chiếu giữa 2 mốc quy mô (10k vs 100k)
    static void runComparativeBenchmark(const std::string& file10k, const std::string& file100k);

private:
    static void printSingleReport(const BenchmarkResult& res);
};

} // namespace clinic

#endif // CLINIC_BENCHMARK_RUNNER_H