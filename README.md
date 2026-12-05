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
 
**Main entry file:** `main.cpp`
 
## Prerequisites
* **C++ Compiler:** `g++` with C++17 support and `pthread` library.
* **Operating System:** Windows (Command Prompt / PowerShell).
 
## Configuration (`config.txt`)
Before running the program, ensure a `config.txt` file is placed in the root directory with the following parameters. Every parameter is required, and each one is written as `key value` on its own line. If the file is missing or a value is wrong, `initialize` shows an error and the program stays uninitialized. The file can be changed between runs without recompiling.
 
| Parameter | Description |
| :--- | :--- |
| **`num-cpu`** | Number of CPUs available. The range is $[1, 128]$. |
| **`scheduler`** | The scheduler algorithm: `"fcfs"` or `"rr"`. |
| **`quantum-cycles`** | The time slice given for each processor if a round-robin scheduler is used. Has no effect on other schedulers. The range is $[1, 2^{32}]$. |
| **`batch-process-freq`** | The frequency of generating processes in the `scheduler-start` command in CPU cycles. The range is $[1, 2^{32}]$. If one, a new process is generated at the end of each CPU cycle. |
| **`min-ins`** | The minimum instructions/command per process. The range is $[1, 2^{32}]$. |
| **`max-ins`** | The maximum instructions/command per process. The range is $[1, 2^{32}]$. Must not be less than `min-ins`. |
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
 
### Run Instructions
1. Make sure `config.txt` is in the same folder as `main.exe`.
2. Run `main.exe`, then type `initialize` before any other command.
 
### Available Commands in the Program
 
| Command | Arguments / Input | Description |
| :--- | :--- | :--- |
| **`initialize`** (or `init`) | *None* | Loads parameters from `config.txt` and starts the scheduler background threads. Before this command, only `initialize` and `exit` are accepted. |
| **`screen -s`** | `<process name>` | Creates a new process with a random memory size from the configured range and enters its virtual screen. |
| **`screen -s`** | `<process name> <memory size>` | Creates a process with the requested memory size and enters its virtual screen. The size must be a power of two from 64 to 65536 bytes, otherwise `invalid memory allocation` is shown. |
| **`screen -c`** | `<process name> <memory size> "<instructions>"` | Creates a process with 1-50 user-defined instructions separated by `;` and enters its virtual screen. A wrong instruction, or fewer than 1 or more than 50 instructions, shows `invalid command` and no process is created. |
| **`screen -r`** | `<process name>` | Resumes/enters the virtual screen of an existing running process. A missing or normally finished process shows `Process <name> not found.` A process stopped by a memory access violation shows the violation message instead. |
| **`screen -ls`** | *None* | Displays overall CPU utilization, core usage statistics, and a full list of running and finished processes. |
| **`scheduler-start`** | *None* | Activates the background process generator loop based on the batch frequency. |
| **`scheduler-stop`** | *None* | Pauses the automatic process generation loop. |
| **`report-util`** | *None* | Exports the current utilization report to a file named `csopesy-log.txt`. |
| **`process-smi`** | *None* | Displays CPU utilization, memory usage and utilization, available memory, and the memory each running process currently has in memory. |
| **`vmstat`** | *None* | Displays total, used and free memory, active and inactive processes, idle/active/total CPU ticks, and the number of pages paged in and paged out. |
| **`help`** | *None* | Displays the list of available commands. |
| **`exit`** | *None* | Safely stops background threads and terminates the program. |
 
### Instructions for `screen -c`
Instructions are separated by `;` and the whole list is inside double quotes.
 
| Instruction | Description |
| :--- | :--- |
| **`DECLARE <var> <value>`** | Declares a variable with a value. |
| **`ADD <var> <var or value> <var or value>`** | Adds the two operands and stores the result in `<var>`. |
| **`SUBTRACT <var> <var or value> <var or value>`** | Subtracts the second operand from the first and stores the result in `<var>`. |
| **`SLEEP <0-255>`** | Sleeps the process for the given number of CPU ticks. |
| **`PRINT("text")`** or **`PRINT("text" + <var>)`** | Adds a message (with an optional variable value) to the process logs. |
| **`READ <var> <hex-address>`** | Reads a `uint16` from the address into `<var>`. A location that was never written reads as 0. |
| **`WRITE <hex-address> <var or value>`** | Writes a `uint16` to the address. |
 
Example:
```text
screen -c p1 256 "DECLARE x 5; WRITE 0x80 x; READ y 0x80; PRINT("y=" + y)"
```
 
*Note: The memory manager pre-allocates simulated physical memory, uses demand paging (a page is loaded only when a running process needs it) with LRU replacement, and stores evicted pages in the human-readable `csopesy-backing-store.txt` file. The file is initialized on `initialize`; each record contains a process ID, virtual page number, and page bytes in hexadecimal for a page currently swapped out. The memory and backing-store pages of a process are released when the process finishes. The first 64 bytes of every process are its symbol table, which holds at most 32 `uint16` variables (2 bytes each). Variable values are limited to 0-65535, and new variables after the 32nd are ignored. `READ`/`WRITE` cannot use addresses `0x0`-`0x3F` (the symbol table). An invalid address stops the process, and `screen -r <name>` shows `Process <name> shut down due to memory access violation error that occurred at <HH:MM:SS>. <hex address> invalid.` While inside a process screen via `screen -s`, `screen -c` or `screen -r`, `process-smi` displays that process's internal details/logs, and `exit` returns to the main menu.*
 