#ifndef CLINIC_RECORD_H
#define CLINIC_RECORD_H

#include "TimeIndex.h"

namespace clinic {

// Bản ghi 9 cột của file CSV chính là PatientRecord (TimeIndex.h):
//   patient_id, full_name, cccd, dob, address, arrival_time, triage_level, department, status
// Dùng chung một kiểu để CsvLoader, TimeIndex, ClinicSystem và BenchmarkRunner
// trao đổi dữ liệu trực tiếp, không phải chuyển đổi qua lại.
using ClinicRecord = ::PatientRecord;

} // namespace clinic

#endif // CLINIC_RECORD_H
