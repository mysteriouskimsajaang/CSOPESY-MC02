# CSOPESY MO2 — Black-box demonstration checklist

**Before every test:** put the test's values in `config.txt` before launching. The program is compiled once; only `config.txt` changes between tests.

| # | Test | What to type / observe | Expected result |
|---|------|------------------------|-----------------|
| 1 | Initialization gate | `vmstat` before `initialize` | Requests `initialize` first |
| 2 | Initialize | `initialize` | Shows cores, policy, memory size, frame size and frame count |
| 3 | Config errors | Remove `mem-per-frame` or set it to `100` | Clear error, emulator keeps running |
| 4 | Memory size check | `screen -s a 100`, `screen -s a 32`, `screen -s a 131072` | `invalid memory allocation` |
| 5 | Manual creation | `screen -s alpha 1024` then `process-smi` | Attached; memory, pages and page faults shown |
| 6 | User program | With `max-overall-mem` of at least 4096: `screen -c process2 4096 "DECLARE varA 10; DECLARE varB 5; ADD varA varA varB; WRITE 0x500 varA; READ varC 0x500; PRINT(\"Result: \" + varC)"` then `process-smi` | Log line `"Result: 15"`, then `Finished!` |
| 7 | Access violation | Same program with memory `256` | Process crashes (0x500 ≥ 256) |
| 8 | screen -r on crash | `screen -r process2` (from #7) | `Process process2 shut down due to memory access violation error that occurred at HH:MM:SS. 0x500 invalid.` |
| 9 | Instruction count | `screen -c x 256 ""` or 51 instructions | `invalid command` |
| 10 | Uninitialized read | `screen -c r 256 "READ v 0x80; PRINT(\"v=\" + v)"` | `v=0` |
| 11 | Symbol table limit | 33+ DECLAREs in one process | Only 32 variables kept; extra declarations ignored |
| 12 | process-smi (main menu) | `scheduler-start`, wait, `process-smi` | CPU-Util, Memory Usage X/Y, Memory Util %, processes holding memory |
| 13 | vmstat | `vmstat` (repeat a few times) | total/used/free memory, idle/active/total CPU ticks, paged in/out increasing |
| 14 | Paging / backing store | Use a small `max-overall-mem` (for example 1024 with 64-byte frames); open `csopesy-backing-store.txt` while running | Paged-out pages listed; `num paged out` > 0 |
| 15 | MO1 features | `screen -ls`, `scheduler-stop`, `report-util`, `screen -r` finished process | Same as MO1 (`Process <name> not found.` for finished) |
| 16 | FCFS / RR | Switch `scheduler`, restart | Same scheduling behavior as MO1, now with paging |

## Fast interactive demonstration

1. Set a small `max-overall-mem` in `config.txt` (for example 4096 with `mem-per-frame 64`), so paging is visible. A process larger than `max-overall-mem` never runs.
2. Run `./csopesy` (`csopesy.exe` on Windows) and type `initialize`.
3. Run test #6, then `exit`; run test #7, `exit`, then `screen -r process2` (test #8).
4. `scheduler-start`, wait a few seconds, `process-smi`, `vmstat`.
5. Open `csopesy-backing-store.txt` in an editor to show the evicted pages.
6. `scheduler-stop`, `screen -ls`, `report-util`, `exit`.

## Automated test commands

```bash
g++ -std=c++17 -O2 -Wall -Wextra -pthread tests/scheduler_tests.cpp src/scheduler.cpp src/memory.cpp -Isrc -o scheduler_tests
./scheduler_tests
python3 tests/cli_smoke_test.py
```

## Evidence and submission

The MP4 evidence must come from the actual quiz cases: show `config.txt`, the typed commands, the real output and, when relevant, `csopesy-backing-store.txt` and `csopesy-log.txt`. A passing automated test does not count as evidence for a quiz item.
