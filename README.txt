CSOPESY MAJOR OUTPUT 2 — MULTITASKING OS (SCHEDULER + MEMORY MANAGER)
=====================================================================

Prepared for: CSOPESY MO2 Multitasking OS assignment
Group 6 — Section: CSOPESY S03
Group members: Bowen Li, John Albert Teoxon, Kane Joshua Ibañez,
Matthew Drew Fabregas

Main entry-point file: src/main.cpp (int main)
Implementation: C++17, standard library only, std::thread + std::mutex.
Requires: g++ (or another C++17 compiler) and a terminal.

MO2 builds directly on our MO1 process scheduler: the CLI, FCFS/RR scheduler,
20 ms virtual CPU tick, process screens and report-util are unchanged, and a
demand-paging memory manager has been added underneath.

WHAT IS PROVIDED
----------------
  src/main.cpp           Command-line interface and command parser
  src/scheduler.hpp/.cpp Processes, instructions, scheduler, screen -c parser, reports
  src/memory.hpp/.cpp    Demand-paging memory manager and backing store (NEW in MO2)
  src/compat.hpp         Thread/mutex portability (falls back to Win32 API on old MinGW)
  config.txt             Default configuration (MO1 + MO2 parameters)
  CMakeLists.txt         Optional cross-platform CMake build
  build.sh / build.bat   Linux-macOS / Windows (MinGW g++) build scripts
  tests/scheduler_tests.cpp  Automated unit tests (no external framework)
  tests/cli_smoke_test.py    End-to-end CLI test (writes DEMO_TRANSCRIPT.txt)
  TEST_PLAN.md           Checklist of test cases
  scripts/build_presentation.js  Generates the technical report slides (pptxgenjs);
                         uses the screenshots in report_images/
  The technical report (PPT) is submitted separately.

BUILDING AND RUNNING
--------------------
Linux / WSL / macOS:
  chmod +x build.sh
  ./build.sh
  ./csopesy

Windows (MinGW-w64 g++ on PATH, in the project folder):
  build.bat
  csopesy.exe

Direct command on old MinGW (no pthread library):
  g++ -std=c++17 -O2 -static src\main.cpp src\scheduler.cpp src\memory.cpp -o csopesy.exe

Direct command (Linux/macOS/WSL):
  g++ -std=c++17 -O2 -Wall -Wextra -pthread src/main.cpp src/scheduler.cpp src/memory.cpp -o csopesy

CMake (optional):
  cmake -S . -B build
  cmake --build build
  ctest --test-dir build --output-on-failure

Run the program from the folder that contains config.txt. Configuration can be
changed between runs without recompiling.

CONFIG.TXT (SPACE-SEPARATED, ALL KEYS REQUIRED)
-----------------------------------------------
  num-cpu 4                 [1, 128]
  scheduler "rr"            "fcfs" or "rr" (quotes optional)
  quantum-cycles 5          [1, 2^32] (0 is also accepted when scheduler is fcfs)
  batch-process-freq 1      [1, 2^32]
  min-ins 1000              [1, 2^32]
  max-ins 2000              [1, 2^32]
  delays-per-exec 0         [0, 2^32] (delay-per-exec is accepted as the same key)
  max-overall-mem 16384     power of 2 in [2, 65536]   total physical memory
  mem-per-frame 64          power of 2 in [2, 65536]   frame size = page size
  min-mem-per-proc 4096     power of 2 in [2, 65536]   for scheduler-start processes
  max-mem-per-proc 4096     power of 2 in [2, 65536]

Number of frames = max-overall-mem / mem-per-frame.
Extra checks: min-ins <= max-ins, mem-per-frame <= max-overall-mem,
min-mem-per-proc <= max-mem-per-proc. Lines may contain # comments.
Wrong keys, missing keys, or invalid values produce clear 'initialize' errors.

COMMANDS
--------
Main menu (before initialize, only initialize and exit are accepted):
  initialize                          Load config.txt and start the virtual CPU.
  screen -s <name> <mem>              Create a process with a random program and attach.
  screen -c <name> [mem] "<instr>"    Create a process with 1-50 ';'-separated
                                      user instructions and attach. If <mem> is left
                                      out, the process gets 65536 bytes.
                                      (65536 only runs when max-overall-mem is 65536;
                                      otherwise give a <mem> that fits.)
  screen -r <name>                    Reattach to a live process, or print the final
                                      logs of a finished one.
  screen -ls                          CPU utilization, memory used, all processes.
  scheduler-start                     Generate p1, p2, ... every batch-process-freq ticks
                                      (alias: scheduler-test).
  scheduler-stop                      Stop the generator; existing processes continue.
  process-smi                         Summary: CPU-Util, memory usage/util, pages paged
                                      in/out, and memory held by each process (like
                                      nvidia-smi).
  vmstat                              Detailed: total/used/free memory, frames, active/
                                      inactive processes, idle/active/total CPU ticks,
                                      pages paged in / paged out.
  report-util                         Write the screen -ls report to csopesy-log.txt.
  exit                                Quit.

<mem> typed in screen -s / screen -c must be a power of 2 in [64, 65536] bytes
(config.txt memory values may be as small as 2), otherwise the console prints
"invalid memory allocation". screen -c with 0 or more than 50 instructions, or
with an instruction it cannot parse, prints "invalid command".

Inside a process screen:
  process-smi                         Name, PID, status, memory/page info, PRINT logs,
                                      progress (MO1 behavior).
  exit                                Detach (the process keeps running).

screen -r results:
  live process                        -> attaches
  finished                            -> prints its final report and logs (not attached)
  unknown                             -> Process <name> not found.
  crashed (access violation)          -> Process <name> shut down due to memory access
                                         violation error that occurred at HH:MM:SS.
                                         0x500 invalid.

INSTRUCTIONS (screen -c, case-insensitive)
-----------------------------------------
  DECLARE var value                   value = number or variable
  ADD target op1 op2                  uint16, clamped to [0, 65535]
  SUBTRACT target op1 op2             uint16, clamped to [0, 65535]
  READ var 0xADDR                     load uint16 from memory (0 if never written)
  WRITE 0xADDR value                  store uint16 to memory
  PRINT("text" + var + ...)           PRINT() prints "Hello world from <name>!"
  SLEEP ticks                         0-255 CPU ticks, releases the core
  FOR([instr; instr; ...], repeats)   nested loops allowed
Parenthesized/comma forms are also accepted, e.g. DECLARE(x, 5).
Example (from the spec):
  screen -c process2 256 "DECLARE varA 10; DECLARE varB 5; ADD varA varA varB; WRITE 0x500 varA; READ varC 0x500; PRINT(\"Result: \" + varC)"
  With 256 bytes, 0x500 is outside the process -> access violation.
  With 4096 bytes the process prints "Result: 15".

MEMORY MODEL (IMPLEMENTATION NOTES)
-----------------------------------
Physical memory: one pre-allocated byte array of max-overall-mem bytes, split
into frames of mem-per-frame bytes, shared by all processes.

Process address space: each process owns emulated addresses 0 .. M-1 (M = its
memory size). It has P = ceil(M / mem-per-frame) pages; a per-process page
table maps page -> frame (-1 = not resident).
  0x00 - 0x3F   Symbol-table segment (64 bytes). Variable i is the uint16 at
                address 2*i, little-endian. Max 32 variables; further
                declarations are ignored. A process whose pages total less
                than 64 bytes keeps as many variables as fit in its pages.
  0x40 - M-1    Free for READ/WRITE.
A uint16 at address A uses bytes A and A+1. If A+1 >= M the access is a
memory access violation: the process is shut down immediately, its memory is
freed, and the time and address are kept for screen -r / screen -ls.

Demand paging: no frame is given to a process when it is created. Every byte
access (variables and READ/WRITE) goes through the memory manager. If the page
is not resident a page fault occurs: the page is loaded into a free frame
(from the backing store if it was evicted earlier, otherwise zero-filled). If
no frame is free, the victim is chosen by FIFO (frame resident the longest)
and written to the backing store (page-out). Frames that belong to another
process that is executing on a CPU core at that moment are never chosen as
victims; if every frame is held that way, the faulting process leaves its core
and waits at the head of the ready queue until a frame can be obtained (so with
a single frame only one process runs at a time). The fault is serviced and the
instruction then completes in the same tick, so an instruction never runs
without its pages. A process whose memory size is larger than max-overall-mem
can never be fully backed by physical memory, so it is never given a CPU: it
stays READY, and if every process is like that the system shows 0% CPU
utilization and makes no progress. Because faults are handled per access, processes keep
working even with a single physical frame. Paging only happens while the
process runs on a CPU core. Finished or crashed processes release all frames
and backing-store pages.

Backing store: csopesy-backing-store.txt in the working folder. It lists every
paged-out page (owner, PID, page number, address range, hex dump of non-zero
rows) plus page-in/page-out counters. The program keeps the pages in memory as
well and rewrites the file whenever it changes (at most every 5 ticks), so the
file can be opened at any time.

Statistics: used memory = frames in use x frame size; CPU ticks are counted per
core (total = ticks x num-cpu, active = core-ticks with a process on the core,
including delays-per-exec busy-waiting, idle = total - active).

Scheduling (unchanged from MO1): FCFS keeps the core until finish/sleep; RR
preempts after quantum-cycles ticks; SLEEP(X) releases the core for X ticks;
delays-per-exec busy-waits on the core between instructions.

Scale: scheduler-start programs are generated lazily (one top-level item at a
time) and FOR loops run in place with a small stack, so even min/max-ins of
2^32 use almost no host memory. Hundreds of live processes run at a few MB.

TESTING
-------
  g++ -std=c++17 -O2 -Wall -Wextra -pthread tests/scheduler_tests.cpp src/scheduler.cpp src/memory.cpp -Isrc -o scheduler_tests
  ./scheduler_tests
  python3 tests/cli_smoke_test.py   (after building csopesy)

Tests cover config validation (incl. memory keys and 2^32 limits), memory
size validation, the spec's screen -c example, access violations (including
the last-byte edge case), uninitialized READ = 0, the 32-variable symbol-table
limit, eviction with 2 frames and with 1 frame, backing-store writing, parser
errors and the 50-instruction limit, FCFS, RR, SLEEP, delays, multi-core,
generator, reports and lazy huge programs.
