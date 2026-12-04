# MO2 Implementation TODO

This checklist follows the MO2 specification. The current branch contains initial scaffolding; checked items below record that setup, not completed MO2 behavior.

## 1. Complete first: agree on shared interfaces

- [x] Confirm memory configuration and process-memory rules:
  - Memory sizes are powers of two in `[64, 65536]` bytes.
  - `max-overall-mem`, `mem-per-frame`, `min-mem-per-proc`, and `max-mem-per-proc`
    are loaded and validated; frame size cannot exceed total memory and minimum
    process memory cannot exceed maximum.
  - Allocate `max-overall-mem / mem-per-frame` physical frames at initialization;
    page size equals frame size. Physical frames are populated lazily on page
    faults; process creation reserves virtual pages, not resident frames.
  - For a process size `M`, reserve `ceil(M / mem-per-frame)` virtual pages.
    Addresses are process-relative byte offsets in `[0, M)`; the final page may
    be partial, and every byte of a two-byte access must be within that exact
    range. Host pointers and addresses are never exposed as simulated addresses.
- [x] Choose and document a page-replacement policy and its tie-breaking behavior:
  - Use LRU; update recency on every successful memory access.
  - Evict the least-recently-used resident page; break ties by lowest physical
    frame index.
- [x] Finalize the memory-manager API, page-table representation, and ownership
  rules before parallel implementation:
  - A process page-table entry is either resident with a physical frame index
    or nonresident; its backing-store key is `(process id, virtual page number)`.
  - `MemoryManager` owns physical frame bytes, frame metadata, and backing-store
    I/O. `Process` owns its requested virtual-memory size and page table.
    `Scheduler` owns process objects and calls memory release before a process
    is destroyed.
  - `allocateProcessMemory` reserves virtual pages; `readWord` and `writeWord`
    return a typed result (`Success`, `PageFault`, `InvalidAddress`, or
    `BackingStoreError`) and identify the faulting virtual page. The CPU worker
    resolves a page fault with `handlePageFault` and retries the same instruction.
  - The scheduler mutex protects process/page-table/frame state; memory-manager
    methods do not acquire a second lock. UI/reporting code must read snapshots
    under the scheduler lock rather than retain unlocked process pointers.
- [x] Confirm the instruction representation and parser contract for
  `READ <variable> <hex-address>` and `WRITE <hex-address> <value>`:
  - Keep `READ`/`WRITE` as `Instruction` opcodes. Parse a memory address once
    into a `uint64_t` process-relative byte offset; accept hexadecimal digits
    with an optional `0x`/`0X` prefix and reject overflow or trailing characters.
  - Store the `READ` destination in `result_var`; store the `WRITE` operand in
    `valueOperand` for runtime resolution as a literal or process variable.
  - Treat memory words as 16-bit little-endian values. Byte addresses need not
    be aligned; accesses crossing a page boundary fault each missing page in
    turn, and accesses crossing the process's exact allocation are invalid.
- [x] Resolve specification inconsistencies for CLI compatibility:
  - Require the memory-size argument for `screen -c`; the formal syntax takes
    precedence over the examples that omit it.
  - Require the memory-size argument for `screen -s`; MO2's explicit form
    supersedes the legacy MO1 no-size form.
  - Permit `exit` before `initialize`; the PDF explicitly lists it as the sole
    exception to the initialization gate.
  - Recognize only `scheduler-start`; `scheduler-test` is its former name and
    `scheduler_start` is not part of the accepted command interface.
- [x] Preserve existing MO1 features except where MO2 explicitly changes them.

## 2. Then: parallel implementation tracks

These tracks can proceed simultaneously once the shared interfaces above are
agreed. Parsing and report presentation can be developed independently against
the agreed interfaces; actual memory access, scheduler integration, and accurate
reports depend on the memory-manager and counter implementations.

### A. Physical memory, paging, and backing store

- [x] Pre-allocate the simulated physical memory within the emulator's own
  address space at startup and implement frame allocation, process page tables,
  and per-process virtual-memory reservation/release.
- [x] Implement demand paging: resolve page faults, load pages into free frames,
  and evict a victim to the backing store when memory is full using the agreed
  replacement policy; restore the requested page from the backing store.
- [x] Implement persistent backing-store reads and writes using
  `csopesy-backing-store.txt`; make its contents inspectable while the program
  is running.
- [x] Track used/free memory and page-in/page-out counters accurately:
  page-in counts each successfully resolved demand fault (including a
  zero-initialized page); page-out counts each successfully persisted victim.

### B. Process creation, lifetime, and scheduler integration

- [ ] Implement `screen -s <process_name> <process_memory_size>` with validation
  and allocation; reject out-of-range or non-power-of-two sizes with
  `invalid memory allocation` and require at least 64 bytes.
- [ ] Allocate the fixed 64-byte symbol-table segment per process and enforce
  the maximum of 32 `uint16` variables (2 bytes each).
- [ ] Assign generated processes memory sizes within the configured range and
  include generated memory-access instructions where required.
- [ ] Request/resolve pages when a process is assigned CPU time, and retry an
  instruction after page-fault handling until its required page is resident.
  Physical allocation and fault handling must happen only while the process
  is assigned a CPU worker; symbol-table accesses, including declarations,
  must also fault when their pages are absent.
- [ ] Release a process's memory and backing-store state when it finishes.
- [ ] Record memory access violations, stop the offending process, and make
  `screen -r <process_name>` display `Process <name> shut down due to memory
  access violation error that occurred at <HH:MM:SS>. <Hex memory address>
  invalid.` For missing or normally finished processes, display
  `Process <name> not found.` as specified.

### C. Instruction parsing and execution

- [ ] Parse the `screen -c <process_name> <process_memory_size> "<instructions>"`
  form, including quoted instruction text and semicolon separators.
- [ ] Enforce the required 1-50 instruction count; report `invalid command`
  when the count is outside that range and avoid creating a partial process.
- [ ] Implement parsing and execution for existing instructions plus:
  - [ ] `READ <variable> <hex-address>`: read a `uint16`; an uninitialized
        location reads as zero.
  - [ ] `WRITE <hex-address> <value>`: write a `uint16`, accepting the supported
        literal/variable value forms.
- [ ] Store process-local variables in the process's simulated symbol-table
  segment until the process finishes; clamp `uint16` values to `[0, 65535]`
  and ignore new declarations after the 32-variable limit.
- [ ] Validate memory addresses; an invalid address must cause the process
  memory-access-violation behavior rather than corrupting memory.

### D. Memory and process status commands

- [ ] Implement main-menu `process-smi`: show CPU utilization, memory usage
  and utilization, available memory, and the processes with their memory
  usage (see the example on PDF page 4).
- [ ] Implement main-menu `vmstat`: show active/inactive processes, total/used/
  free memory, idle/active/total CPU ticks, and cumulative pages paged in/out.
- [ ] Count CPU ticks across all cores: idle ticks when cores are idle, active
  ticks when they execute instructions, and total ticks for all cores. Define
  how busy-wait delay ticks are represented without labeling them as executed
  instructions.
- [ ] Ensure counters and process data are read consistently while scheduler
  threads are running.

## 3. Must be completed last: integrate, verify, and document

- [ ] Integrate all tracks through the agreed memory-manager and instruction
  interfaces; remove placeholder responses only when the corresponding feature
  is implemented.
- [ ] Verify `initialize` rejects missing or invalid MO2 configuration, and
  that the sample `config.txt` remains valid. Check the pre-initialization gate
  against the clarified command policy and verify all MO1 config ranges.
- [ ] Test memory boundaries, allocation failures, frame exhaustion,
  page-in/page-out, backing-store persistence, and cleanup after process
  completion.
- [ ] Test `READ`/`WRITE` initialized and uninitialized locations, invalid
  addresses, variable clamping, the 32-variable limit, symbol-table page faults,
  and memory-access-violation reporting.
- [ ] Test `screen -s`, `screen -c`, `screen -r`, generated processes,
  `process-smi`, and `vmstat`, including malformed and boundary inputs.
- [ ] Regression-test all MO1 scheduler, process-screen, help, report, and exit
  behavior.
- [ ] Update the README and help output to describe implemented behavior,
  configuration, and command syntax; remove placeholder wording.
- [ ] Run the build and automated/manual acceptance tests against the MO2
  requirements with varied configuration values and inputs.
- [ ] Prepare source submission with a `README.txt` containing group members,
  build/run instructions, and the main entry file, or submit the GitHub link
  as allowed by the PDF.
- [ ] Prepare the technical presentation covering command recognition, process
  and memory-address representation, scheduler implementation, demand paging,
  and backing-store operations.
- [ ] Record the required MP4 evidence for each quiz test case and check
  AnimoSpace for submission dates and any presentation requirements. The quiz
  changes configuration parameters without recompiling the CLI.
- [ ] Confirm the project group has at most four members, all from the same
  section, and follows the required MO1 grouping.

## Existing setup in this branch

- [x] Added MO2 memory configuration fields and sample values.
- [x] Added process/instruction memory data shapes and memory-manager method
      stubs.
- [x] Added command routes for memory-sized and custom-instruction process
      creation, plus `process-smi` and `vmstat` placeholders.
- [x] Added the backing-store placeholder file.
