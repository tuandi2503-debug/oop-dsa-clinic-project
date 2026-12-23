"""Bản dịch Python của 3 module lõi từ dự án C++ oop-dsa-clinic-project.

Các module được dịch trực tiếp từ mã nguồn gốc:
1. Logic phân tích thời gian đến (IndexedQueue.cpp::iq_detail, parseArrivalTime)
2. Hàng đợi ưu tiên có chỉ mục + UndoStack (IndexedQueue.h, IndexedQueue.cpp)
3. Quản lý 8 chuyên khoa và hàng chờ FIFO (DepartmentManager.h)
"""

from collections import deque
from dataclasses import dataclass
from enum import IntEnum
from typing import Optional

# Giới hạn số nguyên 64-bit có dấu tương đương LLONG_MAX trong <climits>
_LLONG_MAX = (1 << 63) - 1


# =====================================================================
# 1. CHUYEN DOI THOI GIAN  ->  so nguyen YYYYMMDDHHMMSS
# =====================================================================

# Dịch từ IndexedQueue.cpp::iq_detail::isDigit
def _is_digit(c: str) -> bool:
    return "0" <= c <= "9"


# Dịch từ IndexedQueue.cpp::iq_detail::isSpace
def _is_space(c: str) -> bool:
    return c in (" ", "\t", "\r", "\n")


# Dịch từ IndexedQueue.cpp::iq_detail::readNum
def _read_num(s: str, p: int, max_digits: int) -> tuple[bool, int, int, int]:
    """Đọc dãy chữ số ASCII từ vị trí p, tối đa max_digits chữ số.

    Trả về (ok, vị_trí_mới, giá_trị, số_chữ_số).
    """
    val = 0
    digits = 0
    n = len(s)
    while p < n and _is_digit(s[p]):
        if digits >= max_digits:
            return False, p, val, digits
        val = val * 10 + (ord(s[p]) - ord("0"))
        digits += 1
        p += 1
    return digits > 0, p, val, digits


# Dịch từ IndexedQueue.cpp::iq_detail::daysInMonth
def _days_in_month(year: int, month: int) -> int:
    d = (31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31)
    leap = (year % 400 == 0) or (year % 4 == 0 and year % 100 != 0)
    if month == 2 and leap:
        return 29
    return d[month - 1]


# Dịch từ IndexedQueue.cpp::parseArrivalTime
def parse_arrival_time(text: str) -> int:
    """Chuyển chuỗi thời gian thành số nguyên YYYYMMDDHHMMSS.

    Chấp nhận:
      - YYYY-MM-DD / YYYY/MM/DD (giờ mặc định 00:00:00)
      - DD-MM-YYYY / DD/MM/YYYY (năm ở cuối, 4 chữ số)
      - Phần giờ tùy chọn: [T|t|khoảng trắng] HH:MM[:SS[(.|,)fff]]
    Trả về -1 nếu sai định dạng hoặc ngày giờ không hợp lệ.
    """
    # Cắt khoảng trắng hai đầu (chỉ ' ', '\t', '\r', '\n' như C++)
    b = 0
    e = len(text)
    while b < e and _is_space(text[b]):
        b += 1
    while e > b and _is_space(text[e - 1]):
        e -= 1
    if b == e:
        return -1
    t = text[b:e]
    n = len(t)

    p = 0
    ok, p, a, da = _read_num(t, p, 4)
    if not ok:
        return -1
    if p >= n or t[p] not in ("-", "/"):
        return -1
    sep = t[p]
    p += 1
    ok, p, m, dm = _read_num(t, p, 2)
    if not ok:
        return -1
    if p >= n or t[p] != sep:
        return -1
    p += 1
    ok, p, c, dc = _read_num(t, p, 4)
    if not ok:
        return -1

    if da == 4 and dc <= 2:  # YYYY-MM-DD
        year, month, day = a, m, c
    elif dc == 4 and da <= 2:  # DD-MM-YYYY
        day, month, year = a, m, c
    else:
        return -1

    hour = 0
    minute = 0
    second = 0

    if p < n:
        if t[p] in ("T", "t"):
            p += 1
        elif _is_space(t[p]):
            while p < n and _is_space(t[p]):
                p += 1
        else:
            return -1

        ok, p, hour, _ = _read_num(t, p, 2)
        if not ok:
            return -1
        if p >= n or t[p] != ":":
            return -1
        p += 1
        ok, p, minute, _ = _read_num(t, p, 2)
        if not ok:
            return -1

        if p < n and t[p] == ":":
            p += 1
            ok, p, second, _ = _read_num(t, p, 2)
            if not ok:
                return -1
            if p < n and t[p] in (".", ","):
                p += 1
                frac = 0
                while p < n and _is_digit(t[p]):
                    p += 1
                    frac += 1
                if frac == 0:
                    return -1

        if p != n:
            return -1

    if year < 1 or month < 1 or month > 12:
        return -1
    if day < 1 or day > _days_in_month(year, month):
        return -1
    if hour > 23 or minute > 59 or second > 59:
        return -1

    return (
        year * 10000000000
        + month * 100000000
        + day * 1000000
        + hour * 10000
        + minute * 100
        + second
    )


# =====================================================================
# 2. QUEUE ENTRY & UNDO RECORD & UNDO STACK
# =====================================================================

# Dịch từ IndexedQueue.h::QueueEntry
@dataclass
class QueueEntry:
    patient_id: str = ""
    triage_level: int = 5
    arrival_time: int = 0
    seq: int = 0


# Dịch từ IndexedQueue.h::UndoRecord
@dataclass
class UndoRecord:
    patient_id: str = ""
    seq: int = 0
    old_triage: int = 5
    new_triage: int = 5


# Dịch từ IndexedQueue.h::UndoStack và IndexedQueue.cpp::UndoStack
class UndoStack:
    """Ngăn xếp hoàn tác dạng bộ đệm vòng tròn, tự bỏ phần tử cũ nhất khi đầy.

    Dùng collections.deque(maxlen=max_size) thay cho mảng động vòng tròn C++.
    """

    # Dịch từ IndexedQueue.cpp::UndoStack::UndoStack
    def __init__(self, max_size: int = 1000) -> None:
        self._max_size = max(0, max_size)
        self._data: deque[UndoRecord] = (
            deque(maxlen=self._max_size) if self._max_size > 0 else deque()
        )

    # Dịch từ IndexedQueue.cpp::UndoStack::push
    def push(self, r: UndoRecord) -> None:
        if self._max_size == 0:
            return
        self._data.append(
            UndoRecord(
                patient_id=r.patient_id,
                seq=r.seq,
                old_triage=r.old_triage,
                new_triage=r.new_triage,
            )
        )

    # Dịch từ IndexedQueue.cpp::UndoStack::pop
    def pop(self) -> Optional[UndoRecord]:
        if not self._data:
            return None
        return self._data.pop()

    # Dịch từ IndexedQueue.h::UndoStack::empty
    def empty(self) -> bool:
        return len(self._data) == 0

    # Dịch từ IndexedQueue.h::UndoStack::size
    def size(self) -> int:
        return len(self._data)

    # Dịch từ IndexedQueue.h::UndoStack::limit
    def limit(self) -> int:
        return self._max_size

    # Dịch từ IndexedQueue.cpp::UndoStack::clear
    def clear(self) -> None:
        self._data.clear()


# =====================================================================
# 3. INDEXED PRIORITY QUEUE
# =====================================================================

# Dịch từ IndexedQueue.h::IndexedQueue và IndexedQueue.cpp::IndexedQueue
class IndexedQueue:
    """Hàng đợi ưu tiên có chỉ mục (min-heap + bảng băm vị trí) kèm UndoStack.

    Dùng dict[str, int] thay cho bảng băm nối kết tự cài trong C++
    và list[QueueEntry] thay cho mảng heap động cấp phát thủ công.

    Thứ tự ưu tiên (a đứng trước b):
      1) triage_level nhỏ hơn (1 = Cấp cứu tối khẩn ... 5 = Không khẩn)
      2) arrival_time sớm hơn
      3) seq nhỏ hơn (vào hàng đợi trước)
    """

    # Dịch từ IndexedQueue.cpp::IndexedQueue::IndexedQueue
    def __init__(self, initial_cap: int = 1024, undo_limit: int = 1000) -> None:
        # initial_cap được giữ để đồng bộ chữ ký constructor với C++
        self._initial_cap = 16 if initial_cap < 16 else initial_cap
        self._index_map: dict[str, int] = {}
        self._heap: list[QueueEntry] = []
        self._next_seq: int = 0
        self._undo = UndoStack(undo_limit)

    # Dịch từ IndexedQueue.cpp::IndexedQueue::before
    @staticmethod
    def _before(a: QueueEntry, b: QueueEntry) -> bool:
        if a.triage_level != b.triage_level:
            return a.triage_level < b.triage_level
        if a.arrival_time != b.arrival_time:
            return a.arrival_time < b.arrival_time
        return a.seq < b.seq

    # Dịch từ IndexedQueue.cpp::IndexedQueue::place
    def _place(self, i: int, e: QueueEntry) -> None:
        self._heap[i] = e
        self._index_map[e.patient_id] = i

    # Dịch từ IndexedQueue.cpp::IndexedQueue::siftUp
    def _sift_up(self, i: int) -> None:
        e = self._heap[i]
        while i > 0:
            par = (i - 1) // 2
            if not self._before(e, self._heap[par]):
                break
            self._place(i, self._heap[par])
            i = par
        self._place(i, e)

    # Dịch từ IndexedQueue.cpp::IndexedQueue::siftDown
    def _sift_down(self, i: int) -> None:
        e = self._heap[i]
        n = len(self._heap)
        while True:
            l = 2 * i + 1
            if l >= n:
                break
            r = l + 1
            c = l
            if r < n and self._before(self._heap[r], self._heap[l]):
                c = r
            if not self._before(self._heap[c], e):
                break
            self._place(i, self._heap[c])
            i = c
        self._place(i, e)

    # Dịch từ IndexedQueue.cpp::IndexedQueue::removeAt
    def _remove_at(self, i: int) -> None:
        del self._index_map[self._heap[i].patient_id]
        last = self._heap.pop()
        if i == len(self._heap):
            return
        self._place(i, last)
        if i > 0 and self._before(self._heap[i], self._heap[(i - 1) // 2]):
            self._sift_up(i)
        else:
            self._sift_down(i)

    # Dịch từ IndexedQueue.cpp::IndexedQueue::applyTriageAt
    def _apply_triage_at(self, i: int, level: int) -> None:
        old = self._heap[i].triage_level
        if old == level:
            return
        self._heap[i].triage_level = level
        if level < old:
            self._sift_up(i)
        else:
            self._sift_down(i)

    # Dịch từ IndexedQueue.cpp::IndexedQueue::push
    def push(self, patient_id: str, triage_level: int, arrival_time: int) -> bool:
        if not patient_id:
            return False
        if triage_level < 1 or triage_level > 5:
            return False
        if arrival_time < 0:
            return False
        if patient_id in self._index_map:
            return False
        if self._next_seq == _LLONG_MAX:
            return False

        e = QueueEntry(
            patient_id=patient_id,
            triage_level=triage_level,
            arrival_time=arrival_time,
            seq=self._next_seq,
        )
        pos = len(self._heap)
        self._index_map[patient_id] = pos
        self._heap.append(e)
        self._next_seq += 1
        self._sift_up(pos)
        return True

    # Dịch từ IndexedQueue.cpp::IndexedQueue::pushTimeStr
    def push_time_str(
        self, patient_id: str, triage_level: int, arrival_time_str: str
    ) -> bool:
        return self.push(patient_id, triage_level, parse_arrival_time(arrival_time_str))

    # Dịch từ IndexedQueue.h::IndexedQueue::empty
    def empty(self) -> bool:
        return len(self._heap) == 0

    # Dịch từ IndexedQueue.h::IndexedQueue::size
    def size(self) -> int:
        return len(self._heap)

    # Dịch từ IndexedQueue.cpp::IndexedQueue::contains
    def contains(self, patient_id: str) -> bool:
        return patient_id in self._index_map

    # Dịch từ IndexedQueue.cpp::IndexedQueue::top
    def top(self) -> Optional[QueueEntry]:
        if not self._heap:
            return None
        e = self._heap[0]
        return QueueEntry(e.patient_id, e.triage_level, e.arrival_time, e.seq)

    # Dịch từ IndexedQueue.cpp::IndexedQueue::getTriage
    def get_triage(self, patient_id: str) -> int:
        idx = self._index_map.get(patient_id)
        return self._heap[idx].triage_level if idx is not None else -1

    # Dịch từ IndexedQueue.cpp::IndexedQueue::getEntry
    def get_entry(self, patient_id: str) -> Optional[QueueEntry]:
        idx = self._index_map.get(patient_id)
        if idx is None:
            return None
        e = self._heap[idx]
        return QueueEntry(e.patient_id, e.triage_level, e.arrival_time, e.seq)

    # Dịch từ IndexedQueue.cpp::IndexedQueue::pop
    def pop(self) -> Optional[QueueEntry]:
        if not self._heap:
            return None
        out = self._heap[0]
        self._remove_at(0)
        return out

    # Dịch từ IndexedQueue.cpp::IndexedQueue::remove
    def remove(self, patient_id: str) -> bool:
        idx = self._index_map.get(patient_id)
        if idx is None:
            return False
        self._remove_at(idx)
        return True

    # Dịch từ IndexedQueue.cpp::IndexedQueue::clear
    def clear(self) -> None:
        self._index_map.clear()
        self._heap.clear()
        self._undo.clear()

    # Dịch từ IndexedQueue.cpp::IndexedQueue::updateTriage
    def update_triage(self, patient_id: str, new_level: int) -> bool:
        if new_level < 1 or new_level > 5:
            return False
        idx = self._index_map.get(patient_id)
        if idx is None:
            return False
        old = self._heap[idx].triage_level
        if old == new_level:
            return False

        self._undo.push(
            UndoRecord(
                patient_id=patient_id,
                seq=self._heap[idx].seq,
                old_triage=old,
                new_triage=new_level,
            )
        )
        self._apply_triage_at(idx, new_level)
        return True

    # Dịch từ IndexedQueue.cpp::IndexedQueue::undo
    def undo(self) -> Optional[UndoRecord]:
        while True:
            r = self._undo.pop()
            if r is None:
                return None
            idx = self._index_map.get(r.patient_id)
            if idx is None:
                continue
            if self._heap[idx].seq != r.seq:
                continue
            self._apply_triage_at(idx, r.old_triage)
            return r

    # Dịch từ IndexedQueue.h::IndexedQueue::canUndo
    def can_undo(self) -> bool:
        return not self._undo.empty()

    # Dịch từ IndexedQueue.h::IndexedQueue::undoCount
    def undo_count(self) -> int:
        return self._undo.size()

    # Dịch từ IndexedQueue.h::IndexedQueue::clearUndo
    def clear_undo(self) -> None:
        self._undo.clear()

    # Dịch từ IndexedQueue.cpp::IndexedQueue::at
    def at(self, i: int) -> QueueEntry:
        if i < 0 or i >= len(self._heap):
            raise IndexError("IndexedQueue.at - invalid index")
        e = self._heap[i]
        return QueueEntry(e.patient_id, e.triage_level, e.arrival_time, e.seq)

    # Dịch từ IndexedQueue.cpp::IndexedQueue::copySorted
    def copy_sorted(self, max_count: int) -> list[QueueEntry]:
        if max_count <= 0 or not self._heap:
            return []
        tmp = sorted(
            self._heap,
            key=lambda e: (e.triage_level, e.arrival_time, e.seq),
        )
        n = min(len(tmp), max_count)
        return [
            QueueEntry(e.patient_id, e.triage_level, e.arrival_time, e.seq)
            for e in tmp[:n]
        ]

    # Dịch từ IndexedQueue.cpp::IndexedQueue::isValid
    def is_valid(self) -> bool:
        if len(self._index_map) != len(self._heap):
            return False
        for i, entry in enumerate(self._heap):
            if i > 0 and self._before(entry, self._heap[(i - 1) // 2]):
                return False
            if self._index_map.get(entry.patient_id) != i:
                return False
        return True


# =====================================================================
# 4. QUAN LY HANG CHO CHUYEN KHOA (DepartmentManager)
# =====================================================================

# Dịch từ DepartmentManager.h::DepartmentId
class DepartmentId(IntEnum):
    EMERGENCY = 0
    CARDIOLOGY = 1
    GENERAL_MEDICINE = 2
    PEDIATRICS = 3
    OBSTETRICS_GYNECOLOGY = 4
    DERMATOLOGY = 5
    DENTISTRY = 6
    ENT = 7


DEPARTMENT_COUNT = 8

# Dịch từ DepartmentManager.h::allDepartmentIds
ALL_DEPARTMENT_IDS: tuple[DepartmentId, ...] = (
    DepartmentId.EMERGENCY,
    DepartmentId.CARDIOLOGY,
    DepartmentId.GENERAL_MEDICINE,
    DepartmentId.PEDIATRICS,
    DepartmentId.OBSTETRICS_GYNECOLOGY,
    DepartmentId.DERMATOLOGY,
    DepartmentId.DENTISTRY,
    DepartmentId.ENT,
)

_DEPARTMENT_NAMES: dict[DepartmentId, str] = {
    DepartmentId.EMERGENCY: "Cấp cứu",
    DepartmentId.CARDIOLOGY: "Tim mạch",
    DepartmentId.GENERAL_MEDICINE: "Nội tổng quát",
    DepartmentId.PEDIATRICS: "Nhi",
    DepartmentId.OBSTETRICS_GYNECOLOGY: "Sản phụ khoa",
    DepartmentId.DERMATOLOGY: "Da liễu",
    DepartmentId.DENTISTRY: "Răng Hàm Mặt",
    DepartmentId.ENT: "Tai Mũi Họng",
}

_DEPARTMENT_PARSE_MAP: dict[str, DepartmentId] = {
    "Cấp cứu": DepartmentId.EMERGENCY,
    "Cap cuu": DepartmentId.EMERGENCY,
    "Tim mạch": DepartmentId.CARDIOLOGY,
    "Tim mach": DepartmentId.CARDIOLOGY,
    "Nội tổng quát": DepartmentId.GENERAL_MEDICINE,
    "Noi tong quat": DepartmentId.GENERAL_MEDICINE,
    "Nhi": DepartmentId.PEDIATRICS,
    "Sản phụ khoa": DepartmentId.OBSTETRICS_GYNECOLOGY,
    "San phu khoa": DepartmentId.OBSTETRICS_GYNECOLOGY,
    "Da liễu": DepartmentId.DERMATOLOGY,
    "Da lieu": DepartmentId.DERMATOLOGY,
    "Răng Hàm Mặt": DepartmentId.DENTISTRY,
    "Rang Ham Mat": DepartmentId.DENTISTRY,
    "Tai Mũi Họng": DepartmentId.ENT,
    "Tai Mui Hong": DepartmentId.ENT,
}


# Dịch từ DepartmentManager.h::departmentName
def department_name(dept_id: DepartmentId) -> str:
    return _DEPARTMENT_NAMES.get(dept_id, "Unknown")


# Dịch từ DepartmentManager.h::parseDepartmentId
def parse_department_id(text: str) -> Optional[DepartmentId]:
    """Ánh xạ chuỗi tên khoa (có dấu hoặc không dấu) sang DepartmentId."""
    begin = 0
    end = len(text)
    while begin < end and _is_space(text[begin]):
        begin += 1
    while end > begin and _is_space(text[end - 1]):
        end -= 1
    return _DEPARTMENT_PARSE_MAP.get(text[begin:end])


# Dịch từ DepartmentManager.h::DepartmentManager::DepartmentStats
@dataclass
class DepartmentStats:
    id: DepartmentId
    name: str
    waiting_count: int
    total_load: int


# Dịch từ DepartmentManager.h::Department
class Department:
    """Thông tin và hàng chờ FIFO của một chuyên khoa.

    Dùng collections.deque[str] thay std::deque và set[str] thay std::unordered_set.
    """

    # Dịch từ DepartmentManager.h::Department::Department
    def __init__(self, dept_id: DepartmentId) -> None:
        if not self._is_valid_id(dept_id):
            raise ValueError("DepartmentId khong hop le")
        self._id = DepartmentId(int(dept_id))
        self._waiting_patients: deque[str] = deque()
        self._assigned_patients: set[str] = set()

    # Dịch từ DepartmentManager.h::Department::isValidId
    @staticmethod
    def _is_valid_id(dept_id: DepartmentId) -> bool:
        if isinstance(dept_id, bool) or not isinstance(dept_id, int):
            return False
        value = int(dept_id)
        return 0 <= value < DEPARTMENT_COUNT

    # Dịch từ DepartmentManager.h::Department::id
    def id(self) -> DepartmentId:
        return self._id

    # Dịch từ DepartmentManager.h::Department::name
    def name(self) -> str:
        return department_name(self._id)

    # Dịch từ DepartmentManager.h::Department::load
    def load(self) -> int:
        return len(self._assigned_patients)

    # Dịch từ DepartmentManager.h::Department::waitingCount
    def waiting_count(self) -> int:
        return len(self._waiting_patients)

    # Dịch từ DepartmentManager.h::Department::hasPatient
    def has_patient(self, patient_id: str) -> bool:
        return patient_id in self._assigned_patients

    # Dịch từ DepartmentManager.h::Department::assign
    def _assign(self, patient_id: str) -> bool:
        if patient_id in self._assigned_patients:
            return False
        self._assigned_patients.add(patient_id)
        self._waiting_patients.append(patient_id)
        return True

    # Dịch từ DepartmentManager.h::Department::removeWaitingPatient
    def _remove_waiting_patient(self, patient_id: str) -> bool:
        try:
            self._waiting_patients.remove(patient_id)
            return True
        except ValueError:
            return False


# Dịch từ DepartmentManager.h::DepartmentManager
class DepartmentManager:
    """Quản lý điều phối và theo dõi tải bệnh nhân trên 8 chuyên khoa.

    Dùng list[Department] thay std::array và dict[str, DepartmentId] thay std::unordered_map.
    """

    # Dịch từ DepartmentManager.h::DepartmentManager::DepartmentManager
    def __init__(self) -> None:
        self._departments: list[Department] = [
            Department(dept_id) for dept_id in ALL_DEPARTMENT_IDS
        ]
        self._patient_department: dict[str, DepartmentId] = {}

    # Dịch từ DepartmentManager.h::DepartmentManager::getDepartment
    def _get_department(self, dept_id: DepartmentId) -> Department:
        if not Department._is_valid_id(dept_id):
            raise ValueError("DepartmentId khong hop le")
        return self._departments[int(dept_id)]

    # Dịch từ DepartmentManager.h::DepartmentManager::transferFromReception
    def transfer_from_reception(
        self, patient_id: str, target_department: DepartmentId
    ) -> bool:
        if not patient_id or not Department._is_valid_id(target_department):
            return False
        if patient_id in self._patient_department:
            return False

        target = DepartmentId(int(target_department))
        self._patient_department[patient_id] = target
        assigned = self._get_department(target)._assign(patient_id)
        if not assigned:
            del self._patient_department[patient_id]
            return False
        return True

    # Dịch từ DepartmentManager.h::DepartmentManager::takeNextForExamination
    def take_next_for_examination(self, dept_id: DepartmentId) -> Optional[str]:
        if not Department._is_valid_id(dept_id):
            return None
        department = self._get_department(dept_id)
        if not department._waiting_patients:
            return None
        return department._waiting_patients.popleft()

    # Dịch từ DepartmentManager.h::DepartmentManager::releasePatient
    def release_patient(self, patient_id: str) -> bool:
        dept_id = self._patient_department.pop(patient_id, None)
        if dept_id is None:
            return False
        department = self._get_department(dept_id)
        department._remove_waiting_patient(patient_id)
        department._assigned_patients.discard(patient_id)
        return True

    # Dịch từ DepartmentManager.h::DepartmentManager::isAssigned
    def is_assigned(self, patient_id: str) -> bool:
        return patient_id in self._patient_department

    # Dịch từ DepartmentManager.h::DepartmentManager::departmentOf
    def department_of(self, patient_id: str) -> Optional[DepartmentId]:
        return self._patient_department.get(patient_id)

    # Dịch từ DepartmentManager.h::DepartmentManager::departmentLoad
    def department_load(self, dept_id: DepartmentId) -> int:
        return self._get_department(dept_id).load()

    # Dịch từ DepartmentManager.h::DepartmentManager::departmentWaitingCount
    def department_waiting_count(self, dept_id: DepartmentId) -> int:
        return self._get_department(dept_id).waiting_count()

    # Dịch từ DepartmentManager.h::DepartmentManager::statistics
    def statistics(self) -> list[DepartmentStats]:
        return [
            DepartmentStats(
                id=dept.id(),
                name=dept.name(),
                waiting_count=dept.waiting_count(),
                total_load=dept.load(),
            )
            for dept in self._departments
        ]

    # Dịch từ DepartmentManager.h::DepartmentManager::totalLoad
    def total_load(self) -> int:
        return len(self._patient_department)


# =====================================================================
# KIEM THU NHANH
# =====================================================================
if __name__ == "__main__":
    # 1. Kiểm thử parse_arrival_time
    assert parse_arrival_time("2026-12-20 08:30:15") == 20261220083015
    assert parse_arrival_time("20/12/2026T08:30:15.123") == 20261220083015
    assert parse_arrival_time("2024-02-29") == 20240229000000
    assert parse_arrival_time("2025-02-29") == -1
    assert parse_arrival_time("2026-13-01") == -1
    assert parse_arrival_time("2026-12-20 25:00") == -1
    assert parse_arrival_time("2026-12-20 08:30:15.") == -1
    assert parse_arrival_time("   ") == -1
    print("[OK] parse_arrival_time")

    # 2. Kiểm thử UndoStack (giới hạn vòng tròn)
    stack = UndoStack(max_size=2)
    stack.push(UndoRecord("BN1", 0, 5, 3))
    stack.push(UndoRecord("BN2", 1, 4, 2))
    stack.push(UndoRecord("BN3", 2, 3, 1))  # đẩy BN1 ra khỏi stack
    assert stack.size() == 2
    assert stack.pop().patient_id == "BN3"
    assert stack.pop().patient_id == "BN2"
    assert stack.pop() is None
    zero_stack = UndoStack(max_size=0)
    zero_stack.push(UndoRecord("BN9", 0, 5, 1))
    assert zero_stack.empty()
    print("[OK] UndoStack")

    # 3. Kiểm thử IndexedQueue (ưu tiên, update_triage, undo, chống hoàn tác nhầm theo seq)
    iq = IndexedQueue(initial_cap=16, undo_limit=10)
    assert iq.push_time_str("BN01", 3, "2026-12-20 08:00:00")
    assert iq.push_time_str("BN02", 2, "2026-12-20 08:05:00")
    assert iq.push_time_str("BN03", 2, "2026-12-20 08:05:00")  # cùng triage + giờ -> seq lớn hơn
    assert not iq.push("BN01", 1, 20261220080000)  # trùng id
    assert not iq.push("BN04", 6, 20261220080000)  # triage ngoài 1..5
    assert iq.top().patient_id == "BN02"
    assert iq.is_valid()

    # Cập nhật BN01 trở nặng lên mức 1 -> lên đầu hàng đợi
    assert iq.update_triage("BN01", 1)
    assert iq.top().patient_id == "BN01"
    assert iq.is_valid()

    # Hoàn tác BN01 -> quay lại mức 3, BN02 lên lại đầu
    undone = iq.undo()
    assert undone is not None and undone.patient_id == "BN01" and undone.old_triage == 3
    assert iq.top().patient_id == "BN02"
    assert iq.get_triage("BN01") == 3

    # Kiểm tra chống hoàn tác nhầm khi bệnh nhân rời hàng đợi rồi quay lại (seq mới)
    assert iq.update_triage("BN03", 1)
    assert iq.remove("BN03")
    assert iq.push_time_str("BN03", 4, "2026-12-20 09:00:00")
    assert iq.undo() is None  # bản ghi undo cũ có seq khác nên bị bỏ qua
    assert iq.get_triage("BN03") == 4

    ordered = [e.patient_id for e in iq.copy_sorted(10)]
    assert ordered == ["BN02", "BN01", "BN03"]
    assert iq.pop().patient_id == "BN02"
    assert iq.is_valid()
    print("[OK] IndexedQueue")

    # 4. Kiểm thử DepartmentManager (8 khoa, FIFO, tải khoa)
    dm = DepartmentManager()
    assert len(dm.statistics()) == DEPARTMENT_COUNT == 8
    assert parse_department_id("  Cấp cứu\t") == DepartmentId.EMERGENCY
    assert parse_department_id("Cap cuu") == DepartmentId.EMERGENCY
    assert parse_department_id("Răng Hàm Mặt") == DepartmentId.DENTISTRY
    assert parse_department_id("Tai Mui Hong") == DepartmentId.ENT
    assert parse_department_id("Khoa khong ton tai") is None

    assert dm.transfer_from_reception("BN001", DepartmentId.CARDIOLOGY)
    assert dm.transfer_from_reception("BN002", DepartmentId.CARDIOLOGY)
    assert dm.transfer_from_reception("BN003", DepartmentId.PEDIATRICS)
    assert not dm.transfer_from_reception("", DepartmentId.CARDIOLOGY)
    assert not dm.transfer_from_reception("BN001", DepartmentId.PEDIATRICS)
    assert dm.department_load(DepartmentId.CARDIOLOGY) == 2
    assert dm.department_waiting_count(DepartmentId.CARDIOLOGY) == 2
    assert dm.total_load() == 3

    # Gọi khám theo FIFO: giảm waiting_count nhưng giữ nguyên load
    assert dm.take_next_for_examination(DepartmentId.CARDIOLOGY) == "BN001"
    assert dm.department_waiting_count(DepartmentId.CARDIOLOGY) == 1
    assert dm.department_load(DepartmentId.CARDIOLOGY) == 2

    # Hoàn tất / trả bệnh nhân: giảm load đúng 1 lần
    assert dm.release_patient("BN001")
    assert not dm.release_patient("BN001")
    assert dm.department_load(DepartmentId.CARDIOLOGY) == 1
    assert dm.total_load() == 2
    print("[OK] DepartmentManager")

    print("Tất cả kiểm thử đã vượt qua!")
