#pragma once

#include "compat.hpp"
#include "memory.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <memory>
#include <random>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace csopesy {

constexpr int kTickMilliseconds = 20;
constexpr std::uint32_t kSymbolTableBytes = 64;   // fixed symbol-table segment at 0x0..0x3F
constexpr std::size_t kMaxVariables = 32;         // 64 bytes / 2 bytes per uint16
constexpr std::size_t kMaxUserInstructions = 50;  // screen -c accepts 1..50 instructions
constexpr std::uint32_t kDefaultUserMemory = 65536; // screen -c without a size: full 64 KB address space
constexpr std::uint64_t kMaxConfigValue = 4294967296ULL; // 2^32

struct Config {
    // MO1 parameters.
    int numCpu = 4;
    std::string algorithm = "rr";
    std::uint64_t quantumCycles = 5;
    std::uint64_t batchFrequency = 1;
    std::uint64_t minInstructions = 1000;
    std::uint64_t maxInstructions = 2000;
    std::uint64_t delaysPerExec = 0;
    // MO2 memory parameters: powers of two within [2^6, 2^16].
    std::uint32_t maxOverallMem = 16384;
    std::uint32_t memPerFrame = 64;
    std::uint32_t minMemPerProc = 64;
    std::uint32_t maxMemPerProc = 1024;

    static bool load(const std::string& filename, Config& out, std::string& error);
};

// Crashed = shut down by a memory access violation.
enum class Status { Ready, Running, Sleeping, Finished, Crashed };
enum class Op { Print, Declare, Add, Subtract, Sleep, For, Read, Write };

struct Instruction {
    Op op = Op::Print;
    std::string a, b, c;          // variable names / operands (numeric literal or variable)
    std::uint64_t address = 0;    // READ/WRITE emulated address
    int ticks = 0;                // SLEEP
    int repeats = 0;              // FOR
    // PRINT pieces joined by '+'. first == true means "variable", otherwise literal text.
    // Empty means the default "Hello world from <name>!".
    std::vector<std::pair<bool, std::string>> printParts;
    std::vector<Instruction> body; // FOR
};

// Program cursor frame: FOR loops are executed in place with a small stack
// (max nesting depth 3), so a program never has to be expanded in host RAM.
struct ExecFrame {
    const std::vector<Instruction>* body = nullptr;
    std::size_t index = 0;
    int repeatsLeft = 1;
};

struct Process {
    std::string name;
    unsigned long long pid = 0;
    Status status = Status::Ready;
    std::uint32_t memorySize = 64;          // bytes of emulated virtual memory
    std::vector<Instruction> program;       // user-defined / test program
    std::vector<Instruction> lazyBlock;     // generated program: current top-level item
    bool generated = false;                 // scheduler-start programs are produced lazily
    std::uint64_t budgetLeft = 0;           // generated leaf instructions not yet produced
    std::vector<ExecFrame> stack;
    std::uint64_t pc = 0;                   // executed leaf instructions
    std::uint64_t totalInstructions = 0;
    int lastCore = -1;
    std::uint64_t sliceUsed = 0;
    std::uint64_t cooldown = 0;
    std::uint64_t wakeTick = 0;
    std::unordered_map<std::string, int> symbols;   // variable -> symbol-table slot
    std::vector<std::string> symbolOrder;           // declaration order (for display)
    std::vector<std::pair<std::string, std::uint16_t>> finalVariables; // captured at exit
    std::vector<std::int32_t> pageTable;            // page -> frame, -1 = not resident
    std::uint64_t pageFaults = 0;
    std::uint64_t violationAddress = 0;
    std::vector<std::string> logs;
    std::chrono::system_clock::time_point createdAt;
    std::chrono::system_clock::time_point finishedAt;
};

struct ProcessSnapshot {
    std::string name;
    unsigned long long pid = 0;
    Status status = Status::Ready;
    std::size_t currentInstruction = 0;
    std::size_t totalInstructions = 0;
    int lastCore = -1;
    std::uint64_t wakeTick = 0;
    std::uint32_t memorySize = 0;
    std::size_t pages = 0;
    std::size_t residentPages = 0;
    std::uint32_t residentBytes = 0;
    std::uint64_t pageFaults = 0;
    std::uint64_t violationAddress = 0;
    std::vector<std::string> logs;
    std::unordered_map<std::string, std::uint16_t> variables;
    std::chrono::system_clock::time_point createdAt;
    std::chrono::system_clock::time_point finishedAt;
};

struct SystemSnapshot {
    std::uint64_t tick = 0;
    int cpuCount = 0;
    int coresUsed = 0;
    bool generatorActive = false;
    std::uint64_t activeCoreTicks = 0;
    std::uint64_t totalCoreTicks = 0;
    MemoryStats memory;
    std::vector<ProcessSnapshot> processes;
};

class Scheduler {
public:
    explicit Scheduler(Config config);
    ~Scheduler();
    Scheduler(const Scheduler&) = delete;
    Scheduler& operator=(const Scheduler&) = delete;

    void start();
    void stop();
    // screen -s <name> <memory>: random program, like scheduler-start processes.
    bool createProcess(const std::string& name, std::uint32_t memory, std::string& error);
    // screen -c <name> <memory> "<instructions>"
    bool createUserProcess(const std::string& name, std::uint32_t memory,
                           const std::string& instructions, std::string& error);
    bool getProcess(const std::string& name, ProcessSnapshot& result) const;
    SystemSnapshot snapshot() const;
    void startGenerator();
    void stopGenerator();
    // Empty path disables the backing-store text file (used by unit tests).
    void setBackingStorePath(const std::string& path);
    // For automated testing without wall-clock delays; do not call while start() is active.
    void advanceForTest(int ticks);
    // Test-only creation of a deterministic instruction program.
    void createProgramForTest(const std::string& name, const std::vector<Instruction>& program,
                              std::uint32_t memory = 4096);

    const Config& config() const { return config_; }

private:
    using ProcessPtr = std::shared_ptr<Process>;
    void tickLocked();
    bool nameAvailableLocked(const std::string& name, std::string& error) const;
    ProcessPtr newProcessLocked(const std::string& name, std::uint32_t memory);
    void createGeneratedLocked(const std::string& name, std::uint32_t memory);
    std::uint32_t randomMemorySize();
    Instruction generateItem(const Process& process, std::uint64_t budget, int depth, std::uint64_t& cost);
    std::vector<Instruction> generateBlock(const Process& process, std::uint64_t budget, int depth);
    Instruction randomLeaf(const Process& process);
    const Instruction* nextInstruction(Process& process);
    static std::uint16_t clamp16(std::int64_t x);
    // Memory-backed variable access (symbol table lives at address 2 * slot).
    bool slotOf(Process& process, const std::string& name, bool create, int& slot, bool& created);
    std::uint16_t readVar(Process& process, const std::string& name);
    bool writeVar(Process& process, const std::string& name, std::uint16_t value);
    std::uint16_t valueOf(Process& process, const std::string& argument);
    std::uint16_t readWord(Process& process, std::uint64_t address);
    void writeWord(Process& process, std::uint64_t address, std::uint16_t value);
    void executeInstruction(Process& process);
    void finishProcess(Process& process, Status finalStatus);
    void assignCore(int core);
    void freeCore(int core);
    ProcessSnapshot copyProcess(const Process& p) const;
    void flushBackingStoreLocked();
    void backgroundLoop();

    Config config_;
    mutable Mutex mutex_;
    std::atomic<bool> running_{false};
    Thread worker_;
    std::mt19937_64 random_;
    std::uint64_t tick_ = 0;
    std::uint64_t activeCoreTicks_ = 0;
    unsigned long long nextPid_ = 1;
    unsigned long long nextGeneratedName_ = 1;
    bool generating_ = false;
    std::uint64_t nextGenerationTick_ = 0;
    std::unordered_map<std::string, ProcessPtr> byName_;
    std::vector<ProcessPtr> createdOrder_;
    std::deque<ProcessPtr> ready_;
    std::vector<ProcessPtr> sleeping_;
    std::vector<ProcessPtr> cores_;
    MemoryManager memory_;
    std::string backingStorePath_ = "csopesy-backing-store.txt";
    std::uint64_t lastFlushTick_ = 0;
};

// Parses a screen -c instruction string (already stripped of its outer quotes).
bool parseProgram(const std::string& text, std::vector<Instruction>& out, std::string& error);
bool isValidMemorySize(std::uint64_t bytes);
bool parseMemorySize(const std::string& text, std::uint32_t& bytes);
std::string hexAddress(std::uint64_t address);

std::string formatTime(std::chrono::system_clock::time_point when);
std::string formatClock(std::chrono::system_clock::time_point when); // HH:MM:SS
std::string statusText(Status status);
std::string violationMessage(const ProcessSnapshot& process);
std::string systemReport(const SystemSnapshot& snapshot);
std::string processReport(const ProcessSnapshot& process);
std::string processSmiReport(const SystemSnapshot& snapshot);
std::string vmstatReport(const SystemSnapshot& snapshot);

} // namespace csopesy
