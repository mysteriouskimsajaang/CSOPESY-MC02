"""End-to-end CLI smoke test for MO2 (Python standard library only)."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
EXECUTABLE = ROOT / ("csopesy.exe" if os.name == "nt" else "csopesy")
if not EXECUTABLE.is_file():
    raise SystemExit("Build the C++ executable before running this test.")

SPEC_PROGRAM = ('"DECLARE varA 10; DECLARE varB 5; ADD varA varA varB; WRITE 0x500 varA; '
                'READ varC 0x500; PRINT(\\"Result: \\" + varC)"')

with tempfile.TemporaryDirectory() as tmp:
    folder = Path(tmp)
    (folder / "config.txt").write_text(
        'num-cpu 4\nscheduler "rr"\nquantum-cycles 5\nbatch-process-freq 10\nmin-ins 30\nmax-ins 60\n'
        'delays-per-exec 0\nmax-overall-mem 4096\nmem-per-frame 64\nmin-mem-per-proc 256\nmax-mem-per-proc 1024\n',
        encoding="utf-8")
    child = subprocess.Popen([str(EXECUTABLE)], cwd=folder, stdin=subprocess.PIPE,
                             stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                             text=True, encoding="utf-8", errors="replace")
    assert child.stdin is not None

    def command(text: str, sleep: float = 0.05):
        child.stdin.write(text + "\n")
        child.stdin.flush()
        time.sleep(sleep)

    command("screen -ls")                                  # initialization gate
    command("initialize")
    command("screen -s demo 256", 0.3)                     # random program, attached
    command("process-smi")
    command("exit")
    command("screen -c good 4096 " + SPEC_PROGRAM, 0.4)    # spec example, valid memory
    command("process-smi")
    command("exit")
    command("screen -c faulty 256 " + SPEC_PROGRAM, 0.4)   # 0x500 is outside 256 bytes
    command("exit")
    command("screen -r faulty")
    command("screen -s bad 100")                           # not a power of two
    command('screen -c empty 256 ""')                      # 0 instructions
    command("scheduler-start", 1.5)
    command("process-smi")
    command("vmstat")
    command("scheduler-stop", 0.5)
    command("screen -ls")
    command("report-util")
    command("exit")
    output, errors = child.communicate(timeout=15)
    assert child.returncode == 0, errors
    assert "Please enter 'initialize' first" in output
    assert "Initialized 4 CPU" in output
    assert "Process name: demo" in output
    assert '"Result: 15"' in output
    assert "Process faulty shut down due to memory access violation error that occurred at" in output
    assert "0x500 invalid." in output
    assert "invalid memory allocation" in output
    assert "invalid command" in output
    assert "PROCESS-SMI V01.00" in output and "Memory Util:" in output
    for label in ("total memory", "used memory", "free memory", "idle cpu ticks",
                  "active cpu ticks", "total cpu ticks", "num paged in", "num paged out"):
        assert label in output, label
    assert "Report generated at csopesy-log.txt" in output
    saved = (folder / "csopesy-log.txt").read_text(encoding="utf-8")
    assert "Finished processes:" in saved and "CPU utilization:" in saved
    backing = (folder / "csopesy-backing-store.txt").read_text(encoding="utf-8")
    assert backing.startswith("CSOPESY BACKING STORE")

    # Human-readable, color-free transcript showing real terminal output.
    without_ansi = output.replace("\033[2J\033[H", "")
    (ROOT / "DEMO_TRANSCRIPT.txt").write_text(
        without_ansi + "\n--- REPORT FILE (csopesy-log.txt) ---\n" + saved +
        "\n--- BACKING STORE (csopesy-backing-store.txt, first 40 lines) ---\n" +
        "\n".join(backing.splitlines()[:40]) + "\n", encoding="utf-8")
    print("PASS: init gate, screen -s/-c/-r, READ/WRITE, access violation, process-smi, vmstat, "
          "backing store, report file, clean exit")
