#include "WaitingQueue.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <utility>

WaitingQueue::WaitingQueue(size_t initial_capacity)
{
    if (initial_capacity > 0)
    {
        heap_.reserve(initial_capacity);
    }
}

size_t WaitingQueue::parent(size_t index)
{
    return (index - 1) / 2;
}

size_t WaitingQueue::leftChild(size_t index)
{
    return 2 * index + 1;
}

size_t WaitingQueue::rightChild(size_t index)
{
    return 2 * index + 2;
}

int WaitingQueue::normalizeTriageLevel(int triage_level)
{
    if (triage_level < 1)
        return 1;
    if (triage_level > 5)
        return 5;
    return triage_level;
}

bool WaitingQueue::hasHigherPriority(const WaitingEntry &a, const WaitingEntry &b)
{
    if (a.triage_level != b.triage_level)
    {
        return a.triage_level < b.triage_level; // Mức nhỏ hơn = khẩn cấp hơn
    }
    if (a.arrival_time != b.arrival_time)
    {
        return a.arrival_time < b.arrival_time; // Cùng mức triage: đến trước khám trước
    }
    return a.sequence < b.sequence; // Trùng cả hai: giữ đúng thứ tự đưa vào hàng đợi
}

void WaitingQueue::siftUp(size_t index)
{
    while (index > 0)
    {
        size_t p = parent(index);
        if (hasHigherPriority(heap_[index], heap_[p]))
        {
            std::swap(heap_[index], heap_[p]);
            index = p;
        }
        else
        {
            break;
        }
    }
}

void WaitingQueue::siftDown(size_t index)
{
    const size_t n = heap_.size();
    while (true)
    {
        size_t left = leftChild(index);
        size_t right = rightChild(index);
        size_t highest = index;

        if (left < n && hasHigherPriority(heap_[left], heap_[highest]))
        {
            highest = left;
        }
        if (right < n && hasHigherPriority(heap_[right], heap_[highest]))
        {
            highest = right;
        }

        if (highest != index)
        {
            std::swap(heap_[index], heap_[highest]);
            index = highest;
        }
        else
        {
            break;
        }
    }
}

void WaitingQueue::push(const WaitingEntry &entry)
{
    WaitingEntry item = entry;
    push(std::move(item));
}

void WaitingQueue::push(WaitingEntry &&entry)
{
    entry.triage_level = normalizeTriageLevel(entry.triage_level);
    entry.sequence = next_sequence_++;
    heap_.push_back(std::move(entry));
    siftUp(heap_.size() - 1);
}

const WaitingEntry &WaitingQueue::top() const
{
    if (heap_.empty())
    {
        throw std::out_of_range("WaitingQueue rong: khong co benh nhan nao dang cho.");
    }
    return heap_.front();
}

void WaitingQueue::pop()
{
    if (heap_.empty())
    {
        throw std::out_of_range("WaitingQueue rong: khong the xoa phan tu.");
    }
    if (heap_.size() > 1)
    {
        heap_.front() = std::move(heap_.back());
        heap_.pop_back();
        siftDown(0);
    }
    else
    {
        heap_.pop_back();
    }
}

WaitingEntry WaitingQueue::extractMin()
{
    if (heap_.empty())
    {
        throw std::out_of_range("WaitingQueue rong: khong the lay benh nhan.");
    }
    WaitingEntry result = std::move(heap_.front());
    if (heap_.size() > 1)
    {
        heap_.front() = std::move(heap_.back());
        heap_.pop_back();
        siftDown(0);
    }
    else
    {
        heap_.pop_back();
    }
    return result;
}

void WaitingQueue::buildHeap(const std::vector<WaitingEntry> &entries)
{
    heap_.clear();
    heap_.reserve(entries.size());
    next_sequence_ = 0;

    for (const auto &entry : entries)
    {
        WaitingEntry item = entry;
        item.triage_level = normalizeTriageLevel(item.triage_level);
        item.sequence = next_sequence_++;
        heap_.push_back(std::move(item));
    }

    // Sift-down từ nút nội cuối cùng về gốc: độ phức tạp O(n)
    if (heap_.size() > 1)
    {
        for (size_t i = heap_.size() / 2; i > 0; --i)
        {
            siftDown(i - 1);
        }
    }
}

bool WaitingQueue::isEmpty() const
{
    return heap_.empty();
}

size_t WaitingQueue::size() const
{
    return heap_.size();
}

void WaitingQueue::clear()
{
    heap_.clear();
    next_sequence_ = 0;
}

void WaitingQueue::reserve(size_t capacity)
{
    heap_.reserve(capacity);
}

std::vector<WaitingEntry> WaitingQueue::getTopK(size_t k) const
{
    std::vector<WaitingEntry> result;
    if (heap_.empty() || k == 0)
    {
        return result;
    }

    size_t count = std::min(k, heap_.size());
    result.reserve(count);

    // Sao chép tạm để không làm thay đổi hàng đợi gốc
    WaitingQueue copy = *this;
    for (size_t i = 0; i < count; ++i)
    {
        result.push_back(copy.extractMin());
    }
    return result;
}

std::array<size_t, 6> WaitingQueue::countByTriageLevel() const
{
    std::array<size_t, 6> counts{};
    for (const auto &item : heap_)
    {
        if (item.triage_level >= 1 && item.triage_level <= 5)
        {
            counts[static_cast<size_t>(item.triage_level)]++;
        }
    }
    return counts;
}

void WaitingQueue::printTop(size_t limit) const
{
    if (heap_.empty())
    {
        std::cout << "Hang doi hien dang trong.\n";
        return;
    }

    auto top_list = getTopK(limit);
    std::cout << std::left
              << std::setw(6) << "STT"
              << std::setw(12) << "Ma BN"
              << std::setw(24) << "Ho Ten"
              << std::setw(8) << "Triage"
              << std::setw(22) << "Thoi Gian Den"
              << std::setw(18) << "Khoa" << "\n";
    std::cout << std::string(90, '-') << "\n";

    for (size_t i = 0; i < top_list.size(); ++i)
    {
        const auto &p = top_list[i];
        std::cout << std::left
                  << std::setw(6) << (i + 1)
                  << std::setw(12) << p.patient_id
                  << std::setw(24) << p.full_name
                  << std::setw(8) << p.triage_level
                  << std::setw(22) << p.arrival_time
                  << std::setw(18) << p.department << "\n";
    }
}

bool WaitingQueue::isValidHeap() const
{
    const size_t n = heap_.size();
    for (size_t i = 0; i < n; ++i)
    {
        size_t left = leftChild(i);
        size_t right = rightChild(i);
        if (left < n && hasHigherPriority(heap_[left], heap_[i]))
        {
            return false;
        }
        if (right < n && hasHigherPriority(heap_[right], heap_[i]))
        {
            return false;
        }
    }
    return true;
}

std::string WaitingQueue::triageLevelToString(int triage_level)
{
    switch (triage_level)
    {
    case 1:
        return "Cap cuu toi khan";
    case 2:
        return "Khan cap";
    case 3:
        return "Uu tien";
    case 4:
        return "It khan";
    case 5:
        return "Khong khan";
    default:
        return "Khong xac dinh";
    }
}