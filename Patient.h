#pragma once 
// dùng để tránh include nhiều lần trong cùng một file
//(công dụng tương tự với #ifndef, #define, #endif)

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iostream>
#include <list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace clinic {

// Bảng băm tự cài đặt theo phương pháp Separate Chaining (dùng std::list cho từng bucket).
// Template bắt buộc phải nằm trọn trong file header (.h).

template <typename V> // V là kiểu dữ liệu của value trong bảng băm
class CustomHashTable {
public:
    struct Entry {
        std::string key;
        V value;
    };
    //Tránh việc khởi tạo bảng băm với dung lượng quá nhỏ, nên đặt giá trị mặc định là 16 (tối thiểu 8).
    explicit CustomHashTable(std::size_t initialCapacity = 16)
        : buckets_(std::max<std::size_t>(8, initialCapacity)), size_(0) {}

    bool insert(const std::string& key, const V& value) {
        if (contains(key)) return false;

        if (static_cast<double>(size_ + 1) / buckets_.size() > MAX_LOAD_FACTOR) {
            rehash(buckets_.size() * 2);
        }

        buckets_[bucketIndex(key)].push_back({key, value});
        ++size_;
        return true;
    }

    V* find(const std::string& key) {
        auto& bucket = buckets_[bucketIndex(key)];
        auto it = std::find_if(bucket.begin(), bucket.end(),
                               [&](const Entry& e) { return e.key == key; });
        return (it != bucket.end()) ? &it->value : nullptr;
    }

    const V* find(const std::string& key) const {
        const auto& bucket = buckets_[bucketIndex(key)];
        auto it = std::find_if(bucket.begin(), bucket.end(),
                               [&](const Entry& e) { return e.key == key; });
        return (it != bucket.end()) ? &it->value : nullptr;
    }

    bool contains(const std::string& key) const {
        return find(key) != nullptr;
    }

    bool remove(const std::string& key) {
        auto& bucket = buckets_[bucketIndex(key)];
        std::size_t before = bucket.size();
        bucket.remove_if([&](const Entry& e) { return e.key == key; });

        if (bucket.size() < before) {
            --size_;
            return true;
        }
        return false;
    }

    void reserve(std::size_t expectedCount) {
        std::size_t required = static_cast<std::size_t>(std::ceil(expectedCount / MAX_LOAD_FACTOR));
        if (required > buckets_.size()) {
            rehash(required);
        }
    }

    void clear() {
        for (auto& bucket : buckets_) bucket.clear();
        size_ = 0;
    }

    std::size_t size() const { return size_; }
    std::size_t bucketCount() const { return buckets_.size(); }
    double loadFactor() const { return static_cast<double>(size_) / buckets_.size(); }

    std::size_t maxBucketSize() const {
        auto it = std::max_element(buckets_.begin(), buckets_.end(),
                                   [](const auto& a, const auto& b) { return a.size() < b.size(); });
        return (it != buckets_.end()) ? it->size() : 0;
    }

private:
    static constexpr double MAX_LOAD_FACTOR = 0.75;

    std::vector<std::list<Entry>> buckets_;
    std::size_t size_;

    std::size_t bucketIndex(const std::string& key) const {
        return std::hash<std::string>{}(key) % buckets_.size();
    }

    void rehash(std::size_t newBucketCount) {
        std::vector<std::list<Entry>> newBuckets(newBucketCount);
        std::hash<std::string> hasher;

        for (auto& bucket : buckets_) {
            for (auto& entry : bucket) {
                std::size_t newIdx = hasher(entry.key) % newBucketCount;
                newBuckets[newIdx].push_back(std::move(entry));
            }
        }
        buckets_ = std::move(newBuckets);
    }
};

// Lưu 5 thông tin định danh của bệnh nhân.
// Invariant:
// - patient_id khong rong, bat dau bang "BN" va chi gom chu so phia sau.
// - cccd hoac rong "" (benh nhi), hoac dung 12 chu so.
// - full_name khong rong.
class Patient {
public:
    Patient() = default;
    Patient(std::string patientId,
            std::string fullName,
            std::string cccd,
            std::string dob,
            std::string address);

    const std::string& getPatientId() const { return patientId_; }
    const std::string& getFullName() const { return fullName_; }
    const std::string& getCccd() const { return cccd_; }
    const std::string& getDob() const { return dob_; }
    const std::string& getAddress() const { return address_; }

    void setFullName(std::string fullName);
    void setCccd(std::string cccd);
    void setDob(std::string dob);
    void setAddress(std::string address);

    void print(std::ostream& os = std::cout) const;

private:
    std::string patientId_;
    std::string fullName_;
    std::string cccd_;
    std::string dob_;
    std::string address_;
};

// Quản lý danh sách bệnh nhân và tra cứu nhanh O(1) theo cả patient_id và cccd.
// Invariant:
// - patients_ la chu so huu duy nhat (Single Source of Truth) cua moi Patient.
// - Moi Patient* trong idIndex_ va cccdIndex_ luon tro toi mot phan tu ton tai trong patients_ (khong dangling).
// - Khong ton tai 2 benh nhan trung patient_id; khong ton tai 2 benh nhan trung cccd (neu cccd != "").
// - idIndex_.size() == patients_.size().

class PatientManager {
public:
    PatientManager() = default;
    static bool isValidPatientId(const std::string& id);
    static bool isValidCccd(const std::string& cccd);
    void reserve(std::size_t expectedCount);
    bool addPatient(const Patient& patient);

    Patient* findById(const std::string& patientId);
    const Patient* findById(const std::string& patientId) const;

    Patient* findByCccd(const std::string& cccd);
    const Patient* findByCccd(const std::string& cccd) const;

    bool containsId(const std::string& patientId) const;
    bool containsCccd(const std::string& cccd) const;

    bool updatePatient(const std::string& patientId,
                       const std::string& fullName,
                       const std::string& newCccd,
                       const std::string& dob,
                       const std::string& address);

    bool removePatient(const std::string& patientId);
    void clear();

    std::size_t size() const { return patients_.size(); }
    bool empty() const { return patients_.empty(); }

    const std::vector<std::unique_ptr<Patient>>& getAllPatients() const { return patients_; }
    const CustomHashTable<Patient*>& getIdIndex() const { return idIndex_; }
    const CustomHashTable<Patient*>& getCccdIndex() const { return cccdIndex_; }

private:
    std::vector<std::unique_ptr<Patient>> patients_;
    CustomHashTable<Patient*> idIndex_;
    CustomHashTable<Patient*> cccdIndex_;
};

}  // namespace clinic
