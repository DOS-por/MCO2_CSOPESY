# CSOPESY-MCO1-Process Scheduler and CLI

## Group Developers
* Campos, Don Oswin
* Lim, Ethan Yuric
* Gutierrez, Hanz
* Co, Stephen

### Project Structure

```text
my_console_project/
├── main.cpp                        # Primary entry point (contains the main() function)
├── README.md                       # Project documentation & setup instructions
└── functions.h                     # file that contains all of the functions for each of the sections of the Program
└── config.txt                      # file that contains the configurations of the program
└── csopesy-log.txt                 # file that contains the report of the utilization
└── csopesy-backing-store.txt        # pages evicted during execution
```

## Prerequisites
* **C++ Compiler:** `g++` with C++17 support and `pthread` library.
* **Operating System:** Windows (Command Prompt / PowerShell).

## Configuration (`config.txt`)
Before running the program, ensure a `config.txt` file is placed in the root directory with the following parameters:

| Parameter | Description |
| :--- | :--- |
| **`num-cpu`** | Number of CPUs available. The range is $[1, 128]$. |
| **`scheduler`** | The scheduler algorithm: `"fcfs"` or `"rr"`. |
| **`quantum-cycles`** | The time slice given for each processor if a round-robin scheduler is used. Has no effect on other schedulers. The range is $[1, 2^{32}]$. |
| **`batch-process-freq`** | The frequency of generating processes in the `scheduler-start` command in CPU cycles. The range is $[1, 2^{32}]$. If one, a new process is generated at the end of each CPU cycle. |
| **`min-ins`** | The minimum instructions/command per process. The range is $[1, 2^{32}]$. |
| **`max-ins`** | The maximum instructions/command per process. The range is $[1, 2^{32}]$. |
| **`delays-per-exec`** | Delay before executing the next instruction in CPU cycles. The delay is a “busy-waiting” scheme wherein the process remains in the CPU. The range is $[0, 2^{32}]$. If zero, each instruction is executed per CPU cycle. |
| **`max-overall-mem`** | Maximum simulated memory in bytes; a power of two in the range [64, 65536]. |
| **`mem-per-frame`** | Simulated frame/page size in bytes; a power of two in the range [64, 65536] and no larger than `max-overall-mem`. |
| **`min-mem-per-proc`** | Minimum process memory size; a power of two in the range [64, 65536]. |
| **`max-mem-per-proc`** | Maximum process memory size; a power of two in the range [64, 65536] and no smaller than `min-mem-per-proc`. |


## Build and Run Instructions

### Compilation Instructions
1. Open your terminal in the root directory where `main.cpp` and `functions.h` are located.
2. Run the compilation command:
   ```bash
   g++ -std=c++17 -pthread main.cpp -o main.exe
   ```

### Available Commands in the Program

| Command | Arguments / Input | Description |
| :--- | :--- | :--- |
| **`initialize`** (or `init`) | *None* | Loads parameters from `config.txt` and starts the scheduler background threads. |
| **`screen -s`** | `<process name>` | Existing MO1 form creates a new process and enters its virtual screen. |
| **`screen -s`** | `<process name> <memory size>` | Recognized placeholder for creating a process with a requested memory allocation; memory allocation is not implemented yet. |
| **`screen -c`** | `<process name> <memory size> "<instructions>"` | Recognized placeholder for creating a process with 1-50 user-defined instructions; instruction parsing/execution is not implemented yet. |
| **`screen -r`** | `<process name>` | Resumes/enters the virtual screen of an existing process. |
| **`screen -ls`** | *None* | Displays overall CPU utilization, core usage statistics, and a full list of running and finished processes. |
| **`scheduler-start`** | *None* | Activates the background process generator loop based on the batch frequency. |
| **`scheduler-stop`** | *None* | Pauses the automatic process generation loop. |
| **`report-util`** | *None* | Exports the current utilization report to a file named `csopesy-log.txt`. |
| **`process-smi`** | *None* | Placeholder for a memory and per-process memory summary; not implemented yet. |
| **`vmstat`** | *None* | Placeholder for active/inactive process, memory, and page statistics; not implemented yet. |
| **`help`** | *None* | Displays the list of available commands. |
| **`exit`** | *None* | Safely stops background threads and terminates the program. |

*Note: The memory manager now pre-allocates simulated physical memory, handles page faults with LRU replacement, and stores evicted pages in the human-readable `csopesy-backing-store.txt` file. The file is initialized on `initialize`; each record contains a process ID, virtual page number, and page bytes in hexadecimal for a page currently swapped out. This manager is not yet wired into process creation or READ/WRITE execution. Memory-sized process creation, custom instructions, and memory reports remain placeholders. While inside a process screen via `screen -s` or `screen -r`, `process-smi` continues to display that process's internal details/logs, and `exit` returns to the main menu. The main-menu `process-smi` and `vmstat` commands are recognized placeholders and do not yet display system statistics.*
