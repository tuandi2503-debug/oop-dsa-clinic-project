#ifndef CLINIC_BENCHMARK_RUNNER_H
#define CLINIC_BENCHMARK_RUNNER_H

#include "Record.h"
#include <string>
#include <vector>

namespace clinic {

struct BenchmarkResult {
    size_t recordCount;
    double csvLoadMs;
    double hashInsertMs;
    double hashLookupMs;
    double heapPushMs;
    double heapPopMs;
    double indexedUpdateMs;
    double timeRangeQueryMs;
};

class BenchmarkRunner {
public:
    // Chạy đo hiệu năng trên một tập file CSV cụ thể (VD: patients_10k.csv)
    static BenchmarkResult runOnFile(const std::string& filePath);

    // Chạy so sánh đối chiếu giữa 2 mốc quy mô (10k vs 100k)
    static void runComparativeBenchmark(const std::string& file10k, const std::string& file100k);

private:
    static void printSingleReport(const BenchmarkResult& res);
};

} // namespace clinic

#endif // CLINIC_BENCHMARK_RUNNER_H