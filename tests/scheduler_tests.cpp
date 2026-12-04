#include "scheduler.hpp"

#include <cassert>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace csopesy;

Instruction print() { Instruction x; x.op = Op::Print; return x; }
Instruction decl(const char* name, const char* val) { Instruction x; x.op = Op::Declare; x.a=name; x.b=val; return x; }
Instruction calc(Op op, const char* out, const char* lhs, const char* rhs) {
    Instruction x; x.op=op; x.a=out; x.b=lhs; x.c=rhs; return x;
}
Instruction sleepTicks(int ticks) { Instruction x; x.op=Op::Sleep; x.ticks=ticks; return x; }
Instruction loop(int reps, std::vector<Instruction> body) {
    Instruction x; x.op=Op::For; x.repeats=reps; x.body=std::move(body); return x;
}
Instruction writeMem(std::uint64_t address, const char* value) {
    Instruction x; x.op=Op::Write; x.address=address; x.b=value; return x;
}
Instruction readMem(const char* var, std::uint64_t address) {
    Instruction x; x.op=Op::Read; x.a=var; x.address=address; return x;
}

Config quietConfig() {
    Config cfg;
    cfg.numCpu = 1; cfg.algorithm = "fcfs";
    return cfg;
}

void writeFile(const char* path, const std::string& text) { std::ofstream f(path); f << text; }

void testConfig() {
    Config cfg; std::string error;
    // Small, tight-memory configuration used by these tests.
    writeFile("test-config.tmp", "num-cpu 4\nscheduler \"rr\"\nquantum-cycles 5\nbatch-process-freq 10\nmin-ins 30\nmax-ins 60\ndelays-per-exec 0\nmax-overall-mem 1024\nmem-per-frame 64\nmin-mem-per-proc 256\nmax-mem-per-proc 1024\n");
    assert(Config::load("test-config.tmp", cfg, error));
    assert(cfg.numCpu == 4 && cfg.algorithm == "rr" && cfg.minInstructions == 30);
    assert(cfg.maxOverallMem == 1024 && cfg.memPerFrame == 64);
    const std::string good =
        "num-cpu 2\nscheduler fcfs\nquantum-cycles 4294967296\nbatch-process-freq 1\nmin-ins 1\n"
        "max-ins 4294967296\ndelays-per-exec 0\nmax-overall-mem 65536\nmem-per-frame 64\n"
        "min-mem-per-proc 64\nmax-mem-per-proc 65536\n";
    writeFile("test-config.tmp", good);
    assert(Config::load("test-config.tmp", cfg, error));
    assert(cfg.quantumCycles == 4294967296ULL && cfg.maxMemPerProc == 65536);
    writeFile("test-config.tmp", "num-cpu 0\n");
    assert(!Config::load("test-config.tmp", cfg, error));
    std::string bad = good; bad.replace(bad.find("mem-per-frame 64"), 16, "mem-per-frame 100");
    writeFile("test-config.tmp", bad);
    assert(!Config::load("test-config.tmp", cfg, error) && error.find("power of 2") != std::string::npos);
    bad = good; bad.erase(bad.find("max-overall-mem"), std::string("max-overall-mem 65536\n").size());
    writeFile("test-config.tmp", bad);
    assert(!Config::load("test-config.tmp", cfg, error) && error.find("max-overall-mem") != std::string::npos);
    std::remove("test-config.tmp");
}

void testMemorySizeValidation() {
    std::uint32_t m = 0;
    assert(parseMemorySize("64", m) && m == 64);
    assert(parseMemorySize("65536", m) && m == 65536);
    assert(!parseMemorySize("32", m));
    assert(!parseMemorySize("100", m));
    assert(!parseMemorySize("131072", m));
    assert(!parseMemorySize("abc", m));
    Scheduler scheduler(quietConfig());
    scheduler.setBackingStorePath("");
    std::string error;
    assert(!scheduler.createProcess("p", 100, error) && error == "invalid memory allocation");
}

void testNestedLoopAndArithmetic() {
    Scheduler scheduler(quietConfig());
    scheduler.setBackingStorePath("");
    Instruction echo; echo.op=Op::Print; echo.printParts = {{false, "Value from x: "}, {true, "x"}};
    const auto nested = loop(2, {loop(3, {calc(Op::Add,"x","x","1")})});
    scheduler.createProgramForTest("math", {
        decl("x", "65535"), calc(Op::Add, "x", "x", "5"),
        calc(Op::Subtract, "x", "0", "9"), nested,
        calc(Op::Add, "result", "undeclared", "5"), echo, print()
    });
    scheduler.advanceForTest(30);
    ProcessSnapshot snap;
    assert(scheduler.getProcess("math", snap));
    assert(snap.status == Status::Finished);
    assert(snap.totalInstructions == 12); // DECLARE + ADD + SUB + six loop additions + ADD + PRINT + PRINT
    assert(snap.currentInstruction == 12);
    assert(snap.variables.at("x") == 6); // 0 clamped, then +6
    assert(snap.variables.at("undeclared") == 0);
    assert(snap.variables.at("result") == 5);
    assert(snap.logs.size() == 2);
    assert(snap.logs.front().find("Value from x: 6") != std::string::npos);
    assert(snap.logs.back().find("Hello world from math!") != std::string::npos);
}

void testSpecExampleScreenC() {
    Scheduler scheduler(quietConfig());
    scheduler.setBackingStorePath("");
    std::string error;
    const std::string program =
        "DECLARE varA 10; DECLARE varB 5; ADD varA varA varB; WRITE 0x500 varA; "
        "READ varC 0x500; PRINT(\"Result: \" + varC)";
    assert(scheduler.createUserProcess("process2", 4096, program, error));
    scheduler.advanceForTest(10);
    ProcessSnapshot snap;
    assert(scheduler.getProcess("process2", snap) && snap.status == Status::Finished);
    assert(snap.logs.size() == 1 && snap.logs[0].find("\"Result: 15\"") != std::string::npos);
    assert(snap.variables.at("varC") == 15);
    assert(snap.pageFaults >= 2); // symbol-table page + page holding 0x500
}

void testAccessViolation() {
    Scheduler scheduler(quietConfig());
    scheduler.setBackingStorePath("");
    std::string error;
    assert(scheduler.createUserProcess("faulty", 256,
        "DECLARE varA 10; WRITE 0x500 varA; PRINT(\"never\")", error));
    assert(scheduler.createUserProcess("edge", 64, "READ x 0x3F", error)); // 0x3F+1 is outside 64 bytes
    assert(scheduler.createUserProcess("ok", 64, "WRITE 0x3E 7; READ y 0x3E", error));
    scheduler.advanceForTest(20);
    ProcessSnapshot a, b, c;
    assert(scheduler.getProcess("faulty", a) && a.status == Status::Crashed);
    assert(a.violationAddress == 0x500 && a.logs.empty());
    const auto message = violationMessage(a);
    assert(message.find("Process faulty shut down due to memory access violation error that occurred at") == 0);
    assert(message.find("0x500 invalid.") != std::string::npos);
    assert(scheduler.getProcess("edge", b) && b.status == Status::Crashed && b.violationAddress == 0x3F);
    assert(scheduler.getProcess("ok", c) && c.status == Status::Finished && c.variables.at("y") == 7);
    assert(scheduler.snapshot().memory.usedFrames == 0); // crashed/finished processes free their frames
}

void testUninitializedReadAndSymbolTableLimit() {
    Scheduler scheduler(quietConfig());
    scheduler.setBackingStorePath("");
    std::vector<Instruction> program = {readMem("fresh", 0x200)};
    for (int i = 0; i < 40; ++i) {
        const std::string name = "v" + std::to_string(i);
        Instruction d; d.op = Op::Declare; d.a = name; d.b = "1"; program.push_back(d);
    }
    scheduler.createProgramForTest("table", program, 1024);
    scheduler.advanceForTest(60);
    ProcessSnapshot snap;
    assert(scheduler.getProcess("table", snap) && snap.status == Status::Finished);
    assert(snap.variables.at("fresh") == 0);
    assert(snap.variables.size() == 32);           // 64-byte symbol table, 2 bytes each
    assert(snap.variables.count("v30") && !snap.variables.count("v31")); // later declarations ignored
}

void testDemandPagingWithEviction() {
    // Two 128-byte processes (2 pages each) share 2 physical frames and alternate every
    // tick, so their 4 pages cannot all be resident and pages must be evicted and reloaded.
    Config cfg = quietConfig();
    cfg.algorithm = "rr"; cfg.quantumCycles = 1;
    cfg.maxOverallMem = 128; cfg.memPerFrame = 64; // only 2 physical frames
    Scheduler scheduler(cfg);
    scheduler.setBackingStorePath("test-backing-store.tmp");
    for (int n = 0; n < 2; ++n) {
        std::vector<Instruction> program;
        const std::string first = std::to_string(100 + 100 * n), second = std::to_string(101 + 100 * n);
        program.push_back(writeMem(0x40, first.c_str()));
        program.push_back(writeMem(0x60, second.c_str()));
        program.push_back(readMem("a", 0x40));   // touches page 1, then page 0 (symbol table)
        program.push_back(readMem("b", 0x60));
        scheduler.createProgramForTest(n == 0 ? "pager1" : "pager2", program, 128);
    }
    scheduler.advanceForTest(6);
    auto mid = scheduler.snapshot();
    assert(mid.memory.usedFrames == 2 && mid.memory.pagedOut > 0 && mid.memory.backingStorePages > 0);
    scheduler.advanceForTest(20);
    ProcessSnapshot one, two;
    assert(scheduler.getProcess("pager1", one) && one.status == Status::Finished);
    assert(scheduler.getProcess("pager2", two) && two.status == Status::Finished);
    assert(one.variables.at("a") == 100 && one.variables.at("b") == 101); // survived eviction
    assert(two.variables.at("a") == 200 && two.variables.at("b") == 201);
    const auto stats = scheduler.snapshot().memory;
    assert(stats.pagedIn > 4 && stats.pagedOut > 2 && stats.usedFrames == 0 && stats.backingStorePages == 0);
    std::ifstream file("test-backing-store.tmp");
    assert(file.good());
    file.close();
    std::remove("test-backing-store.tmp");
}

void testSingleFrameStillCompletes() {
    // One physical frame shared by two 64-byte processes: every switch swaps the frame.
    Config cfg = quietConfig();
    cfg.algorithm = "rr"; cfg.quantumCycles = 1;
    cfg.maxOverallMem = 64; cfg.memPerFrame = 64;
    Scheduler scheduler(cfg);
    scheduler.setBackingStorePath("");
    std::string error;
    assert(scheduler.createUserProcess("tiny1", 64, "DECLARE a 9; ADD c a a; PRINT(\"c=\" + c)", error));
    assert(scheduler.createUserProcess("tiny2", 64, "DECLARE a 4; ADD c a a; PRINT(\"c=\" + c)", error));
    scheduler.advanceForTest(20);
    ProcessSnapshot one, two;
    assert(scheduler.getProcess("tiny1", one) && one.status == Status::Finished);
    assert(scheduler.getProcess("tiny2", two) && two.status == Status::Finished);
    assert(one.logs.back().find("c=18") != std::string::npos);
    assert(two.logs.back().find("c=8") != std::string::npos);
    assert(scheduler.snapshot().memory.pagedOut > 0);
}

void testTooLargeProcessNeverRuns() {
    // A process larger than all of physical memory is never scheduled: 0% CPU, no progress.
    Config cfg = quietConfig();
    cfg.maxOverallMem = 256; cfg.memPerFrame = 64;
    Scheduler scheduler(cfg);
    scheduler.setBackingStorePath("");
    std::string error;
    assert(scheduler.createUserProcess("toobig", 512, "PRINT()", error));
    assert(scheduler.createUserProcess("fits", 256, "PRINT()", error));
    scheduler.advanceForTest(10);
    ProcessSnapshot big, fits;
    assert(scheduler.getProcess("toobig", big) && big.status == Status::Ready && big.currentInstruction == 0);
    assert(scheduler.getProcess("fits", fits) && fits.status == Status::Finished);
    assert(scheduler.snapshot().coresUsed == 0);
}

void testParser() {
    std::vector<Instruction> program;
    std::string error;
    assert(parseProgram("DECLARE(x, 5); FOR([ADD x x 1; PRINT(\"x=\" + x)], 3); SLEEP 2;", program, error));
    assert(program.size() == 3 && program[1].op == Op::For && program[1].repeats == 3 && program[1].body.size() == 2);
    assert(parseProgram("WRITE 0x1000 42; READ my_var 0x1000", program, error));
    assert(program[0].address == 0x1000 && program[1].a == "my_var");
    assert(!parseProgram("JUMP 0x10", program, error));
    assert(!parseProgram("WRITE zz 1", program, error));
    assert(!parseProgram("PRINT(\"unterminated)", program, error));
    Scheduler scheduler(quietConfig());
    scheduler.setBackingStorePath("");
    std::string many;
    for (int i = 0; i < 51; ++i) many += "PRINT();";
    assert(!scheduler.createUserProcess("many", 256, many, error) && error.find("invalid command") == 0);
    assert(scheduler.createUserProcess("fifty", 256, many.substr(8), error));
}

void testSleepFreesCore() {
    Scheduler scheduler(quietConfig());
    scheduler.setBackingStorePath("");
    scheduler.createProgramForTest("sleeper", {sleepTicks(4), print()});
    scheduler.createProgramForTest("next", {print(), print()});
    scheduler.advanceForTest(1);
    ProcessSnapshot a,b;
    assert(scheduler.getProcess("sleeper", a) && a.status == Status::Sleeping);
    // The freed core is handed to the next READY process in the same tick.
    assert(scheduler.snapshot().coresUsed == 1);
    assert(scheduler.getProcess("next", b) && b.status == Status::Running);
    scheduler.advanceForTest(2);
    assert(scheduler.getProcess("next", b) && b.status == Status::Finished);
    scheduler.advanceForTest(5);
    assert(scheduler.getProcess("sleeper", a) && a.status == Status::Finished);
}

void testRoundRobinPreemption() {
    Config cfg = quietConfig(); cfg.algorithm = "rr"; cfg.quantumCycles = 1;
    Scheduler scheduler(cfg);
    scheduler.setBackingStorePath("");
    scheduler.createProgramForTest("first", {print(), print(), print()});
    scheduler.createProgramForTest("second", {print(), print(), print()});
    scheduler.advanceForTest(2);
    ProcessSnapshot a,b;
    assert(scheduler.getProcess("first", a) && a.currentInstruction == 1);
    assert(scheduler.getProcess("second", b) && b.currentInstruction == 1);
    scheduler.advanceForTest(10);
    assert(scheduler.getProcess("first", a) && a.status == Status::Finished);
    assert(scheduler.getProcess("second", b) && b.status == Status::Finished);
}

void testDelayAndParallelCores() {
    Config cfg = quietConfig(); cfg.numCpu = 2; cfg.delaysPerExec = 2;
    Scheduler scheduler(cfg);
    scheduler.setBackingStorePath("");
    scheduler.createProgramForTest("alpha", {print(), print()});
    scheduler.createProgramForTest("beta", {print(), print()});
    scheduler.advanceForTest(1);
    assert(scheduler.snapshot().coresUsed == 2);
    scheduler.advanceForTest(2);
    ProcessSnapshot a;
    assert(scheduler.getProcess("alpha", a) && a.currentInstruction == 1);
    scheduler.advanceForTest(1);
    assert(scheduler.getProcess("alpha", a) && a.status == Status::Finished);
    const auto snap = scheduler.snapshot();
    assert(snap.totalCoreTicks == 8 && snap.activeCoreTicks == 8);
}

void testGeneratorStop() {
    Config cfg; cfg.numCpu = 2; cfg.algorithm = "rr"; cfg.quantumCycles=2;
    cfg.batchFrequency = 3; cfg.minInstructions=4; cfg.maxInstructions=4;
    cfg.minMemPerProc = 128; cfg.maxMemPerProc = 512;
    Scheduler scheduler(cfg);
    scheduler.setBackingStorePath("");
    scheduler.startGenerator();
    scheduler.advanceForTest(10);
    auto snap = scheduler.snapshot();
    assert(snap.processes.size() == 3);
    assert(snap.processes[0].name == "p1" && snap.processes[2].name == "p3");
    for (const auto& p : snap.processes) assert(p.memorySize >= 128 && p.memorySize <= 512 && isValidMemorySize(p.memorySize));
    scheduler.stopGenerator();
    scheduler.advanceForTest(40);
    assert(scheduler.snapshot().processes.size() == 3);
    const auto report = systemReport(scheduler.snapshot());
    assert(report.find("Finished processes:") != std::string::npos);
    assert(report.find("CPU utilization:") != std::string::npos);
    assert(vmstatReport(scheduler.snapshot()).find("num paged in") != std::string::npos);
    assert(processSmiReport(scheduler.snapshot()).find("PROCESS-SMI") != std::string::npos);
}

void testRandomInstructionBudget() {
    Config cfg; cfg.numCpu=4; cfg.minInstructions=35; cfg.maxInstructions=45;
    cfg.maxOverallMem = 1024; cfg.memPerFrame = 64; // heavy paging with 100 processes
    Scheduler scheduler(cfg);
    scheduler.setBackingStorePath("");
    for (int i=0; i<100; ++i) {
        std::string err;
        assert(scheduler.createProcess("process_"+std::to_string(i), 256u << (i % 3), err));
    }
    for (const auto& p : scheduler.snapshot().processes)
        assert(p.totalInstructions >= 35 && p.totalInstructions <= 45);
    scheduler.advanceForTest(4000);
    for (const auto& p : scheduler.snapshot().processes) {
        assert(p.status == Status::Finished); // generated addresses are always valid
        assert(p.currentInstruction == p.totalInstructions);
    }
    const auto stats = scheduler.snapshot().memory;
    assert(stats.pagedOut > 0 && stats.usedFrames == 0);
}

void testHugeInstructionCountIsLazy() {
    Config cfg = quietConfig(); cfg.minInstructions = cfg.maxInstructions = 4294967296ULL;
    cfg.maxOverallMem = 65536;
    Scheduler scheduler(cfg);
    scheduler.setBackingStorePath("");
    std::string err;
    assert(scheduler.createProcess("huge", 65536, err)); // must not pre-generate 2^32 instructions
    scheduler.advanceForTest(100);
    ProcessSnapshot snap;
    assert(scheduler.getProcess("huge", snap) && snap.totalInstructions == 4294967296ULL);
    assert(snap.currentInstruction > 0 && snap.status != Status::Crashed);
}

int main() {
    testConfig();
    testMemorySizeValidation();
    testNestedLoopAndArithmetic();
    testSpecExampleScreenC();
    testAccessViolation();
    testUninitializedReadAndSymbolTableLimit();
    testDemandPagingWithEviction();
    testSingleFrameStillCompletes();
    testTooLargeProcessNeverRuns();
    testParser();
    testSleepFreesCore();
    testRoundRobinPreemption();
    testDelayAndParallelCores();
    testGeneratorStop();
    testRandomInstructionBudget();
    testHugeInstructionCountIsLazy();
    std::cout << "PASS: config, memory sizes, uint16 arithmetic, screen -c parser, READ/WRITE, "
                 "access violation, symbol table limit, demand paging + backing store, FCFS, RR, "
                 "SLEEP, delays, multi-core, batch generation, reports.\n";
}
