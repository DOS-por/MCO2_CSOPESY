// functions.h -- ALL structs, classes and functions locations

#pragma once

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
    map<string, uint16_t> variables;  // Variables of the process
    vector<string> logs;  // Logs generated by the process
    vector<Instruction> code;  // Instructions/code of the process

    unsigned long long memorySizeBytes = 0; // Memory size allocated to the process in bytes
    vector<struct PageTableEntry> pageTable; // Virtual pages and their optional resident frames
    bool memoryAccessViolation = false; // Flag indicating if a memory access violation occurred
    string memoryViolationTime; // Timestamp of the memory access violation
    string memoryViolationAddress; // Address that caused the memory access violation
};

struct PageTableEntry {
    optional<size_t> residentFrame;
};

struct MemoryFrame { // Represents a single memory frame in the system
    bool occupied = false; // Indicates if the frame is occupied
    unsigned long long processId = 0; // ID of the process occupying the frame
    size_t pageNumber = 0; // Page number mapped to this frame
    uint64_t lastAccessSequence = 0;
    vector<uint8_t> bytes;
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
    unsigned long long pagesPagedIn = 0; // Number of pages paged in from backing store
    unsigned long long pagesPagedOut = 0; // Number of pages paged out to backing store
};

class MemoryManager {
public:
    static constexpr size_t SYMBOL_TABLE_SIZE_BYTES = 64;
    static constexpr const char* BACKING_STORE_PATH = "csopesy-backing-store.txt";

    vector<MemoryFrame> frames;
    MemoryStats stats;
    uint64_t pageSizeBytes = 0;
    uint64_t nextAccessSequence = 0;

    void initialize(const Config& config) {
        frames.assign(
            static_cast<size_t>(config.maxOverallMem / config.memPerFrame),
            MemoryFrame{});
        pageSizeBytes = config.memPerFrame;
        nextAccessSequence = 0;
        stats.totalMemoryBytes = config.maxOverallMem;
        stats.freeMemoryBytes = config.maxOverallMem;
    }

    bool allocateProcessMemory(Process&, uint64_t) {
        // TODO: Reserve process pages and initialize its page table.
        return false;
    }

    void releaseProcessMemory(Process&) {
        // TODO: Release the process's frames and backing-store entries.
    }

    PageFaultStatus handlePageFault(Process&, size_t) {
        // TODO: Load the requested page or select a victim frame.
        return PageFaultStatus::InvalidPage;
    }

    MemoryAccessResult readWord(Process&, uint64_t, uint16_t&) {
        // TODO: Resolve the virtual address and read a uint16 value.
        return {MemoryAccessStatus::BackingStoreError, 0};
    }

    MemoryAccessResult writeWord(Process&, uint64_t, uint16_t) {
        // TODO: Resolve the virtual address and write a uint16 value.
        return {MemoryAccessStatus::BackingStoreError, 0};
    }

private:
    bool readBackingStore(
        const Process&, size_t, vector<uint8_t>&) {
        // TODO: Restore evicted pages from BACKING_STORE_PATH.
        return false;
    }

    bool writeBackingStore(
        const Process&, size_t, const vector<uint8_t>&) {
        // TODO: Persist evicted pages to BACKING_STORE_PATH.
        return false;
    }

    bool eraseBackingStorePages(uint64_t) {
        // TODO: Remove a process's records from BACKING_STORE_PATH.
        return false;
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

inline void executeInstruction(Process& p, unsigned long long currentCycle) {
    
    // Check if program counter has exceeded code size, indicating process has finished.
    if (p.pc >= p.code.size()) {
        p.state = State::FINISHED;
        p.variables.clear();
        return;
    }

    // Fetches the current instruction to execute.
    const Instruction& instruction = p.code[static_cast<size_t>(p.pc)];
    auto readOperand = [&p](const string& operand) -> uint16_t {
        if (!operand.empty() &&
            operand.find_first_not_of("0123456789") == string::npos) {
            unsigned int value = 0;
            for (char digit : operand) {
                value = value * 10 + static_cast<unsigned int>(digit - '0');
                if (value > 65535) return 65535;
            }
            return static_cast<uint16_t>(value);
        }   
        return p.variables[operand];
    };

    // Executes the instruction based on its type.
    switch (instruction.type) {
    case Op::PRINT: { // Handles PRINT operation
        string message = instruction.message;
        const string& variableName = instruction.printVariable.empty()
            ? instruction.op1
            : instruction.printVariable;
        if (!variableName.empty()) {
            auto variable = p.variables.find(variableName);
            message += variable == p.variables.end()
                ? "0"
                : to_string(variable->second);
        }
        p.logs.push_back("(" + getTimestamp() + ") Core:" +
            to_string(p.assignedCore + 1) + " \"" + message + "\"");
        break;
    }
    case Op::DECLARE: // Handles DECLARE operation
        p.variables[instruction.result_var] = instruction.var;
        break;
    case Op::ADD: { // Handles ADD operation
        const long long lhs = readOperand(instruction.op1);
        const long long rhs = readOperand(instruction.op2);
        p.variables[instruction.result_var] = clampUint16(lhs + rhs);
        break;
    }
    case Op::SUBTRACT: { // Handles SUBTRACT operation
        const long long lhs = readOperand(instruction.op1);
        const long long rhs = readOperand(instruction.op2);
        p.variables[instruction.result_var] = clampUint16(lhs - rhs);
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
    case Op::READ:
    case Op::WRITE:
        // TODO: Route memory instructions through the memory manager.
        break;
    }

    ++p.pc;
    if (p.pc >= p.code.size()) {
        p.state = State::FINISHED;
        p.variables.clear();
    }
}

inline Process* generateProcess(int id, const string& name, const Config& cfg) {
    // TODO: Assign process memory and add generated READ/WRITE instructions.
    static thread_local mt19937_64 randomEngine(random_device{}());
    uniform_int_distribution<unsigned long long> lengthDistribution(
        cfg.minIns, cfg.maxIns);
    uniform_int_distribution<unsigned int> addValueDistribution(1, 10);
    const unsigned long long targetLength = lengthDistribution(randomEngine);

    auto process = new Process{};
    process->id = id;
    process->name = name;
    process->state = State::READY;
    process->creationTimestamp = getTimestamp();
    process->variables["x"] = 0;

    // Alternate PRINT("Value from: " + x) and ADD(x, x, 1-10).
    process->code.reserve(static_cast<size_t>(targetLength));
    for (unsigned long long i = 0; i < targetLength; ++i) {
        Instruction instruction{};
        if (i % 2 == 0) {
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
            delete p;
        }
    }

    void start(const Config& cfg) {
        stop();
        config = cfg;
        memoryManager.initialize(config);
        cpuCycles = 0;
        cores.assign(config.numCpu, nullptr);
        running = true;
        osThread = thread(&Scheduler::loop, this);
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
            Process* p = generateProcess(nextProcessId, name, config);
            nextProcessId++;
            
            allProcesses.push_back(p);
            readyQueue.push_back(p);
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
        // For each busy core:
        //   1. If delayLeft > 0: decrement it (busy-wait), count a quantum tick, move on.
        //   2. Otherwise executeInstruction(), reset delayLeft = delayPerExec,
        //      count a quantum tick.
        //   3. If the process is FINISHED or SLEEPING: free the core.
        //   4. Else if scheduler is "rr" and quantumUsed >= quantumCycles:
        //      set READY, push to the back of the ready queue, free the core.
        //   5. "fcfs" never preempts.
        for (size_t i = 0; i < cores.size(); ++i) {
            Process* p = cores[i];
            if (p == nullptr) continue;

            if (p->delayLeft > 0) {
                p->delayLeft--;
                p->quantumUsed++;
            } else {
                executeInstruction(*p, cpuCycles);
                p->delayLeft = config.delayPerExec;
                p->quantumUsed++;
            }

            if (p->state == State::FINISHED || p->state == State::SLEEPING) {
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

    Process* createProcess(const string& name) {
        // Used by "screen -s". Under the lock:
        //   reject duplicate names (return nullptr),
        //   build with generateProcess(), store it, push to the ready queue,
        //   return the pointer.
        lock_guard<mutex> lock(mtx);
        for (Process* p : allProcesses) {
            if (p->name == name) return nullptr;
        }
        
        Process* p = generateProcess(nextProcessId, name, config);
        nextProcessId++;
        
        allProcesses.push_back(p);
        readyQueue.push_back(p);
        return p;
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

inline string joinTokens(const vector<string>& tokens, size_t start) {
    string joined;
    for (size_t i = start; i < tokens.size(); ++i) {
        if (!joined.empty()) joined += " ";
        joined += tokens[i];
    }
    if (joined.size() >= 2 && joined.front() == '"' && joined.back() == '"') {
        joined = joined.substr(1, joined.size() - 2);
    }
    return joined;
}

inline void handleScreenCreateWithMemory(
    Scheduler&, const string&, const string&) {
    // TODO: Validate the requested memory size, allocate it, and enter the process screen.
    cout << "Memory-sized process creation is not implemented yet.\n";
}

inline void handleScreenCreateWithInstructions(
    Scheduler&, const string&, const string&, const string&) {
    // TODO: Parse and enqueue 1-50 user-defined instructions for the process.
    cout << "User-defined process instructions are not implemented yet.\n";
}

inline void handleScreenCommand(Scheduler& s, const vector<string>& tokens) {
    if (tokens.size() < 2) {
        cout << "Usage: screen -s <name> <memory_size> | screen -c <name> <memory_size> \"<instructions>\" | screen -r <name> | screen -ls\n";
        return;
    }

    if (tokens[1] == "-c") {
        if (tokens.size() < 5) {
            cout << "Usage: screen -c <name> <memory_size> \"<instructions>\"\n";
            return;
        }
        handleScreenCreateWithInstructions(
            s, tokens[2], tokens[3], joinTokens(tokens, 4));
        return;
    }
    if (tokens[1] == "-s" && tokens.size() >= 3) {
        if (tokens.size() >= 4) {
            handleScreenCreateWithMemory(s, tokens[2], tokens[3]);
        } else {
            string name = tokens[2];
            Process* p = s.createProcess(name);
            if (p == nullptr) {
                cout << "Error: Process with name \"" << name << "\" already exists.\n";
            } else {
                processScreen(s, name);
            }
        }
    } 
    else if (tokens[1] == "-r" && tokens.size() >= 3) {
        string name = tokens[2];
        Process* p = s.findProcess(name);
        if (p != nullptr && p->memoryAccessViolation) {
            cout << "Process " << name
                << " shut down due to a memory access violation error that occurred at "
                << p->memoryViolationTime << ". "
                << p->memoryViolationAddress << " invalid.\n";
        }
        else if (p == nullptr || p->state == State::FINISHED) {
            cout << "Process \"" << name << "\" not found or already finished.\n";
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

inline void handleProcessSmi(Scheduler&) {
    // TODO: Summarize available/used memory and per-process memory usage.
}

inline void handleVmstat(Scheduler&) {
    // TODO: Report memory, idle/active CPU ticks, and pages paged in/out.
}

inline bool handleInitialize(Scheduler& s) {
    Config cfg;
    if (!loadConfig("config.txt", cfg)) return false;
    s.start(cfg);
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
    cout << "  screen -s <name> <memory_size> Create a process with a memory allocation (placeholder)\n";
    cout << "  screen -c <name> <memory_size> \"<instructions>\" Create a process with custom instructions (placeholder)\n";
    cout << "  screen -r <name> Resume an existing process screen\n";
    cout << "  screen -ls       List all processes\n";
    cout << "  scheduler-start  Start the scheduler\n";
    cout << "  scheduler-stop   Stop the scheduler\n";
    cout << "  report-util      Generate a utilization report\n";
    cout << "  process-smi      Show a memory and process summary (placeholder)\n";
    cout << "  vmstat           Show memory, CPU tick, and page statistics (placeholder)\n";
    cout << "  help             Show this help message\n";
    cout << "  exit             Exit the program\n";
}
