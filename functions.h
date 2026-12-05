// functions.h -- ALL structs, classes and functions locations

#pragma once

#include <algorithm>
#include <cctype>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <random>
#include <sstream>
#include <deque>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <windows.h>
using namespace std;


#undef max
// ============================================================
// 1. CONFIG
// ============================================================
struct Config {
    unsigned long long numCpu = 0;
    string scheduler;
    unsigned long long quantumCycles = 0;
    unsigned long long batchProcessFreq = 0;
    unsigned long long minIns = 0;
    unsigned long long maxIns = 0;
    unsigned long long delayPerExec = 0;
    unsigned long long maxOverallMem = 0;
    unsigned long long memPerFrame = 0;
    unsigned long long minMemPerProc = 0;
    unsigned long long maxMemPerProc = 0;
};

// memory size validation (must be a power of 2 between 64 and 65536)
inline bool isValidMemorySize(unsigned long long size) {
    return size >= 64 && size <= 65536 && (size & (size - 1)) == 0;
}

inline bool loadConfig(const string& path, Config& cfg) {
    ifstream in(path);
    if (!in) {
        cout << "Error: cannot open " << path << ".\n";
        return false;
    }

    const unsigned long long MAX32 = 4294967296ULL; // value for 2^32
    Config c;
    bool hasCpu = false, hasSched = false, hasQuantum = false, hasFreq = false;
    bool hasMin = false, hasMax = false, hasDelay = false;
    bool hasMaxOverallMem = false, hasMemPerFrame = false; // memory-related flags
    bool hasMinMemPerProc = false, hasMaxMemPerProc = false; // memory-per-process flags

    string key, value;
    while (in >> key >> value) {
        if (key == "scheduler") {
            if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
                value = value.substr(1, value.size() - 2);
            c.scheduler = value;
            hasSched = true;
            continue;
        }

        // numeric values must be plain non-negative integers.
        if (value.empty() || value.find_first_not_of("0123456789") != string::npos || value.size() > 12) {
            cout << "Error: invalid value \"" << value << "\" for " << key << ".\n";
            return false;
        }
        unsigned long long n = stoull(value);

        if (key == "num-cpu") { c.numCpu = n; hasCpu = true; }
        else if (key == "quantum-cycles") { c.quantumCycles = n; hasQuantum = true; }
        else if (key == "batch-process-freq") { c.batchProcessFreq = n; hasFreq = true; }
        else if (key == "min-ins") { c.minIns = n; hasMin = true; }
        else if (key == "max-ins") { c.maxIns = n; hasMax = true; }
        else if (key == "delays-per-exec") { c.delayPerExec = n; hasDelay = true; }
        else if (key == "max-overall-mem") { c.maxOverallMem = n; hasMaxOverallMem = true; }
        else if (key == "mem-per-frame") { c.memPerFrame = n; hasMemPerFrame = true; }
        else if (key == "min-mem-per-proc") { c.minMemPerProc = n; hasMinMemPerProc = true; }
        else if (key == "max-mem-per-proc") { c.maxMemPerProc = n; hasMaxMemPerProc = true; }
        else {
            cout << "Error: unknown config key \"" << key << "\".\n";
            return false;
        }
    }

    if (!(hasCpu && hasSched && hasQuantum && hasFreq && hasMin && hasMax && hasDelay &&
        hasMaxOverallMem && hasMemPerFrame && hasMinMemPerProc && hasMaxMemPerProc)) {
        cout << "Error: config file is missing one or more parameters.\n";
        return false;
    }
    if (c.numCpu < 1 || c.numCpu > 128) {
        cout << "Error: num-cpu must be in [1, 128].\n";
        return false;
    }
    if (c.scheduler != "fcfs" && c.scheduler != "rr") {
        cout << "Error: scheduler must be \"fcfs\" or \"rr\".\n";
        return false;
    }
    if (c.quantumCycles < 1 || c.quantumCycles > MAX32 ||
        c.batchProcessFreq < 1 || c.batchProcessFreq > MAX32 ||
        c.minIns < 1 || c.minIns > MAX32 ||
        c.maxIns < 1 || c.maxIns > MAX32 ||
        c.delayPerExec > MAX32) {
        cout << "Error: a config value is out of range.\n";
        return false;
    }
    if (c.minIns > c.maxIns) {
        cout << "Error: min-ins must not exceed max-ins.\n";
        return false;
    }
    if (!isValidMemorySize(c.maxOverallMem) || // check if max overall memory is valid
        !isValidMemorySize(c.memPerFrame) || // check if memory per frame is valid
        !isValidMemorySize(c.minMemPerProc) || // check if min memory per process is valid
        !isValidMemorySize(c.maxMemPerProc)) { // check if max memory per process is valid
        cout << "Error: memory parameters must be powers of two in [64, 65536].\n";
        return false;
    }
    if (c.memPerFrame > c.maxOverallMem) { // check if memory per frame exceeds max overall memory
        cout << "Error: mem-per-frame must not exceed max-overall-mem.\n";
        return false;
    }
    if (c.minMemPerProc > c.maxMemPerProc) { // check if min memory per process exceeds max memory per process
        cout << "Error: min-mem-per-proc must not exceed max-mem-per-proc.\n";
        return false;
    }

    cfg = c;
    return true;
}

// ============================================================
// 2. INSTRUCTIONS
// ============================================================
enum class Op { PRINT, DECLARE, ADD, SUBTRACT, SLEEP, FOR, READ, WRITE };

struct Instruction {
    Op type;

    //Fields that are needed for each of the operation type
    string message; // used to store the message for PRINT operation
    string printVariable; // optional variable appended to a PRINT message
    string op1; // First operand for ADD or SUBTRACT
    string op2; // Second operand for ADD or SUBTRACT
    uint64_t memoryAddress = 0; // Parsed process-relative byte address used by READ and WRITE
    string valueOperand; // Value or variable used by WRITE
    string result_var; //variable used to store the result for DECLARE, SUBTRACT, and ADD
    uint16_t var = 0; //used for DECLARE operation with default value of 0
    uint8_t sleepTicks = 0; // used for SLEEP operation with default value of 0


    //Needed variables for the FOR operations
    unsigned long long repeats = 0; // value that decides how may repetitions will be done
    vector<Instruction> body; // The instruction that will be repeated
};

inline void flattenInstruction(const Instruction& ins, vector<Instruction>& out) {

    // if the operation/instruction does not need repetion push it to out and return
    if(ins.type != Op::FOR){
        out.push_back(ins);
        return;
    }

    // This is specifically used for the FOR operation
    for(unsigned long long i = 0; i < ins.repeats; i++){
        // for loop used to get the body of the FOR operation command
        for(const auto& child : ins.body) {
            flattenInstruction(child, out);
        }
    }
}

// ============================================================
// 3. PROCESS
// ============================================================
enum class State { READY, RUNNING, SLEEPING, FINISHED };

struct PageTableEntry {
    optional<size_t> residentFrame;
};

struct Process {

    int id;  // Process ID
    int assignedCore = -1;  // Core assigned to the process
    State state;  // Current state of the process
    string name;  // Name of the process
    string creationTimestamp;  // Timestamp when the process was created
    unsigned long long pc = 0;  // Program counter
    unsigned long long sleepUntil = 0;  // Cycle until which the process sleeps
    unsigned long long quantumUsed = 0;  // Quantum used by the process
    unsigned long long delayLeft = 0;  // Remaining delay for the process
    map<string, size_t> symbolSlots;  // Slot (0-31) of each variable in the symbol table
    unsigned long long plannedMemoryBytes = 0;  // Memory size requested for the process
    vector<string> logs;  // Logs generated by the process
    vector<Instruction> code;  // Instructions/code of the process

    unsigned long long memorySizeBytes = 0; // Memory size allocated to the process in bytes
    vector<PageTableEntry> pageTable; // Virtual pages and their optional resident frames
    bool memoryAccessViolation = false; // Flag indicating if a memory access violation occurred
    string memoryViolationTime; // Timestamp of the memory access violation
    string memoryViolationAddress; // Address that caused the memory access violation
};

struct MemoryFrame { // Represents a single memory frame in the system
    bool occupied = false; // Indicates if the frame is occupied
    unsigned long long processId = 0; // ID of the process occupying the frame
    size_t pageNumber = 0; // Page number mapped to this frame
    uint64_t lastAccessSequence = 0;
};

enum class MemoryAccessStatus {
    Success,
    PageFault,
    InvalidAddress,
    BackingStoreError
};

struct MemoryAccessResult {
    MemoryAccessStatus status = MemoryAccessStatus::BackingStoreError;
    size_t virtualPage = 0;
};

enum class PageFaultStatus {
    Resolved,
    InvalidPage,
    BackingStoreError
};

struct MemoryStats {
    unsigned long long totalMemoryBytes = 0; // Total memory in the system
    unsigned long long usedMemoryBytes = 0; // Memory currently in use
    unsigned long long freeMemoryBytes = 0; // Free memory available
    unsigned long long activeProcesses = 0; // Number of active processes
    unsigned long long inactiveProcesses = 0; // Number of inactive processes
    unsigned long long idleCpuTicks = 0; // CPU ticks spent idle
    unsigned long long activeCpuTicks = 0; // CPU ticks spent active
    unsigned long long totalCpuTicks = 0; // Total CPU ticks
    unsigned long long pagesPagedIn = 0; // Successfully resolved demand page faults
    unsigned long long pagesPagedOut = 0; // Number of pages paged out to backing store
};

class MemoryManager {
public:
    static constexpr size_t SYMBOL_TABLE_SIZE_BYTES = 64;
    static constexpr const char* BACKING_STORE_PATH = "csopesy-backing-store.txt";
    static constexpr const char* BACKING_STORE_TEMP_PATH =
        "csopesy-backing-store.txt.tmp";

    MemoryStats stats;

    bool initialize(const Config& config, string& error) {
        error.clear();
        if (!isValidMemorySize(config.maxOverallMem) ||
            !isValidMemorySize(config.memPerFrame) ||
            config.memPerFrame > config.maxOverallMem) {
            error = "invalid physical memory or frame size";
            return false;
        }

        vector<uint8_t> newPhysicalMemory(
            static_cast<size_t>(config.maxOverallMem), 0);
        vector<MemoryFrame> newFrames(
            static_cast<size_t>(config.maxOverallMem / config.memPerFrame));

        physicalMemory.swap(newPhysicalMemory);
        frames.swap(newFrames);
        pageSizeBytes = config.memPerFrame;
        nextAccessSequence = 0;
        processRegistry.clear();
        stats = MemoryStats{};
        stats.totalMemoryBytes = config.maxOverallMem;
        stats.freeMemoryBytes = config.maxOverallMem;

        if (!writeBackingStoreRecords({})) {
            error = "cannot initialize " + string(BACKING_STORE_PATH);
            return false;
        }
        return true;
    }

    bool allocateProcessMemory(
        Process& process, uint64_t memorySizeBytes, string& error) {
        error.clear();
        if (pageSizeBytes == 0 || !isValidMemorySize(memorySizeBytes) ||
            process.id <= 0 || !process.pageTable.empty() ||
            processRegistry.find(static_cast<uint64_t>(process.id)) !=
                processRegistry.end()) {
            error = "invalid process memory reservation";
            return false;
        }

        const uint64_t pageCount =
            memorySizeBytes / pageSizeBytes +
            (memorySizeBytes % pageSizeBytes == 0 ? 0 : 1);
        if (pageCount >
            static_cast<uint64_t>(numeric_limits<size_t>::max())) {
            error = "process page table is too large";
            return false;
        }

        process.pageTable.assign(static_cast<size_t>(pageCount), PageTableEntry{});
        process.memorySizeBytes = memorySizeBytes;
        processRegistry.emplace(static_cast<uint64_t>(process.id), &process);
        return true;
    }

    bool releaseProcessMemory(Process& process, string& error) {
        error.clear();
        const uint64_t processId = process.id > 0
            ? static_cast<uint64_t>(process.id)
            : 0;
        const auto registered = processRegistry.find(processId);
        if (registered != processRegistry.end() &&
            registered->second != &process) {
            error = "process ID is registered to another process";
            return false;
        }
        if (registered == processRegistry.end() &&
            (!process.pageTable.empty() || process.memorySizeBytes != 0)) {
            error = "process memory is not registered";
            return false;
        }
        if (registered == processRegistry.end()) return true;
        if (processId != 0 && !eraseBackingStorePages(processId)) {
            error = "cannot remove process pages from " +
                string(BACKING_STORE_PATH);
            return false;
        }

        for (size_t frameIndex = 0; frameIndex < frames.size(); ++frameIndex) {
            MemoryFrame& frame = frames[frameIndex];
            if (!frame.occupied || frame.processId != processId) continue;

            const size_t physicalOffset = frameIndex *
                static_cast<size_t>(pageSizeBytes);
            fill(physicalMemory.begin() + physicalOffset,
                physicalMemory.begin() + physicalOffset +
                    static_cast<size_t>(pageSizeBytes),
                0);
            frame = MemoryFrame{};
        }

        processRegistry.erase(processId);
        process.pageTable.clear();
        process.memorySizeBytes = 0;
        updateMemoryUsage();
        return true;
    }

    PageFaultStatus handlePageFault(Process& process, size_t virtualPage) {
        if (!isRegisteredProcess(process) ||
            virtualPage >= process.pageTable.size()) {
            return PageFaultStatus::InvalidPage;
        }
        if (process.pageTable[virtualPage].residentFrame.has_value()) {
            return PageFaultStatus::Resolved;
        }

        vector<uint8_t> requestedPage(
            static_cast<size_t>(pageSizeBytes), 0);
        bool pageWasBacked = false;
        if (!readBackingStore(
                process, virtualPage, requestedPage, pageWasBacked)) {
            return PageFaultStatus::BackingStoreError;
        }

        size_t frameIndex = frames.size();
        for (size_t i = 0; i < frames.size(); ++i) {
            if (!frames[i].occupied) {
                frameIndex = i;
                break;
            }
        }

        MemoryFrame* victim = nullptr;
        if (frameIndex == frames.size()) {
            for (size_t i = 0; i < frames.size(); ++i) {
                if (victim == nullptr ||
                    frames[i].lastAccessSequence <
                        victim->lastAccessSequence) {
                    victim = &frames[i];
                    frameIndex = i;
                }
            }
            if (victim == nullptr) return PageFaultStatus::InvalidPage;

            const auto owner = processRegistry.find(victim->processId);
            if (owner == processRegistry.end() || owner->second == nullptr ||
                victim->pageNumber >= owner->second->pageTable.size() ||
                !owner->second->pageTable[victim->pageNumber]
                    .residentFrame.has_value() ||
                *owner->second->pageTable[victim->pageNumber].residentFrame !=
                    frameIndex) {
                return PageFaultStatus::InvalidPage;
            }

            const size_t physicalOffset = frameIndex *
                static_cast<size_t>(pageSizeBytes);
            vector<uint8_t> evictedPage(
                physicalMemory.begin() + physicalOffset,
                physicalMemory.begin() + physicalOffset +
                    static_cast<size_t>(pageSizeBytes));
            if (!writeBackingStore(
                    *owner->second, victim->pageNumber, evictedPage)) {
                return PageFaultStatus::BackingStoreError;
            }
        }

        if (pageWasBacked &&
            !eraseBackingStorePage(
                static_cast<uint64_t>(process.id), virtualPage)) {
            return PageFaultStatus::BackingStoreError;
        }

        if (victim != nullptr) {
            const auto owner = processRegistry.find(victim->processId);
            owner->second->pageTable[victim->pageNumber].residentFrame.reset();
            ++stats.pagesPagedOut;
        }

        const size_t physicalOffset = frameIndex *
            static_cast<size_t>(pageSizeBytes);
        copy(requestedPage.begin(), requestedPage.end(),
            physicalMemory.begin() + physicalOffset);
        frames[frameIndex].occupied = true;
        frames[frameIndex].processId = static_cast<uint64_t>(process.id);
        frames[frameIndex].pageNumber = virtualPage;
        frames[frameIndex].lastAccessSequence = nextAccessStamp();
        process.pageTable[virtualPage].residentFrame = frameIndex;
        ++stats.pagesPagedIn;
        updateMemoryUsage();
        return PageFaultStatus::Resolved;
    }

    MemoryAccessResult readWord(
        Process& process, uint64_t address, uint16_t& value) {
        size_t firstFrame = 0;
        size_t secondFrame = 0;
        size_t firstOffset = 0;
        size_t secondOffset = 0;
        const MemoryAccessResult resolved = resolveWord(
            process, address, firstFrame, firstOffset, secondFrame,
            secondOffset);
        if (resolved.status != MemoryAccessStatus::Success) return resolved;

        value = static_cast<uint16_t>(
            physicalMemory[firstFrame * static_cast<size_t>(pageSizeBytes) +
                firstOffset] |
            (static_cast<uint16_t>(
                physicalMemory[secondFrame *
                    static_cast<size_t>(pageSizeBytes) + secondOffset]) << 8));
        touchFrame(firstFrame);
        if (secondFrame != firstFrame) touchFrame(secondFrame);
        return {MemoryAccessStatus::Success, 0};
    }

    MemoryAccessResult writeWord(
        Process& process, uint64_t address, uint16_t value) {
        size_t firstFrame = 0;
        size_t secondFrame = 0;
        size_t firstOffset = 0;
        size_t secondOffset = 0;
        const MemoryAccessResult resolved = resolveWord(
            process, address, firstFrame, firstOffset, secondFrame,
            secondOffset);
        if (resolved.status != MemoryAccessStatus::Success) return resolved;

        physicalMemory[firstFrame * static_cast<size_t>(pageSizeBytes) +
            firstOffset] = static_cast<uint8_t>(value & 0xFF);
        physicalMemory[secondFrame * static_cast<size_t>(pageSizeBytes) +
            secondOffset] = static_cast<uint8_t>((value >> 8) & 0xFF);
        touchFrame(firstFrame);
        if (secondFrame != firstFrame) touchFrame(secondFrame);
        return {MemoryAccessStatus::Success, 0};
    }

    unsigned long long getProcessResidentMemoryBytes(uint64_t processId) const {
        unsigned long long residentFrames = 0;
        for (const MemoryFrame& frame : frames) {
            if (frame.occupied && frame.processId == processId) {
                ++residentFrames;
                }
        }
        return residentFrames * pageSizeBytes;
    }

private:
    using BackingStoreKey = pair<uint64_t, size_t>;
    using BackingStoreRecords = map<BackingStoreKey, vector<uint8_t>>;

    vector<uint8_t> physicalMemory;
    vector<MemoryFrame> frames;
    uint64_t pageSizeBytes = 0;
    uint64_t nextAccessSequence = 0;
    unordered_map<uint64_t, Process*> processRegistry;

    bool isRegisteredProcess(const Process& process) const {
        if (process.id <= 0) return false;
        const auto registered =
            processRegistry.find(static_cast<uint64_t>(process.id));
        return registered != processRegistry.end() &&
            registered->second == &process;
    }

    void updateMemoryUsage() {
        const uint64_t usedFrames = static_cast<uint64_t>(count_if(
            frames.begin(), frames.end(),
            [](const MemoryFrame& frame) { return frame.occupied; }));
        stats.usedMemoryBytes = usedFrames * pageSizeBytes;
        stats.freeMemoryBytes =
            stats.totalMemoryBytes - stats.usedMemoryBytes;
    }

    uint64_t nextAccessStamp() {
        if (nextAccessSequence == numeric_limits<uint64_t>::max()) {
            vector<size_t> residentFrames;
            for (size_t i = 0; i < frames.size(); ++i) {
                if (frames[i].occupied) residentFrames.push_back(i);
            }
            sort(residentFrames.begin(), residentFrames.end(),
                [this](size_t left, size_t right) {
                    if (frames[left].lastAccessSequence !=
                        frames[right].lastAccessSequence) {
                        return frames[left].lastAccessSequence <
                            frames[right].lastAccessSequence;
                    }
                    return left < right;
                });
            nextAccessSequence = 1;
            for (size_t index : residentFrames) {
                frames[index].lastAccessSequence = nextAccessSequence++;
            }
        }
        return nextAccessSequence++;
    }

    MemoryAccessResult resolveWord(
        Process& process, uint64_t address, size_t& firstFrame,
        size_t& firstOffset, size_t& secondFrame, size_t& secondOffset) {
        if (!isRegisteredProcess(process) || pageSizeBytes == 0 ||
            address >= process.memorySizeBytes ||
            process.memorySizeBytes - address < sizeof(uint16_t)) {
            return {MemoryAccessStatus::InvalidAddress, 0};
        }

        const size_t firstPage =
            static_cast<size_t>(address / pageSizeBytes);
        const uint64_t lastAddress = address + sizeof(uint16_t) - 1;
        const size_t secondPage =
            static_cast<size_t>(lastAddress / pageSizeBytes);
        if (firstPage >= process.pageTable.size() ||
            secondPage >= process.pageTable.size()) {
            return {MemoryAccessStatus::InvalidAddress, 0};
        }
        if (!process.pageTable[firstPage].residentFrame.has_value()) {
            return {MemoryAccessStatus::PageFault, firstPage};
        }
        if (!process.pageTable[secondPage].residentFrame.has_value()) {
            return {MemoryAccessStatus::PageFault, secondPage};
        }

        firstFrame = *process.pageTable[firstPage].residentFrame;
        secondFrame = *process.pageTable[secondPage].residentFrame;
        if (firstFrame >= frames.size() || secondFrame >= frames.size() ||
            !frameMatches(firstFrame, process, firstPage) ||
            !frameMatches(secondFrame, process, secondPage)) {
            return {MemoryAccessStatus::BackingStoreError, 0};
        }
        firstOffset = static_cast<size_t>(address % pageSizeBytes);
        secondOffset = static_cast<size_t>(lastAddress % pageSizeBytes);
        return {MemoryAccessStatus::Success, 0};
    }

    bool frameMatches(
        size_t frameIndex, const Process& process, size_t pageNumber) const {
        const MemoryFrame& frame = frames[frameIndex];
        return frame.occupied &&
            frame.processId == static_cast<uint64_t>(process.id) &&
            frame.pageNumber == pageNumber;
    }

    void touchFrame(size_t frameIndex) {
        frames[frameIndex].lastAccessSequence = nextAccessStamp();
    }

    bool readBackingStore(
        const Process& process, size_t pageNumber, vector<uint8_t>& page,
        bool& found) const {
        BackingStoreRecords records;
        if (!loadBackingStoreRecords(records)) return false;

        const auto record = records.find({
            static_cast<uint64_t>(process.id), pageNumber});
        found = record != records.end();
        if (found) page = record->second;
        return true;
    }

    bool writeBackingStore(
        const Process& process, size_t pageNumber,
        const vector<uint8_t>& page) const {
        if (page.size() != pageSizeBytes) return false;
        BackingStoreRecords records;
        if (!loadBackingStoreRecords(records)) return false;
        records[{static_cast<uint64_t>(process.id), pageNumber}] = page;
        return writeBackingStoreRecords(records);
    }

    bool eraseBackingStorePages(uint64_t processId) const {
        BackingStoreRecords records;
        if (!loadBackingStoreRecords(records)) return false;
        const size_t originalSize = records.size();
        for (auto page = records.begin(); page != records.end();) {
            if (page->first.first == processId) {
                page = records.erase(page);
            } else {
                ++page;
            }
        }
        if (records.size() == originalSize) return true;
        return writeBackingStoreRecords(records);
    }

    bool eraseBackingStorePage(uint64_t processId, size_t pageNumber) const {
        BackingStoreRecords records;
        if (!loadBackingStoreRecords(records)) return false;
        if (records.erase({processId, pageNumber}) == 0) return true;
        return writeBackingStoreRecords(records);
    }

    bool loadBackingStoreRecords(BackingStoreRecords& records) const {
        ifstream input(BACKING_STORE_PATH);
        if (!input) return false;

        string line;
        if (!getline(input, line) || line != "# CSOPESY backing store v1") {
            return false;
        }
        while (getline(input, line)) {
            if (line.empty()) continue;
            istringstream record(line);
            uint64_t processId = 0;
            size_t pageNumber = 0;
            string hexBytes;
            string extra;
            if (!(record >> processId >> pageNumber >> hexBytes) ||
                (record >> extra) || processId == 0 ||
                hexBytes.size() != pageSizeBytes * 2) {
                return false;
            }

            vector<uint8_t> page(static_cast<size_t>(pageSizeBytes));
            for (size_t i = 0; i < page.size(); ++i) {
                const int high = hexValue(hexBytes[i * 2]);
                const int low = hexValue(hexBytes[i * 2 + 1]);
                if (high < 0 || low < 0) return false;
                page[i] = static_cast<uint8_t>((high << 4) | low);
            }
            records[{processId, pageNumber}] = move(page);
        }
        return input.eof();
    }

    bool writeBackingStoreRecords(
        const BackingStoreRecords& records) const {
        ofstream output(BACKING_STORE_TEMP_PATH, ios::out | ios::trunc);
        if (!output) return false;

        output << "# CSOPESY backing store v1\n";
        static const char hexDigits[] = "0123456789ABCDEF";
        for (const auto& record : records) {
            output << record.first.first << ' ' << record.first.second << ' ';
            for (uint8_t byte : record.second) {
                output << hexDigits[byte >> 4] << hexDigits[byte & 0x0F];
            }
            output << '\n';
        }
        output.flush();
        if (!output) {
            output.close();
            remove(BACKING_STORE_TEMP_PATH);
            return false;
        }
        output.close();
        if (!output) {
            remove(BACKING_STORE_TEMP_PATH);
            return false;
        }
        if (!MoveFileExA(
                BACKING_STORE_TEMP_PATH, BACKING_STORE_PATH,
                MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            remove(BACKING_STORE_TEMP_PATH);
            return false;
        }
        return true;
    }

    static int hexValue(char digit) {
        if (digit >= '0' && digit <= '9') return digit - '0';
        if (digit >= 'A' && digit <= 'F') return digit - 'A' + 10;
        if (digit >= 'a' && digit <= 'f') return digit - 'a' + 10;
        return -1;
    }
};

inline string getTimestamp() {
    // Returns the current time formatted like "08/06/2024 09:15:22AM".
    SYSTEMTIME st;
    GetLocalTime(&st);
    const unsigned short hour = st.wHour % 12 == 0 ? 12 : st.wHour % 12;
    const char* meridiem = st.wHour < 12 ? "AM" : "PM";
    char buffer[32];
    sprintf(buffer, "%02d/%02d/%04d %02d:%02d:%02d%s", st.wMonth, st.wDay,
        st.wYear, hour, st.wMinute, st.wSecond, meridiem);
    return string(buffer);
}

inline uint16_t clampUint16(long long value) {
    // Returns value limited to the range [0, 65535].
    if (value < 0) return 0;
    if (value > 65535) return 65535;
    return static_cast<uint16_t>(value);
}


inline string getClockTime() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    char buffer[16];
    sprintf(buffer, "%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);
    return string(buffer);
}

// used to return the hex address
inline string toHexAddress(uint64_t address) {
    ostringstream out;
    out << "0x" << uppercase << hex << address;
    return out.str();
}

// text helpers used by the executor and the parser
inline string trimCopy(const string& s) {
    const size_t b = s.find_first_not_of(" \t\r\n");
    if (b == string::npos) return "";
    const size_t e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

inline bool isIdentifier(const string& s) { // [UPDATE C1] valid variable name
    if (s.empty() || s.size() > 32) return false;
    if (!(isalpha(static_cast<unsigned char>(s[0])) || s[0] == '_')) return false;
    for (char c : s) {
        if (!(isalnum(static_cast<unsigned char>(c)) || c == '_')) return false;
    }
    return true;
}


inline bool parseHexValue(const string& text, uint64_t& out) {
    string digits = text;
    if (digits.size() >= 2 && digits[0] == '0' && (digits[1] == 'x' || digits[1] == 'X'))
        digits = digits.substr(2);
    if (digits.empty()) return false;
    uint64_t value = 0;
    bool overflow = false;
    for (char c : digits) {
        int d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else return false;
        if (value > (numeric_limits<uint64_t>::max() >> 4)) overflow = true;
        else value = (value << 4) | static_cast<uint64_t>(d);
    }
    out = overflow ? numeric_limits<uint64_t>::max() : value;
    return true;
}

// Parses decimal or hex values and make sure it is limited range from 0 to 65,535
inline bool parseUint16Literal(const string& text, uint16_t& out) {
    if (text.empty()) return false;
    if (text.find_first_not_of("0123456789") == string::npos) {
        unsigned long long v = 0;
        for (char d : text) {
            v = v * 10 + static_cast<unsigned long long>(d - '0');
            if (v > 65535) { v = 65535; break; }
        }
        out = static_cast<uint16_t>(v);
        return true;
    }
    uint64_t hv = 0;
    if (text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X') &&
        parseHexValue(text, hv)) {
        out = static_cast<uint16_t>(hv > 65535 ? 65535 : hv);
        return true;
    }
    return false;
}



constexpr size_t MAX_SYMBOL_TABLE_VARIABLES =
    MemoryManager::SYMBOL_TABLE_SIZE_BYTES / sizeof(uint16_t);


constexpr bool SYMBOL_TABLE_IS_PROTECTED = true;

enum class AccessOutcome { Ok, Violation, Fatal };

// Retries are limited to 8 so it can not loop forever.
inline AccessOutcome accessWord(
    Process& p, MemoryManager& mm, uint64_t address, bool isWrite, uint16_t& value) {
    const int MAX_ATTEMPTS = 8;
    for (int attempt = 0; attempt < MAX_ATTEMPTS; ++attempt) {
        const MemoryAccessResult result = isWrite
            ? mm.writeWord(p, address, value)
            : mm.readWord(p, address, value);
        switch (result.status) {
        case MemoryAccessStatus::Success:
            return AccessOutcome::Ok;
        case MemoryAccessStatus::InvalidAddress:
            return AccessOutcome::Violation;
        case MemoryAccessStatus::PageFault:
            if (mm.handlePageFault(p, result.virtualPage) != PageFaultStatus::Resolved)
                return AccessOutcome::Fatal;
            break; // page is loaded now, retry the access
        case MemoryAccessStatus::BackingStoreError:
            return AccessOutcome::Fatal;
        }
    }
    return AccessOutcome::Fatal;
}

// Reads a variable from the symbol table
// An undeclared variable reads as 0
inline AccessOutcome loadVariable(
    Process& p, MemoryManager& mm, const string& name, uint16_t& value) {
    const auto slot = p.symbolSlots.find(name);
    if (slot == p.symbolSlots.end()) {
        value = 0;
        return AccessOutcome::Ok;
    }
    return accessWord(p, mm, slot->second * sizeof(uint16_t), false, value);
}


inline AccessOutcome storeVariable(
    Process& p, MemoryManager& mm, const string& name, uint16_t value) {
    size_t slot = 0;
    const auto found = p.symbolSlots.find(name);
    if (found == p.symbolSlots.end()) {
        if (p.symbolSlots.size() >= MAX_SYMBOL_TABLE_VARIABLES) return AccessOutcome::Ok; // already 32 variables, ignore the declaration
        slot = p.symbolSlots.size();
        p.symbolSlots[name] = slot;
    } else {
        slot = found->second;
    }
    return accessWord(p, mm, slot * sizeof(uint16_t), true, value);
}

// Takes the MemoryManager so variables and READ/WRITE use the simulated memory.
inline void executeInstruction(
    Process& p, unsigned long long currentCycle, MemoryManager& memory) {

    // Check if program counter has exceeded code size, indicating process has finished.
    if (p.pc >= p.code.size()) {
        p.state = State::FINISHED;
        p.symbolSlots.clear();
        return;
    }

    // Fetches the current instruction to execute.
    const Instruction& instruction = p.code[static_cast<size_t>(p.pc)];

    // Stops the process 
    // For a violation, saves the time and address used by "screen -r".
    auto abortProcess = [&p](AccessOutcome outcome, uint64_t address) {
        if (outcome == AccessOutcome::Violation) {
            p.memoryAccessViolation = true;
            p.memoryViolationTime = getClockTime();
            p.memoryViolationAddress = toHexAddress(address);
        } else {
            p.logs.push_back("(" + getTimestamp() + ") Memory subsystem error; process stopped.");
        }
        p.state = State::FINISHED;
        p.symbolSlots.clear();
    };

    // operand is a number or a variable name
    auto readOperand = [&](const string& operand, uint16_t& value) -> AccessOutcome {
        if (parseUint16Literal(operand, value)) return AccessOutcome::Ok;
        return loadVariable(p, memory, operand, value);
    };

    // Executes the instruction based on its type.
    switch (instruction.type) {
    case Op::PRINT: { // Handles PRINT operation
        string message = instruction.message;
        const string& variableName = instruction.printVariable.empty()
            ? instruction.op1
            : instruction.printVariable;
        if (!variableName.empty()) {
            uint16_t value = 0;
            const AccessOutcome outcome = loadVariable(p, memory, variableName, value);
            if (outcome != AccessOutcome::Ok) { abortProcess(outcome, 0); return; }
            message += to_string(value);
        }
        p.logs.push_back("(" + getTimestamp() + ") Core:" +
            to_string(p.assignedCore + 1) + " \"" + message + "\"");
        break;
    }
    case Op::DECLARE: { // Handles DECLARE operation
        const AccessOutcome outcome =
            storeVariable(p, memory, instruction.result_var, instruction.var);
        if (outcome != AccessOutcome::Ok) { abortProcess(outcome, 0); return; }
        break;
    }
    case Op::ADD: { // Handles ADD operation
        uint16_t a = 0, b = 0;
        AccessOutcome outcome = readOperand(instruction.op1, a);
        if (outcome == AccessOutcome::Ok) outcome = readOperand(instruction.op2, b);
        if (outcome == AccessOutcome::Ok)
            outcome = storeVariable(p, memory, instruction.result_var,
                clampUint16(static_cast<long long>(a) + b));
        if (outcome != AccessOutcome::Ok) { abortProcess(outcome, 0); return; }
        break;
    }
    case Op::SUBTRACT: { // Handles SUBTRACT operation
        uint16_t a = 0, b = 0;
        AccessOutcome outcome = readOperand(instruction.op1, a);
        if (outcome == AccessOutcome::Ok) outcome = readOperand(instruction.op2, b);
        if (outcome == AccessOutcome::Ok)
            outcome = storeVariable(p, memory, instruction.result_var,
                clampUint16(static_cast<long long>(a) - b));
        if (outcome != AccessOutcome::Ok) { abortProcess(outcome, 0); return; }
        break;
    }
    case Op::SLEEP: // Handles SLEEP operation
        p.sleepUntil = currentCycle >
            numeric_limits<unsigned long long>::max() - instruction.sleepTicks
            ? numeric_limits<unsigned long long>::max()
            : currentCycle + instruction.sleepTicks;
        p.state = State::SLEEPING;
        break;
    case Op::FOR: // Handles FOR operation - this is already handled during instruction generation
        break; // No action needed for FOR during execution (supposedly)
    case Op::READ: { // Handles READ operation (READ <variable> <hex-address>)
        const uint64_t address = instruction.memoryAddress;
        // [UPDATE C6] address inside the symbol table is a memory access violation
        if (SYMBOL_TABLE_IS_PROTECTED && address < MemoryManager::SYMBOL_TABLE_SIZE_BYTES) {
            abortProcess(AccessOutcome::Violation, address);
            return;
        }
        uint16_t value = 0; // memory that was never written is 0
        AccessOutcome outcome = accessWord(p, memory, address, false, value);
        if (outcome == AccessOutcome::Ok)
            outcome = storeVariable(p, memory, instruction.result_var, value);
        if (outcome != AccessOutcome::Ok) { abortProcess(outcome, address); return; }
        break;
    }
    case Op::WRITE: { // Handles WRITE operation (WRITE <hex-address> <value or variable>)
        const uint64_t address = instruction.memoryAddress;
        if (SYMBOL_TABLE_IS_PROTECTED && address < MemoryManager::SYMBOL_TABLE_SIZE_BYTES) {
            abortProcess(AccessOutcome::Violation, address); // [UPDATE C6]
            return;
        }
        uint16_t value = 0;
        AccessOutcome outcome = readOperand(instruction.valueOperand, value);
        if (outcome == AccessOutcome::Ok)
            outcome = accessWord(p, memory, address, true, value);
        if (outcome != AccessOutcome::Ok) { abortProcess(outcome, address); return; }
        break;
    }
    }

    ++p.pc;
    if (p.pc >= p.code.size()) {
        p.state = State::FINISHED;
        p.symbolSlots.clear();
    }
}

// If memorySizeBytes is 0, a random power of 2 between min-mem-per-proc and max-mem-per-proc is used
// Otherwise the given size is used (screen -s <name> <size>)
inline Process* generateProcess(
    int id, const string& name, const Config& cfg, uint64_t memorySizeBytes = 0) {
    static thread_local mt19937_64 randomEngine(random_device{}());
    uniform_int_distribution<unsigned long long> lengthDistribution(
        cfg.minIns, cfg.maxIns);
    uniform_int_distribution<unsigned int> addValueDistribution(1, 10);
    const unsigned long long targetLength = lengthDistribution(randomEngine);

    if (memorySizeBytes == 0) { 
        unsigned int minExp = 0, maxExp = 0;
        while ((1ULL << minExp) < cfg.minMemPerProc) ++minExp;
        while ((1ULL << maxExp) < cfg.maxMemPerProc) ++maxExp;
        uniform_int_distribution<unsigned int> exponentDistribution(minExp, maxExp);
        memorySizeBytes = 1ULL << exponentDistribution(randomEngine);
    }
    // READ/WRITE only use the memory after the 64-byte symbol table, a 64-byte process has none
    const bool hasDataArea = memorySizeBytes > MemoryManager::SYMBOL_TABLE_SIZE_BYTES;
    uniform_int_distribution<uint64_t> wordDistribution(
        MemoryManager::SYMBOL_TABLE_SIZE_BYTES / sizeof(uint16_t),
        hasDataArea ? memorySizeBytes / sizeof(uint16_t) - 1
                    : MemoryManager::SYMBOL_TABLE_SIZE_BYTES / sizeof(uint16_t));

    auto process = new Process{};
    process->id = id;
    process->name = name;
    process->state = State::READY;
    process->creationTimestamp = getTimestamp();
    process->plannedMemoryBytes = memorySizeBytes; // memory is reserved later in admitProcess()
    // x is not set here anymore, an undeclared x reads as 0 and ADD declares it

    // Every 6 instructions: PRINT, ADD, PRINT, ADD, WRITE, READ (WRITE/READ only if there is memory to use).
    // Otherwise alternate PRINT("Value from: " + x) and ADD(x, x, 1-10).
    process->code.reserve(static_cast<size_t>(targetLength));
    for (unsigned long long i = 0; i < targetLength; ++i) {
        Instruction instruction{};
        if (hasDataArea && i % 6 == 4) { // [UPDATE B3/C4]
            instruction.type = Op::WRITE;
            instruction.memoryAddress = wordDistribution(randomEngine) * sizeof(uint16_t);
            instruction.valueOperand = "x";
        } else if (hasDataArea && i % 6 == 5) { // [UPDATE B3/C3]
            instruction.type = Op::READ;
            instruction.result_var = "m";
            instruction.memoryAddress = wordDistribution(randomEngine) * sizeof(uint16_t);
        } else if (i % 2 == 0) {
            instruction.type = Op::PRINT;
            instruction.message = "Value from: ";
            instruction.printVariable = "x";
        } else {
            instruction.type = Op::ADD;
            instruction.result_var = "x";
            instruction.op1 = "x";
            instruction.op2 = to_string(addValueDistribution(randomEngine));
        }
        process->code.push_back(instruction);
    }

    return process;
}

// ============================================================
// 4. SCHEDULER
// ============================================================
class Scheduler {
public:
    // members: Config, atomic cpuCycles, atomic running/generating flags,
    //          mutex, ready queue, vector of cores (one process pointer each,
    //          null = idle), list of all processes, next process id, OS thread
    Config config;
    MemoryManager memoryManager;
    atomic<unsigned long long> cpuCycles{0};
    atomic<bool> running{false};
    atomic<bool> generating{false};
    thread osThread;
    
    mutex mtx;
    deque<Process*> readyQueue;
    vector<Process*> cores;
    vector<Process*> allProcesses;
    unsigned long long nextProcessId = 1;

    ~Scheduler() { 
        stop(); 
        for (Process* p : allProcesses) {
            string error;
            if (!memoryManager.releaseProcessMemory(*p, error)) {
                cerr << "Error: unable to release memory for process "
                    << p->name << ": " << error << ".\n";
            }
            delete p;
        }
    }

    bool start(const Config& cfg, string& error) {
        stop();
        config = cfg;
        if (!memoryManager.initialize(config, error)) return false;
        cpuCycles = 0;
        cores.assign(config.numCpu, nullptr);
        running = true;
        osThread = thread(&Scheduler::loop, this);
        return true;
    }

    void stop() {
        running = false;
        if (osThread.joinable()) osThread.join();
    }

    void setGenerating(bool on) {
        generating = on;
    }

    void loop() {
        // While running:
        //   lock the mutex, then each CPU cycle:
        //     1. generateStep()
        //     2. wakeSleepers()
        //     3. dispatchStep()
        //     4. executeStep()
        //     5. cpuCycles++
        //   unlock, then sleep briefly so the loop doesn't spin at 100% CPU.
        while (running) {
            {
                lock_guard<mutex> lock(mtx);
                generateStep();
                wakeSleepers();
                dispatchStep();
                executeStep();
                cpuCycles++;
            }
            this_thread::sleep_for(chrono::milliseconds(1));
        }
    }

    void generateStep() {
        // If `generating` is true and cpuCycles % batchProcessFreq == 0:
        //   create a process named p01, p02, ... with generateProcess(),
        //   store it in the process list, push it to the ready queue.
        if (generating && (cpuCycles % config.batchProcessFreq == 0)) {
            string name = "p" + to_string(nextProcessId);
            Process* p = generateProcess(static_cast<int>(nextProcessId), name, config);

            // reserve the memory of the process, skip it if this fails
            string error;
            if (admitProcess(p, error) != nullptr) nextProcessId++;
        }
    }

    void wakeSleepers() {
        // For each SLEEPING process: if cpuCycles >= sleepUntil,
        //   set it READY and push it to the ready queue.
        for (Process* p : allProcesses) {
            if (p->state == State::SLEEPING && cpuCycles >= p->sleepUntil) {
                p->state = State::READY;
                readyQueue.push_back(p);
            }
        }
    }

    void dispatchStep() {
        // For each idle core: if the ready queue isn't empty,
        //   pop the front process, set RUNNING, set its core id,
        //   reset quantumUsed and delayLeft, put it on that core.
        for (size_t i = 0; i < cores.size(); ++i) {
            if (cores[i] == nullptr && !readyQueue.empty()) {
                Process* p = readyQueue.front();
                readyQueue.pop_front();
                
                p->state = State::RUNNING;
                p->assignedCore = i;
                p->quantumUsed = 0;
                p->delayLeft = config.delayPerExec;
                cores[i] = p;
            }
        }
    }

    void executeStep() {
        for (size_t i = 0; i < cores.size(); ++i) {
            Process* p = cores[i];
            if (p == nullptr) {
                memoryManager.stats.idleCpuTicks++;
                memoryManager.stats.totalCpuTicks++;
                continue;
            }

            if (p->delayLeft > 0) {
                // delays-per-exec wait: the process still holds the core, so it counts as active
                p->delayLeft--;
                p->quantumUsed++;
                memoryManager.stats.activeCpuTicks++;
                memoryManager.stats.totalCpuTicks++;
            } else {
                // page faults are handled inside this call while the process is on a core
                executeInstruction(*p, cpuCycles, memoryManager);
                p->delayLeft = config.delayPerExec;
                p->quantumUsed++;
                memoryManager.stats.activeCpuTicks++;
                memoryManager.stats.totalCpuTicks++;
            }

            if (p->state == State::FINISHED || p->state == State::SLEEPING) {
                // process finished (normal or violation), free its memory
                if (p->state == State::FINISHED) releaseFinishedProcess(*p);
                cores[i] = nullptr;
            } 
            else if (config.scheduler == "rr" && p->quantumUsed >= config.quantumCycles) {
                p->state = State::READY;
                readyQueue.push_back(p);
                cores[i] = nullptr;
            }
        }
    }

    Process* findProcess(const string& name) {
        // Search the process list by name; return nullptr if not found.
        lock_guard<mutex> lock(mtx);
        for (Process* p : allProcesses) {
            if (p->name == name) return p;
        }
        return nullptr;
    }

    // Reserves the memory of the process (page table only, frames are loaded by page faults).
    // Deletes the process and returns nullptr if it fails.
    Process* admitProcess(Process* p, string& error) {
        if (!memoryManager.allocateProcessMemory(*p, p->plannedMemoryBytes, error)) {
            delete p;
            return nullptr;
        }
        allProcesses.push_back(p);
        readyQueue.push_back(p);
        return p;
    }

    // Frees the frames and backing store pages of a finished process
    void releaseFinishedProcess(Process& p) {
        string error;
        if (!memoryManager.releaseProcessMemory(p, error)) {
            cerr << "Error: unable to release memory for process " << p.name << ": " << error << ".\n";
        }
        p.symbolSlots.clear();
    }

    Process* createProcess(const string& name, string& error, uint64_t memoryBytes = 0) {
        // Used by "screen -s". Under the lock:
        //   reject duplicate names (return nullptr),
        //   build with generateProcess(), store it, push to the ready queue,
        //   return the pointer.
        // memoryBytes = 0 uses a random size from the config, otherwise the given size
        lock_guard<mutex> lock(mtx);
        for (Process* p : allProcesses) {
            if (p->name == name) {
                error = "Process with name \"" + name + "\" already exists";
                return nullptr;
            }
        }

        Process* p = generateProcess(static_cast<int>(nextProcessId), name, config, memoryBytes);
        Process* admitted = admitProcess(p, error);
        if (admitted != nullptr) nextProcessId++;
        return admitted;
    }

    // Used by "screen -c". The instructions are already checked before this is called.
    Process* createProcessWithCode(const string& name, uint64_t memoryBytes,
        vector<Instruction> code, string& error) {
        lock_guard<mutex> lock(mtx);
        for (Process* p : allProcesses) {
            if (p->name == name) {
                error = "Process with name \"" + name + "\" already exists";
                return nullptr;
            }
        }

        auto p = new Process{};
        p->id = static_cast<int>(nextProcessId);
        p->name = name;
        p->state = State::READY;
        p->creationTimestamp = getTimestamp();
        p->plannedMemoryBytes = memoryBytes;
        p->code = move(code);

        Process* admitted = admitProcess(p, error);
        if (admitted != nullptr) nextProcessId++;
        return admitted;
    }

    string buildReport() {
        // Shared by "screen -ls" and "report-util". Under the lock, build a string with:
        //   - CPU utilization % (busy cores / total cores)
        //   - cores used and cores available
        //   - "Running processes:" each with name, timestamp, core, pc / total lines
        //   - "Finished processes:" each with name, timestamp, "Finished", total / total
        lock_guard<mutex> lock(mtx);
        int coresUsed = 0;
        for (Process* core : cores) {
            if (core != nullptr) coresUsed++;
        }
        
        int util = (config.numCpu == 0) ? 0 : (coresUsed * 100) / config.numCpu;
        
        stringstream ss;
        ss << "CPU utilization: " << util << "%\n";
        ss << "Cores used: " << coresUsed << "\n";
        ss << "Cores available: " << (config.numCpu - coresUsed) << "\n\n";
        
        ss << "----------------------------------------------\n";
        ss << "Running processes:\n";
        for (Process* p : allProcesses) {
            if (p->state != State::FINISHED) {
                string coreStr = (p->assignedCore != -1) ? to_string(p->assignedCore) : "N/A";
                ss << p->name << "\t(" << p->creationTimestamp << ")\tCore: " << coreStr 
                   << "\t" << p->pc << " / " << p->code.size() << "\n";
            }
        }
        
        ss << "\nFinished processes:\n";
        for (Process* p : allProcesses) {
            if (p->state == State::FINISHED) {
                ss << p->name << "\t(" << p->creationTimestamp << ")\tFinished\t" 
                   << p->code.size() << " / " << p->code.size() << "\n";
            }
        }
        ss << "----------------------------------------------\n";
        return ss.str();
    }

    string buildProcessSmiReport() {
        lock_guard<mutex> lock(mtx);

        unsigned long long coresUsed = 0;
        for (Process* core : cores) {
            if (core != nullptr) ++coresUsed;
        }
        unsigned long long cpuUtil = (config.numCpu == 0)
            ? 0
            : (coresUsed * 100) / config.numCpu;

        unsigned long long totalMem = memoryManager.stats.totalMemoryBytes;
        unsigned long long usedMem = memoryManager.stats.usedMemoryBytes;
        unsigned long long freeMem = memoryManager.stats.freeMemoryBytes;
        unsigned long long memUtil = (totalMem == 0)
            ? 0
            : (usedMem * 100) / totalMem;

        stringstream ss;
        ss << "---------------------------------------------\n";
        ss << "| PROCESS-SMI V01.00 Driver Version: 01.00  |\n";
        ss << "---------------------------------------------\n";
        ss << "CPU-Util: " << cpuUtil << "%\n";
        ss << "Memory Usage: " << usedMem << "B / " << totalMem << "B\n";
        ss << "Memory Util: " << memUtil << "%\n";
        ss << "Available Memory: " << freeMem << "B\n\n";
        ss << "=============================================\n";
        ss << "Running processes and memory usage:\n";
        ss << "---------------------------------------------\n";

        for (Process* p : allProcesses) {
            if (p->state != State::FINISHED) {
                unsigned long long procMem =
                    memoryManager.getProcessResidentMemoryBytes(
                        static_cast<uint64_t>(p->id)); // bytes of this process that are in memory now
                ss << p->name << " " << procMem << "B\n";
            }
        }
        ss << "---------------------------------------------\n";
        return ss.str();
    }

    string buildVmstatReport() {
        lock_guard<mutex> lock(mtx);

        unsigned long long activeCount = 0;
        unsigned long long inactiveCount = 0;
        for (Process* p : allProcesses) {
            if (p->state == State::RUNNING || p->state == State::READY) {
                ++activeCount;
            } else {
                ++inactiveCount;
            }
        }

        MemoryStats snapshot = memoryManager.stats;
        snapshot.activeProcesses = activeCount;
        snapshot.inactiveProcesses = inactiveCount;

        auto formatLine = [](unsigned long long value, const string& label) {
            char buf[96];
            snprintf(buf, sizeof(buf), "%12llu %s\n", value, label.c_str());
            return string(buf);
        };

        stringstream ss;
        ss << formatLine(snapshot.totalMemoryBytes, "B total memory");
        ss << formatLine(snapshot.usedMemoryBytes, "B used memory");
        ss << formatLine(snapshot.freeMemoryBytes, "B free memory");
        ss << formatLine(snapshot.activeProcesses, "active processes");
        ss << formatLine(snapshot.inactiveProcesses, "inactive processes");
        ss << formatLine(snapshot.idleCpuTicks, "idle cpu ticks");
        ss << formatLine(snapshot.activeCpuTicks, "active cpu ticks");
        ss << formatLine(snapshot.totalCpuTicks, "total cpu ticks");
        ss << formatLine(snapshot.pagesPagedIn, "pages paged in");
        ss << formatLine(snapshot.pagesPagedOut, "pages paged out");
        return ss.str();
    }    
};

// ============================================================
// 5. CLI HELPERS
// ============================================================
inline void printBanner() {
    cout << "    ▄▄▄▄▄▄▄▄▄▄   ▄▄▄▄▄▄▄▄▄▄   ▄▄▄▄▄▄▄▄▄   ▄▄▄▄▄▄▄▄▄▄    ▄▄▄▄▄▄▄▄▄▄   ▄▄▄▄▄▄▄▄▄▄  ▄▄▄▄   ▄▄▄▄ \n";
    cout << "    ███▓┌─ ███▓│ ▄██▓┌─ ███▓│ ▄▓█▓┌─ ███▓┐ ███▓┌─ ███▓┐ ███▓┌─ ███▓│ ▄██▓┌─ ███▓│ ███▓│  ███▓│\n";
    cout << "    ███▓│░  ───┘ ▀███▄▄▄▄▄ ─┘ ███▓│  ████│ ████▄▄▄██▀┌┘ ████▄▄  ───┘ ▀███▄▄▄▄▄ ─┘ ▀███▄▄▄████│\n";
    cout << "    ███▓│▒ ▄▄▄▄  ▄▄▄▄┌─ ███▓│ ███▓│  ███▓│ ███▓┌────┘ ▒ ███▓┌─┘▄▄▄▄  ▄▄▄▄┌─ ███▓│ ▄▄▄▄┌─ ███▓│\n";
    cout << "    ▀███▄▄▄███▓│ ▓███▄▄▄██▓┌┘ └▓██▄▄▄█▓┌─┘ ▓███│▀▀▀▀▀▀▀ ▀███▄▄▄███▓│ ▓███▄▄▄██▓┌┘ ▓███▄▄▄██▓┌┘\n";
    cout << "    ────────┘  ─────────┘    ───────┘    ───┘         ────────┘  ─────────┘   ─────────┘ \n";
    cout << "====================================\n";
    cout << "Welcome to CSOPESY Emulator!\n";
    cout << "Developers: \n";
    cout << "Campos, Don Oswin\n";
    cout << "Lim, Ethan Yuric\n";
    cout << "Co, Stephen\n";
    cout << "Gutierrez, Hanz\n";
    cout << "Last updated: 2026-11-04\n";
    cout << "====================================\n";
}

inline void clearScreen() {
    cout << "\033[2J\033[H"; // ANSI escape code to clear the terminal and move the cursor to the top-left corner
}

inline vector<string> tokenize(const string& line) {
    vector<string> tokens;
    istringstream iss(line);
    string tok;
    while (iss >> tok) tokens.push_back(tok);
    return tokens;
}

inline void printProcessInfo(Scheduler& s, Process* p) {
    if(!p) return;

    // printing of processes
    cout << "----------------------------------------------\n";
    cout << "Process Name: " << p->name << "\n";
    cout << "ID: " << p->id << "\n";
    cout << "Logs: " << "\n";
    for(const auto& log: p->logs) {
        cout << log << "\n";
    }
    cout << "\n";
    cout << "\n";

    // for printing the current instruction line and lines of code and if process is finished
    if(p->state == State::FINISHED) {
        cout << "Finished!!\n";
    }
    else {
        cout << "Current Instruction line: " << p->pc << "\n";
        cout << "Lines of code: " << p->code.size() << "\n";
    }
    cout << "----------------------------------------------\n";
}

inline void processScreen(Scheduler& s, const string& name) {
    string line;
    while(true) {
        cout << "\nroot:\\> ";
        if (!getline(cin, line)) break;

        auto tokens = tokenize(line);
        
        if(tokens.empty()) {
            continue;
        }

        if(tokens[0] == "process-smi") {
            Process* p = s.findProcess(name);
            if(p) {
                printProcessInfo(s, p);
            }
            else
            {
                cout << "Error: Process not found\n";
            }
        }
        else if(tokens[0] == "exit") {
            clearScreen();
            printBanner();
            return;
        }
        else {
            cout << "Unknown command. Please type valid commands\n";
        }
    }
}

inline string joinTokens(const vector<string>& tokens, size_t start, bool stripQuotes = true) {
    string joined;
    for (size_t i = start; i < tokens.size(); ++i) {
        if (!joined.empty()) joined += " ";
        joined += tokens[i];
    }
    if (stripQuotes && joined.size() >= 2 && joined.front() == '"' && joined.back() == '"') {
        joined = joined.substr(1, joined.size() - 2);
    }
    return joined;
}

// Memory size must be a power of 2 from 64 to 65536
inline bool parseMemorySize(const string& text, unsigned long long& out) {
    if (text.empty() || text.size() > 10 ||
        text.find_first_not_of("0123456789") != string::npos) return false;
    out = stoull(text);
    return isValidMemorySize(out);
}

// Returns the text after the first tokenCount tokens, this keeps the spaces inside the quotes
inline string rawRemainderAfterTokens(const string& line, size_t tokenCount) {
    size_t pos = 0;
    for (size_t i = 0; i < tokenCount; ++i) {
        pos = line.find_first_not_of(" \t", pos);
        if (pos == string::npos) return "";
        pos = line.find_first_of(" \t", pos);
        if (pos == string::npos) return "";
    }
    return trimCopy(line.substr(pos));
}

//   Parses one instruction. Formats:
//   DECLARE <var> <value>          ADD <var> <a> <b>        SUBTRACT <var> <a> <b>
//   SLEEP <0-255>                  PRINT("text")  or  PRINT("text" + <var>)
//   READ <var> <hex-address>       WRITE <hex-address> <value | var>
inline bool parseUserInstruction(const string& rawText, Instruction& ins) {
    const string text = trimCopy(rawText);
    ins = Instruction{};
    if (text.empty()) return false;

    const size_t split = text.find_first_of(" \t(");
    const string opcode = text.substr(0, split);
    const string rest = split == string::npos ? string() : trimCopy(text.substr(split));

    if (opcode == "PRINT") {
        if (rest.size() < 2 || rest.front() != '(' || rest.back() != ')') return false;
        const string inner = trimCopy(rest.substr(1, rest.size() - 2));
        if (inner.empty() || inner[0] != '"') return false;
        const size_t close = inner.find('"', 1);
        if (close == string::npos) return false;
        ins.type = Op::PRINT;
        ins.message = inner.substr(1, close - 1);
        const string tail = trimCopy(inner.substr(close + 1));
        if (!tail.empty()) {
            if (tail[0] != '+') return false;
            const string variable = trimCopy(tail.substr(1));
            if (!isIdentifier(variable)) return false;
            ins.printVariable = variable;
        }
        return true;
    }

    const vector<string> args = tokenize(rest);
    uint16_t literal = 0;
    auto isOperand = [&literal](const string& t) {
        return parseUint16Literal(t, literal) || isIdentifier(t);
    };

    if (opcode == "DECLARE") {
        if (args.size() != 2 || !isIdentifier(args[0]) || !parseUint16Literal(args[1], literal))
            return false;
        ins.type = Op::DECLARE;
        ins.result_var = args[0];
        ins.var = literal;
        return true;
    }
    if (opcode == "ADD" || opcode == "SUBTRACT") {
        if (args.size() != 3 || !isIdentifier(args[0]) || !isOperand(args[1]) || !isOperand(args[2]))
            return false;
        ins.type = opcode == "ADD" ? Op::ADD : Op::SUBTRACT;
        ins.result_var = args[0];
        ins.op1 = args[1];
        ins.op2 = args[2];
        return true;
    }
    if (opcode == "SLEEP") {
        if (args.size() != 1 || args[0].size() > 3 ||
            args[0].find_first_not_of("0123456789") != string::npos) return false;
        const unsigned long ticks = stoul(args[0]);
        if (ticks > 255) return false;
        ins.type = Op::SLEEP;
        ins.sleepTicks = static_cast<uint8_t>(ticks);
        return true;
    }
    if (opcode == "READ") { // [UPDATE C3]
        uint64_t address = 0;
        if (args.size() != 2 || !isIdentifier(args[0]) || !parseHexValue(args[1], address))
            return false;
        ins.type = Op::READ;
        ins.result_var = args[0];
        ins.memoryAddress = address;
        return true;
    }
    if (opcode == "WRITE") { // [UPDATE C4]
        uint64_t address = 0;
        if (args.size() != 2 || !parseHexValue(args[0], address) || !isOperand(args[1]))
            return false;
        ins.type = Op::WRITE;
        ins.memoryAddress = address;
        ins.valueOperand = args[1];
        return true;
    }
    return false;
}

// Splits the text at ';' (not inside quotes) and parses each instruction.
// Needs 1-50 instructions, returns false if something is wrong.
inline bool parseInstructionList(const string& text, vector<Instruction>& out) {
    const size_t MAX_USER_INSTRUCTIONS = 50;
    out.clear();

    vector<string> parts;
    string current;
    bool inQuotes = false;
    for (char c : text) {
        if (c == '"') inQuotes = !inQuotes;
        if (c == ';' && !inQuotes) {
            parts.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    if (inQuotes) return false; // missing closing quote
    parts.push_back(current);

    for (const string& part : parts) {
        const string trimmed = trimCopy(part);
        if (trimmed.empty()) continue; // skip empty, ex. a ; at the end
        Instruction ins;
        if (!parseUserInstruction(trimmed, ins)) { out.clear(); return false; }
        out.push_back(ins);
        if (out.size() > MAX_USER_INSTRUCTIONS) { out.clear(); return false; } // [UPDATE C2]
    }
    return !out.empty(); 
}

// Handles screen -s <name> <memory_size>
inline void handleScreenCreateWithMemory(
    Scheduler& s, const string& name, const string& memoryText) {
    unsigned long long memoryBytes = 0;
    if (!parseMemorySize(memoryText, memoryBytes)) {
        cout << "invalid memory allocation\n";
        return;
    }
    string error;
    Process* p = s.createProcess(name, error, memoryBytes);
    if (p == nullptr) {
        cout << "Error: " << error << ".\n";
        return;
    }
    processScreen(s, name);
}

inline unsigned long long autoMemorySize(const vector<Instruction>& code) {
    unsigned long long needed = MemoryManager::SYMBOL_TABLE_SIZE_BYTES;
    for (const Instruction& ins : code) {
        if (ins.type == Op::READ || ins.type == Op::WRITE) {
            const unsigned long long end = ins.memoryAddress > 65536 ? 65536 : ins.memoryAddress + 2;
            if (end > needed) needed = end;
        }
    }
    unsigned long long size = MemoryManager::SYMBOL_TABLE_SIZE_BYTES;
    while (size < needed && size < 65536) size *= 2;
    return size;
}

inline void handleScreenCreateWithInstructions(
    Scheduler& s, const string& name, const string& memoryText, const string& instructionText) {
    unsigned long long memoryBytes = 0;
    if (!memoryText.empty() && !parseMemorySize(memoryText, memoryBytes)) {
        cout << "invalid memory allocation\n";
        return;
    }

    string text = trimCopy(instructionText);
    if (text.size() < 2 || text.front() != '"' || text.back() != '"') { // instructions must be in quotes
        cout << "invalid command\n";
        return;
    }
    text = text.substr(1, text.size() - 2);

    
    for (size_t pos = text.find("\\\""); pos != string::npos; pos = text.find("\\\"", pos + 1)) {
        text.erase(pos, 1);
    }

    // check all instructions first so no process is created if one is wrong
    vector<Instruction> code;
    if (!parseInstructionList(text, code)) {
        cout << "invalid command\n";
        return;
    }

    if (memoryText.empty()) memoryBytes = autoMemorySize(code);

    string error;
    Process* p = s.createProcessWithCode(name, memoryBytes, move(code), error);
    if (p == nullptr) {
        cout << "Error: " << error << ".\n";
        return;
    }
    processScreen(s, name);
}

// rawLine is the input line as typed (keeps the spaces inside the quotes)
inline void handleScreenCommand(
    Scheduler& s, const vector<string>& tokens, const string& rawLine = "") {
    if (tokens.size() < 2) {
        cout << "Usage: screen -s <name> <memory_size> | screen -c <name> [<memory_size>] \"<instructions>\" | screen -r <name> | screen -ls\n";
        return;
    }

    if (tokens[1] == "-c") {
        if (tokens.size() < 4) {
            cout << "Usage: screen -c <name> [<memory_size>] \"<instructions>\"\n";
            return;
        }
        // the 4th word is the memory size unless it already starts the quoted instructions
        const bool hasSize = tokens[3].front() != '"';
        const size_t skip = hasSize ? 4 : 3;
        if (tokens.size() <= skip) {
            cout << "Usage: screen -c <name> [<memory_size>] \"<instructions>\"\n";
            return;
        }
        const string instructionText = rawLine.empty()
            ? joinTokens(tokens, skip, false)
            : rawRemainderAfterTokens(rawLine, skip);
        handleScreenCreateWithInstructions(s, tokens[2], hasSize ? tokens[3] : "", instructionText);
        return;
    }
    if (tokens[1] == "-s" && tokens.size() >= 3) {
        if (tokens.size() >= 4) {
            handleScreenCreateWithMemory(s, tokens[2], tokens[3]); // [UPDATE B1]
        } else {
            string name = tokens[2];
            string error;
            Process* p = s.createProcess(name, error); // memory size is random from the config
            if (p == nullptr) {
                cout << "Error: " << error << ".\n";
            } else {
                processScreen(s, name);
            }
        }
    } 
    else if (tokens[1] == "-r" && tokens.size() >= 3) {
        string name = tokens[2];
        Process* p = s.findProcess(name);
        if (p != nullptr && p->memoryAccessViolation) {
            // [UPDATE B6] message from the specs
            cout << "Process " << name
                << " shut down due to memory access violation error that occurred at "
                << p->memoryViolationTime << ". "
                << p->memoryViolationAddress << " invalid.\n";
        }
        else if (p == nullptr || p->state == State::FINISHED) {
            cout << "Process " << name << " not found.\n"; // [UPDATE B6]
        } else {
            processScreen(s, name);
        }
    } 
    else if (tokens[1] == "-ls") {
        cout << s.buildReport();
    } 
    else {
        cout << "Invalid screen command usage.\n";
    }
}

inline void handleReportUtil(Scheduler& s) {
    ofstream logFile("csopesy-log.txt");
    if (logFile.is_open()) {
        logFile << s.buildReport();
        logFile.close();
        cout << "Report generated at csopesy-log.txt!\n";
    } else {
        cout << "Error: File not Found\n";
    }
}

inline void handleProcessSmi(Scheduler& s) {
    cout << s.buildProcessSmiReport();
}

inline void handleVmstat(Scheduler& s) {
    cout << s.buildVmstatReport();
}

inline bool handleInitialize(Scheduler& s) {
    Config cfg;
    if (!loadConfig("config.txt", cfg)) return false;
    string error;
    if (!s.start(cfg, error)) {
        cout << "Error: " << error << ".\n";
        return false;
    }
    cout << "Configuration loaded from config.txt.\n";
    cout << "Initialized with " << cfg.numCpu << " CPU(s)\n";
    cout << "Scheduler: " << cfg.scheduler << "\n";
    cout << "Quantum Cycles: " << cfg.quantumCycles << "\n";
    cout << "Batch Process Frequency: " << cfg.batchProcessFreq << "\n";
    cout << "Min Instructions: " << cfg.minIns << "\n";
    cout << "Max Instructions: " << cfg.maxIns << "\n";
    cout << "Delays per Execution: " << cfg.delayPerExec << "\n";
    cout << "Maximum Overall Memory: " << cfg.maxOverallMem << " bytes\n";
    cout << "Memory per Frame: " << cfg.memPerFrame << " bytes\n";
    cout << "Process Memory Range: " << cfg.minMemPerProc << " - "
        << cfg.maxMemPerProc << " bytes\n";
    return true;
}

inline void handleHelp() {
    cout << "Available commands:\n";
    cout << "  initialize       Initialize the scheduler with config.txt\n";
    cout << "  screen -s <name> Create and enter a new process screen\n";
    cout << "  screen -s <name> <memory_size> Create a process with a memory allocation (power of 2, 64-65536 bytes)\n";
    cout << "  screen -c <name> [<memory_size>] \"<instructions>\" Create a process with 1-50 custom instructions\n";
    cout << "  screen -r <name> Resume an existing process screen\n";
    cout << "  screen -ls       List all processes\n";
    cout << "  scheduler-start  Start the scheduler\n";
    cout << "  scheduler-stop   Stop the scheduler\n";
    cout << "  report-util      Generate a utilization report\n";
    cout << "  process-smi      Show CPU/memory usage and the memory of each running process\n";
    cout << "  vmstat           Show memory, CPU tick, and paging statistics\n";
    cout << "  help             Show this help message\n";
    cout << "  exit             Exit the program\n";
}