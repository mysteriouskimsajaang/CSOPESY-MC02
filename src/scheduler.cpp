#include "scheduler.hpp"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

namespace csopesy {
namespace {
std::string trim(std::string value) {
    const auto begin = value.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) return "";
    const auto end = value.find_last_not_of(" \t\r\n");
    return value.substr(begin, end - begin + 1);
}

std::uint64_t uniform(std::mt19937_64& gen, std::uint64_t minVal, std::uint64_t maxVal) {
    return std::uniform_int_distribution<std::uint64_t>(minVal, maxVal)(gen);
}

bool numeric(const std::string& value) {
    if (value.empty()) return false;
    return std::all_of(value.begin(), value.end(), [](unsigned char c) { return std::isdigit(c); });
}

bool identifier(const std::string& value) {
    if (value.empty() || !(std::isalpha(static_cast<unsigned char>(value[0])) || value[0] == '_')) return false;
    return std::all_of(value.begin(), value.end(), [](unsigned char c) { return std::isalnum(c) || c == '_'; });
}

std::string upper(std::string value) {
    for (auto& ch : value) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    return value;
}

// Numeric literal -> clamped uint16 without risking std::stoll overflow.
std::uint16_t literal16(const std::string& digits) {
    const auto first = digits.find_first_not_of('0');
    if (first == std::string::npos) return 0;
    if (digits.size() - first > 5) return 65535;
    return static_cast<std::uint16_t>(std::min<long long>(std::stoll(digits.substr(first)), 65535));
}

std::uint64_t countLeaves(const std::vector<Instruction>& program) {
    std::uint64_t total = 0;
    for (const auto& inst : program) {
        if (inst.op != Op::For) { ++total; continue; }
        const std::uint64_t body = countLeaves(inst.body);
        const std::uint64_t reps = static_cast<std::uint64_t>(std::max(inst.repeats, 0));
        total += (body != 0 && reps > UINT64_MAX / body) ? UINT64_MAX / 2 : body * reps;
    }
    return total;
}

// --------------------------------------------------------------------------
// screen -c instruction parser
// --------------------------------------------------------------------------

// Splits on `delim` only outside "quotes", (parentheses) and [brackets].
bool splitTopLevel(const std::string& text, char delim, std::vector<std::string>& parts, std::string& error) {
    parts.clear();
    std::string current;
    int depth = 0;
    bool quoted = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char ch = text[i];
        if (quoted) {
            current += ch;
            if (ch == '\\' && i + 1 < text.size()) current += text[++i];
            else if (ch == '"') quoted = false;
            continue;
        }
        if (ch == '"') quoted = true;
        else if (ch == '(' || ch == '[') ++depth;
        else if (ch == ')' || ch == ']') {
            if (--depth < 0) { error = "unbalanced brackets"; return false; }
        } else if (ch == delim && depth == 0) {
            parts.push_back(trim(current));
            current.clear();
            continue;
        }
        current += ch;
    }
    if (quoted) { error = "unterminated string"; return false; }
    if (depth != 0) { error = "unbalanced brackets"; return false; }
    parts.push_back(trim(current));
    return true;
}

bool parseAddress(const std::string& raw, std::uint64_t& address) {
    std::string digits = raw;
    if (digits.size() > 2 && digits[0] == '0' && (digits[1] == 'x' || digits[1] == 'X')) digits = digits.substr(2);
    if (digits.empty() || digits.size() > 15 ||
        !std::all_of(digits.begin(), digits.end(), [](unsigned char c) { return std::isxdigit(c); }))
        return false;
    address = std::stoull(digits, nullptr, 16);
    return true;
}

bool operandToken(const std::string& token) { return numeric(token) || identifier(token); }

// "(a, b)" or "a b" or "a, b" -> {a, b}
std::vector<std::string> argumentsOf(std::string rest) {
    rest = trim(rest);
    if (rest.size() >= 2 && rest.front() == '(' && rest.back() == ')') rest = rest.substr(1, rest.size() - 2);
    std::replace(rest.begin(), rest.end(), ',', ' ');
    std::istringstream in(rest);
    std::vector<std::string> args;
    std::string token;
    while (in >> token) args.push_back(token);
    return args;
}

bool parseList(const std::string& text, std::vector<Instruction>& out, std::string& error);

bool parseInstruction(const std::string& item, Instruction& inst, std::string& error) {
    std::size_t i = 0;
    while (i < item.size() && std::isalpha(static_cast<unsigned char>(item[i]))) ++i;
    const std::string op = upper(item.substr(0, i));
    const std::string rest = trim(item.substr(i));
    const auto fail = [&](const std::string& why) { error = "'" + item + "': " + why; return false; };

    if (op == "PRINT") {
        inst.op = Op::Print;
        std::string inner = rest;
        if (inner.size() >= 2 && inner.front() == '(' && inner.back() == ')') inner = trim(inner.substr(1, inner.size() - 2));
        else if (!inner.empty() && inner.front() != '"') return fail("expected PRINT(\"text\" + variable)");
        if (inner.empty()) return true; // default greeting
        std::vector<std::string> terms;
        if (!splitTopLevel(inner, '+', terms, error)) return fail(error);
        for (const auto& term : terms) {
            if (term.size() >= 2 && term.front() == '"' && term.back() == '"') {
                std::string text;
                for (std::size_t k = 1; k + 1 < term.size(); ++k) {
                    if (term[k] == '\\' && k + 2 < term.size()) ++k;
                    text += term[k];
                }
                inst.printParts.emplace_back(false, text);
            } else if (identifier(term)) {
                inst.printParts.emplace_back(true, term);
            } else if (numeric(term)) {
                inst.printParts.emplace_back(false, term);
            } else {
                return fail("bad PRINT term '" + term + "'");
            }
        }
        return true;
    }
    if (op == "FOR") {
        inst.op = Op::For;
        std::string inner = rest;
        if (inner.size() >= 2 && inner.front() == '(' && inner.back() == ')') inner = trim(inner.substr(1, inner.size() - 2));
        if (inner.empty() || inner.front() != '[') return fail("expected FOR([instructions], repeats)");
        int depth = 0;
        std::size_t close = std::string::npos;
        bool quoted = false;
        for (std::size_t k = 0; k < inner.size(); ++k) {
            if (quoted) { if (inner[k] == '\\') ++k; else if (inner[k] == '"') quoted = false; continue; }
            if (inner[k] == '"') quoted = true;
            else if (inner[k] == '[' || inner[k] == '(') ++depth;
            else if ((inner[k] == ']' || inner[k] == ')') && --depth == 0) { close = k; break; }
        }
        if (close == std::string::npos) return fail("missing ']'");
        std::string count = trim(inner.substr(close + 1));
        if (!count.empty() && count.front() == ',') count = trim(count.substr(1));
        if (!numeric(count) || count.size() > 7) return fail("FOR repeats must be an integer");
        inst.repeats = std::stoi(count);
        return parseList(inner.substr(1, close - 1), inst.body, error) || fail(error);
    }

    const auto args = argumentsOf(rest);
    if (op == "DECLARE") {
        if (args.size() != 2 || !identifier(args[0]) || !operandToken(args[1])) return fail("expected DECLARE var value");
        inst.op = Op::Declare; inst.a = args[0]; inst.b = args[1];
    } else if (op == "ADD" || op == "SUBTRACT") {
        if (args.size() != 3 || !identifier(args[0]) || !operandToken(args[1]) || !operandToken(args[2]))
            return fail("expected " + op + " target operand operand");
        inst.op = op == "ADD" ? Op::Add : Op::Subtract;
        inst.a = args[0]; inst.b = args[1]; inst.c = args[2];
    } else if (op == "READ") {
        if (args.size() != 2 || !identifier(args[0]) || !parseAddress(args[1], inst.address))
            return fail("expected READ var 0xADDRESS");
        inst.op = Op::Read; inst.a = args[0];
    } else if (op == "WRITE") {
        if (args.size() != 2 || !parseAddress(args[0], inst.address) || !operandToken(args[1]))
            return fail("expected WRITE 0xADDRESS value");
        inst.op = Op::Write; inst.b = args[1];
    } else if (op == "SLEEP") {
        if (args.size() != 1 || !numeric(args[0]) || args[0].size() > 3 || std::stoi(args[0]) > 255)
            return fail("expected SLEEP ticks (0-255)");
        inst.op = Op::Sleep; inst.ticks = std::stoi(args[0]);
    } else {
        return fail("unknown instruction");
    }
    return true;
}

bool parseList(const std::string& text, std::vector<Instruction>& out, std::string& error) {
    std::vector<std::string> items;
    if (!splitTopLevel(text, ';', items, error)) return false;
    for (const auto& item : items) {
        if (item.empty()) continue; // tolerate trailing ';'
        Instruction inst;
        if (!parseInstruction(item, inst, error)) return false;
        out.push_back(std::move(inst));
    }
    return true;
}
} // namespace

static std::tm localTime(std::time_t time) {
    std::tm result{};
#if defined(_MSC_VER)
    localtime_s(&result, &time);
#elif defined(_WIN32)
    result = *std::localtime(&time); // MinGW: msvcrt's localtime is thread-local
#else
    localtime_r(&time, &result);
#endif
    return result;
}

bool parseProgram(const std::string& text, std::vector<Instruction>& out, std::string& error) {
    out.clear();
    return parseList(text, out, error);
}

bool isValidMemorySize(std::uint64_t bytes) {
    return bytes >= 64 && bytes <= 65536 && (bytes & (bytes - 1)) == 0;
}

bool parseMemorySize(const std::string& text, std::uint32_t& bytes) {
    if (!numeric(text) || text.size() > 6) return false;
    const auto value = std::stoull(text);
    if (!isValidMemorySize(value)) return false;
    bytes = static_cast<std::uint32_t>(value);
    return true;
}

std::string hexAddress(std::uint64_t address) {
    std::ostringstream out;
    out << "0x" << std::hex << std::uppercase << address;
    return out.str();
}

// --------------------------------------------------------------------------
// config.txt
// --------------------------------------------------------------------------

bool Config::load(const std::string& filename, Config& out, std::string& error) {
    std::ifstream file(filename);
    if (!file) {
        error = "Cannot open " + filename + ". Put config.txt beside the executable's working directory.";
        return false;
    }
    std::unordered_map<std::string, std::string> settings;
    std::string line;
    int lineNo = 0;
    const std::vector<std::string> validKeys = {
        "num-cpu", "scheduler", "quantum-cycles", "batch-process-freq",
        "min-ins", "max-ins", "delays-per-exec", // "delay-per-exec" is accepted as an alias
        "max-overall-mem", "mem-per-frame", "min-mem-per-proc", "max-mem-per-proc"
    };
    while (std::getline(file, line)) {
        ++lineNo;
        auto pos = line.find('#');
        if (pos != std::string::npos) line.erase(pos);
        line = trim(line);
        if (line.empty()) continue;
        std::istringstream in(line);
        std::string key, value, extra;
        if (!(in >> key >> value) || (in >> extra)) {
            error = "Invalid config.txt line " + std::to_string(lineNo) + ": expected 'key value'.";
            return false;
        }
        if (key == "delay-per-exec") key = "delays-per-exec";
        if (std::find(validKeys.begin(), validKeys.end(), key) == validKeys.end()) {
            error = "Unknown config setting '" + key + "' on line " + std::to_string(lineNo) + ".";
            return false;
        }
        if (!settings.emplace(key, value).second) {
            error = "Duplicate config setting '" + key + "'.";
            return false;
        }
    }
    for (const auto& key : validKeys) {
        if (!settings.count(key)) {
            error = "Missing required setting '" + key + "'.";
            return false;
        }
    }
    auto readNumber = [&](const std::string& key, std::uint64_t low, std::uint64_t high, std::uint64_t& dest) -> bool {
        const auto& raw = settings.at(key);
        if (!numeric(raw) || raw.size() > 18 || std::stoull(raw) < low || std::stoull(raw) > high) {
            error = "'" + key + "' must be an integer in [" + std::to_string(low) + ", " + std::to_string(high) + "].";
            return false;
        }
        dest = std::stoull(raw);
        return true;
    };
    // config.txt memory values: any power of 2 from 2 bytes (one uint16) up to 65536.
    // The stricter [64, 65536] range still applies to the <mem> typed in screen -s / screen -c.
    auto readMemory = [&](const std::string& key, std::uint32_t& dest) -> bool {
        const auto& raw = settings.at(key);
        const std::uint64_t value = (numeric(raw) && raw.size() <= 6) ? std::stoull(raw) : 0;
        if (value < 2 || value > 65536 || (value & (value - 1)) != 0) {
            error = "'" + key + "' must be a power of 2 in [2, 65536].";
            return false;
        }
        dest = static_cast<std::uint32_t>(value);
        return true;
    };
    Config parsed;
    std::uint64_t cpus = 0;
    if (!readNumber("num-cpu", 1, 128, cpus) ||
        !readNumber("quantum-cycles", 0, kMaxConfigValue, parsed.quantumCycles) ||
        !readNumber("batch-process-freq", 1, kMaxConfigValue, parsed.batchFrequency) ||
        !readNumber("min-ins", 1, kMaxConfigValue, parsed.minInstructions) ||
        !readNumber("max-ins", 1, kMaxConfigValue, parsed.maxInstructions) ||
        !readNumber("delays-per-exec", 0, kMaxConfigValue, parsed.delaysPerExec) ||
        !readMemory("max-overall-mem", parsed.maxOverallMem) ||
        !readMemory("mem-per-frame", parsed.memPerFrame) ||
        !readMemory("min-mem-per-proc", parsed.minMemPerProc) ||
        !readMemory("max-mem-per-proc", parsed.maxMemPerProc)) return false;
    parsed.numCpu = static_cast<int>(cpus);
    if (parsed.minInstructions > parsed.maxInstructions) {
        error = "min-ins must be less than or equal to max-ins.";
        return false;
    }
    if (parsed.memPerFrame > parsed.maxOverallMem) {
        error = "mem-per-frame must not exceed max-overall-mem.";
        return false;
    }
    if (parsed.minMemPerProc > parsed.maxMemPerProc) {
        error = "min-mem-per-proc must be less than or equal to max-mem-per-proc.";
        return false;
    }
    parsed.algorithm = settings.at("scheduler");
    if (parsed.algorithm.size() > 1 && parsed.algorithm.front() == '"' && parsed.algorithm.back() == '"') {
        parsed.algorithm = parsed.algorithm.substr(1, parsed.algorithm.size() - 2);
    }
    if (parsed.algorithm != "fcfs" && parsed.algorithm != "rr") {
        error = "scheduler must be 'fcfs' or 'rr' (quotes optional).";
        return false;
    }
    // quantum-cycles has no effect under FCFS, so 0 is accepted there.
    if (parsed.algorithm == "rr" && parsed.quantumCycles == 0) {
        error = "'quantum-cycles' must be at least 1 for the rr scheduler.";
        return false;
    }
    out = parsed;
    return true;
}

std::string formatTime(std::chrono::system_clock::time_point when) {
    const auto time = std::chrono::system_clock::to_time_t(when);
    const std::tm result = localTime(time);
    std::ostringstream out;
    out << std::put_time(&result, "%m/%d/%Y %I:%M:%S%p");
    return out.str();
}

std::string formatClock(std::chrono::system_clock::time_point when) {
    const auto time = std::chrono::system_clock::to_time_t(when);
    const std::tm result = localTime(time);
    std::ostringstream out;
    out << std::put_time(&result, "%H:%M:%S");
    return out.str();
}

std::string statusText(Status status) {
    switch (status) {
        case Status::Ready: return "READY";
        case Status::Running: return "RUNNING";
        case Status::Sleeping: return "SLEEPING";
        case Status::Finished: return "FINISHED";
        case Status::Crashed: return "CRASHED";
    }
    return "UNKNOWN";
}

// --------------------------------------------------------------------------
// Scheduler
// --------------------------------------------------------------------------

Scheduler::Scheduler(Config config)
    : config_(std::move(config)), random_(static_cast<std::uint64_t>(std::random_device{}()) ^
              static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count())),
      cores_(static_cast<std::size_t>(config_.numCpu)),
      memory_(config_.maxOverallMem, config_.memPerFrame) {}

Scheduler::~Scheduler() { stop(); }

void Scheduler::start() {
    if (running_.exchange(true)) return;
    {
        Lock lock(mutex_);
        flushBackingStoreLocked(); // backing store file exists from the start
    }
    worker_ = Thread(&Scheduler::backgroundLoop, this);
}

void Scheduler::stop() {
    running_.store(false);
    if (worker_.joinable()) worker_.join();
    Lock lock(mutex_);
    if (memory_.backingStoreDirty()) flushBackingStoreLocked();
}

void Scheduler::setBackingStorePath(const std::string& path) {
    Lock lock(mutex_);
    backingStorePath_ = path;
}

void Scheduler::flushBackingStoreLocked() {
    if (backingStorePath_.empty()) return;
    memory_.writeBackingStore(backingStorePath_, tick_);
    lastFlushTick_ = tick_;
}

void Scheduler::backgroundLoop() {
    auto next = std::chrono::steady_clock::now();
    while (running_.load()) {
        next += std::chrono::milliseconds(kTickMilliseconds);
        {
            Lock lock(mutex_);
            tickLocked();
        }
        sleepUntil(next);
        // Don't perform a huge backlog after terminal/system suspension.
        if (std::chrono::steady_clock::now() > next + std::chrono::milliseconds(1000))
            next = std::chrono::steady_clock::now();
    }
}

void Scheduler::advanceForTest(int ticks) {
    if (running_.load()) throw std::logic_error("Cannot advance tests while worker is running.");
    Lock lock(mutex_);
    for (int i = 0; i < ticks; ++i) tickLocked();
}

bool Scheduler::nameAvailableLocked(const std::string& name, std::string& error) const {
    if (name.empty() || name.size() > 64 || !std::all_of(name.begin(), name.end(), [](unsigned char c) {
            return std::isalnum(c) || c == '_' || c == '-';
        })) {
        error = "Process name must be 1-64 characters: letters, digits, underscore or hyphen.";
        return false;
    }
    if (byName_.count(name)) {
        error = "Process '" + name + "' already exists (finished names are reserved).";
        return false;
    }
    return true;
}

Scheduler::ProcessPtr Scheduler::newProcessLocked(const std::string& name, std::uint32_t memory) {
    auto process = std::make_shared<Process>();
    process->name = name;
    process->pid = nextPid_++;
    process->memorySize = memory;
    process->createdAt = std::chrono::system_clock::now();
    // No frames are allocated here: pages load on demand once the process runs on a core.
    byName_.emplace(process->name, process);
    createdOrder_.push_back(process);
    // A process whose address space is larger than all of physical memory can never be
    // fully backed by frames, so it is never given a CPU: it stays READY forever. If every
    // process is like this, the system makes no progress (0% CPU utilization).
    if (memory <= config_.maxOverallMem) ready_.push_back(process);
    return process;
}

bool Scheduler::createProcess(const std::string& name, std::uint32_t memory, std::string& error) {
    if (!isValidMemorySize(memory)) { error = "invalid memory allocation"; return false; }
    Lock lock(mutex_);
    if (!nameAvailableLocked(name, error)) return false;
    createGeneratedLocked(name, memory);
    return true;
}

bool Scheduler::createUserProcess(const std::string& name, std::uint32_t memory,
                                  const std::string& instructions, std::string& error) {
    if (!isValidMemorySize(memory)) { error = "invalid memory allocation"; return false; }
    std::vector<Instruction> program;
    std::string parseError;
    if (!parseProgram(instructions, program, parseError)) {
        error = "invalid command: " + parseError;
        return false;
    }
    if (program.empty() || program.size() > kMaxUserInstructions) {
        error = "invalid command: screen -c needs 1-50 instructions (got " + std::to_string(program.size()) + ").";
        return false;
    }
    Lock lock(mutex_);
    if (!nameAvailableLocked(name, error)) return false;
    auto p = newProcessLocked(name, memory);
    p->program = std::move(program);
    p->totalInstructions = countLeaves(p->program);
    p->stack.push_back({&p->program, 0, 1});
    return true;
}

void Scheduler::createProgramForTest(const std::string& name, const std::vector<Instruction>& program,
                                     std::uint32_t memory) {
    if (running_.load()) throw std::logic_error("Cannot add test programs while worker is running.");
    Lock lock(mutex_);
    if (byName_.count(name)) throw std::invalid_argument("Duplicate test process");
    auto p = newProcessLocked(name, memory);
    p->program = program;
    p->totalInstructions = countLeaves(p->program);
    p->stack.push_back({&p->program, 0, 1});
}

std::uint32_t Scheduler::randomMemorySize() {
    // Roll a power of two between min-mem-per-proc and max-mem-per-proc.
    int low = 0, high = 0;
    while ((1u << low) < config_.minMemPerProc) ++low;
    while ((1u << high) < config_.maxMemPerProc) ++high;
    return 1u << uniform(random_, static_cast<std::uint64_t>(low), static_cast<std::uint64_t>(high));
}

void Scheduler::createGeneratedLocked(const std::string& name, std::uint32_t memory) {
    auto p = newProcessLocked(name, memory);
    p->generated = true;
    p->totalInstructions = uniform(random_, config_.minInstructions, config_.maxInstructions);
    p->budgetLeft = p->totalInstructions;
}

Instruction Scheduler::randomLeaf(const Process& process) {
    Instruction inst;
    const auto kind = uniform(random_, 0, 99);
    static const char* variables[] = {"x", "y", "z", "count", "total"};
    auto variable = [&]() -> std::string { return variables[uniform(random_, 0, 4)]; };
    auto operand = [&]() -> std::string {
        if (uniform(random_, 0, 1)) return variable();
        return std::to_string(uniform(random_, 0, 500));
    };
    // Valid, 2-byte aligned address; prefer the area after the 64-byte symbol table.
    auto address = [&]() -> std::uint64_t {
        const std::uint64_t first = process.memorySize > kSymbolTableBytes ? kSymbolTableBytes : 0;
        const std::uint64_t last = process.memorySize - 2;
        return uniform(random_, first / 2, last / 2) * 2;
    };
    if (kind < 30) {
        inst.op = Op::Print; // "Hello world from <process_name>!"
    } else if (kind < 44) {
        inst.op = Op::Declare;
        inst.a = variable();
        inst.b = std::to_string(uniform(random_, 0, 65535));
    } else if (kind < 58) {
        inst.op = Op::Add;
        inst.a = variable(); inst.b = operand(); inst.c = operand();
    } else if (kind < 72) {
        inst.op = Op::Subtract;
        inst.a = variable(); inst.b = operand(); inst.c = operand();
    } else if (kind < 82) {
        inst.op = Op::Read;
        inst.a = variable(); inst.address = address();
    } else if (kind < 92) {
        inst.op = Op::Write;
        inst.address = address(); inst.b = operand();
    } else {
        inst.op = Op::Sleep;
        inst.ticks = static_cast<int>(uniform(random_, 1, 5)); // uint8-compatible
    }
    return inst;
}

Instruction Scheduler::generateItem(const Process& process, std::uint64_t budget, int depth, std::uint64_t& cost) {
    // FOR is a true hierarchical instruction, with nested loops to depth 3.
    // The instruction budget measures executed leaf instructions.
    if (depth < 3 && budget >= 4 && uniform(random_, 0, 99) < 15) {
        const int repeats = static_cast<int>(uniform(random_, 2, 3));
        const std::uint64_t maxBody = std::min<std::uint64_t>(6, budget / static_cast<std::uint64_t>(repeats));
        if (maxBody >= 1) {
            const std::uint64_t bodyCost = uniform(random_, 1, maxBody);
            Instruction loop;
            loop.op = Op::For;
            loop.repeats = repeats;
            loop.body = generateBlock(process, bodyCost, depth + 1);
            cost = bodyCost * static_cast<std::uint64_t>(repeats);
            return loop;
        }
    }
    cost = 1;
    return randomLeaf(process);
}

std::vector<Instruction> Scheduler::generateBlock(const Process& process, std::uint64_t budget, int depth) {
    std::vector<Instruction> result;
    while (budget > 0) {
        std::uint64_t cost = 0;
        result.push_back(generateItem(process, budget, depth, cost));
        budget -= cost;
    }
    return result;
}

// Returns the next leaf instruction (FOR loops are walked in place), or nullptr at the end.
// Generated programs are produced one top-level item at a time, so a process with
// millions of instructions only ever holds a few of them in host memory.
const Instruction* Scheduler::nextInstruction(Process& p) {
    for (;;) {
        if (p.stack.empty()) {
            if (!p.generated || p.budgetLeft == 0) return nullptr;
            std::uint64_t cost = 0;
            p.lazyBlock.clear();
            p.lazyBlock.push_back(generateItem(p, p.budgetLeft, 0, cost));
            p.budgetLeft -= cost;
            p.stack.push_back({&p.lazyBlock, 0, 1});
            continue;
        }
        ExecFrame& frame = p.stack.back();
        if (frame.index >= frame.body->size()) {
            if (--frame.repeatsLeft > 0) frame.index = 0;
            else p.stack.pop_back();
            continue;
        }
        const Instruction& inst = (*frame.body)[frame.index++];
        if (inst.op == Op::For) {
            if (inst.repeats > 0 && !inst.body.empty()) p.stack.push_back({&inst.body, 0, inst.repeats});
            continue;
        }
        return &inst;
    }
}

std::uint16_t Scheduler::clamp16(std::int64_t x) {
    return static_cast<std::uint16_t>(x < 0 ? 0 : (x > 65535 ? 65535 : x));
}

std::uint16_t Scheduler::readWord(Process& process, std::uint64_t address) {
    const std::uint16_t low = memory_.readByte(process, address);
    const std::uint16_t high = memory_.readByte(process, address + 1);
    return static_cast<std::uint16_t>(low | (high << 8));
}

void Scheduler::writeWord(Process& process, std::uint64_t address, std::uint16_t value) {
    memory_.writeByte(process, address, static_cast<std::uint8_t>(value & 0xFF));
    memory_.writeByte(process, address + 1, static_cast<std::uint8_t>(value >> 8));
}

bool Scheduler::slotOf(Process& process, const std::string& name, bool create, int& slot, bool& created) {
    created = false;
    const auto it = process.symbols.find(name);
    if (it != process.symbols.end()) { slot = it->second; return true; }
    // The symbol table is 64 bytes, or the process's whole allocation (its pages) when that
    // is smaller, e.g. an 8-byte process in one 32-byte frame can hold 16 variables.
    const std::uint64_t allocated = static_cast<std::uint64_t>(
        MemoryManager::pagesFor(process.memorySize, memory_.frameBytes())) * memory_.frameBytes();
    const std::size_t capacity = static_cast<std::size_t>(
        std::min<std::uint64_t>(kMaxVariables, allocated / 2));
    if (!create || process.symbols.size() >= capacity) return false; // symbol table full
    slot = static_cast<int>(process.symbols.size());
    process.symbols.emplace(name, slot);
    process.symbolOrder.push_back(name);
    created = true;
    return true;
}

std::uint16_t Scheduler::readVar(Process& process, const std::string& name) {
    int slot = 0;
    bool created = false;
    if (!slotOf(process, name, true, slot, created)) return 0;
    const std::uint64_t address = static_cast<std::uint64_t>(slot) * 2;
    if (created) { writeWord(process, address, 0); return 0; } // first use declares it as zero
    return readWord(process, address);
}

bool Scheduler::writeVar(Process& process, const std::string& name, std::uint16_t value) {
    int slot = 0;
    bool created = false;
    if (!slotOf(process, name, true, slot, created)) return false; // ignored: 32 variables max
    writeWord(process, static_cast<std::uint64_t>(slot) * 2, value);
    return true;
}

std::uint16_t Scheduler::valueOf(Process& process, const std::string& argument) {
    if (numeric(argument)) return literal16(argument);
    return readVar(process, argument);
}

void Scheduler::finishProcess(Process& process, Status finalStatus) {
    process.status = finalStatus;
    process.finishedAt = std::chrono::system_clock::now();
    // Variables live in process memory until the process ends; keep a copy for reports.
    for (const auto& name : process.symbolOrder) {
        const std::uint64_t address = static_cast<std::uint64_t>(process.symbols[name]) * 2;
        const std::uint16_t value = static_cast<std::uint16_t>(
            memory_.peekByte(process, address) | (memory_.peekByte(process, address + 1) << 8));
        process.finalVariables.emplace_back(name, value);
    }
    memory_.release(process);
    process.stack.clear();
    std::vector<Instruction>().swap(process.lazyBlock);
    std::vector<Instruction>().swap(process.program);
}

void Scheduler::executeInstruction(Process& process) {
    const Instruction* next = nextInstruction(process);
    if (!next) {
        finishProcess(process, Status::Finished);
        return;
    }
    const Instruction& inst = *next;
    ++process.pc;
    // A uint16 occupies [address, address + 1]; both bytes must be inside the process space.
    const auto validAddress = [&](std::uint64_t address) { return address + 1 < process.memorySize; };
    switch (inst.op) {
        case Op::Print: {
            std::string message = "Hello world from " + process.name + "!";
            if (!inst.printParts.empty()) {
                message.clear();
                for (const auto& part : inst.printParts)
                    message += part.first ? std::to_string(readVar(process, part.second)) : part.second;
            }
            process.logs.push_back("(" + formatTime(std::chrono::system_clock::now()) + ") Core: " +
                std::to_string(process.lastCore) + " \"" + message + "\"");
            break;
        }
        case Op::Declare:
            writeVar(process, inst.a, valueOf(process, inst.b));
            break;
        case Op::Add:
            writeVar(process, inst.a, clamp16(static_cast<std::int64_t>(valueOf(process, inst.b)) + valueOf(process, inst.c)));
            break;
        case Op::Subtract:
            writeVar(process, inst.a, clamp16(static_cast<std::int64_t>(valueOf(process, inst.b)) - valueOf(process, inst.c)));
            break;
        case Op::Read:
            if (!validAddress(inst.address)) {
                process.violationAddress = inst.address;
                finishProcess(process, Status::Crashed);
                return;
            }
            writeVar(process, inst.a, readWord(process, inst.address));
            break;
        case Op::Write: {
            if (!validAddress(inst.address)) {
                process.violationAddress = inst.address;
                finishProcess(process, Status::Crashed);
                return;
            }
            writeWord(process, inst.address, valueOf(process, inst.b));
            break;
        }
        case Op::Sleep:
            process.status = Status::Sleeping;
            process.wakeTick = tick_ + static_cast<std::uint64_t>(inst.ticks);
            sleeping_.push_back(byName_.at(process.name));
            break;
        case Op::For:
            throw std::logic_error("FOR is expanded by nextInstruction");
    }
    if (process.pc >= process.totalInstructions && process.status == Status::Running)
        finishProcess(process, Status::Finished);
}

void Scheduler::assignCore(int core) {
    while (!ready_.empty()) {
        auto p = ready_.front();
        ready_.pop_front();
        if (p->status != Status::Ready) continue;
        p->status = Status::Running;
        p->lastCore = core;
        p->sliceUsed = 0;
        cores_[static_cast<std::size_t>(core)] = std::move(p);
        return;
    }
}

void Scheduler::freeCore(int core) { cores_[static_cast<std::size_t>(core)].reset(); }

void Scheduler::tickLocked() {
    ++tick_;
    if (generating_ && tick_ >= nextGenerationTick_) {
        std::string name;
        do { name = "p" + std::to_string(nextGeneratedName_++); } while (byName_.count(name));
        createGeneratedLocked(name, randomMemorySize());
        nextGenerationTick_ = tick_ + config_.batchFrequency;
    }
    for (std::size_t i = 0; i < sleeping_.size();) {
        auto& p = sleeping_[i];
        if (p->status == Status::Sleeping && p->wakeTick <= tick_) {
            if (p->pc >= p->totalInstructions) finishProcess(*p, Status::Finished);
            else { p->status = Status::Ready; ready_.push_back(p); }
            sleeping_[i] = sleeping_.back();
            sleeping_.pop_back();
        } else {
            ++i;
        }
    }
    for (int core = 0; core < config_.numCpu; ++core) {
        if (!cores_[static_cast<std::size_t>(core)]) assignCore(core);
    }
    std::vector<ProcessPtr> waitingForMemory;
    for (int core = 0; core < config_.numCpu; ++core) {
        auto p = cores_[static_cast<std::size_t>(core)];
        if (!p) continue;
        // Every frame is held by processes running on other cores: this process cannot
        // load a page, so it gives the core back and waits at the head of the ready queue.
        if (p->cooldown == 0 && !memory_.canObtainFrame(*p)) {
            p->status = Status::Ready;
            waitingForMemory.push_back(p);
            freeCore(core);
            continue;
        }
        ++activeCoreTicks_;
        if (p->cooldown > 0) {
            --p->cooldown; // busy waiting on the same CPU
        } else {
            // Page faults are serviced inside the instruction before it completes.
            executeInstruction(*p);
            // The final instruction does not need a post-instruction delay.
            if (p->status == Status::Running) p->cooldown = config_.delaysPerExec;
        }
        ++p->sliceUsed;
        if (p->status != Status::Running) {
            freeCore(core);
        } else if (config_.algorithm == "rr" && p->sliceUsed >= config_.quantumCycles) {
            p->status = Status::Ready;
            ready_.push_back(p);
            freeCore(core);
        }
    }
    for (auto it = waitingForMemory.rbegin(); it != waitingForMemory.rend(); ++it) ready_.push_front(*it);
    // A core that was just released (finish, sleep, quantum expiry) takes the next READY
    // process right away, so a report typed between two ticks does not show the core as
    // idle while work is waiting. A process with no page in memory is only placed when a
    // free frame is left for it; otherwise it waits for the normal dispatch of the next tick.
    std::size_t framesPromised = 0;
    for (int core = 0; core < config_.numCpu; ++core) {
        if (cores_[static_cast<std::size_t>(core)]) continue;
        while (!ready_.empty() && ready_.front()->status != Status::Ready) ready_.pop_front();
        if (ready_.empty()) break;
        if (memory_.residentPages(*ready_.front()) == 0) {
            if (memory_.freeFrameCount() <= framesPromised) break;
            ++framesPromised;
        }
        assignCore(core);
    }
    // Keep csopesy-backing-store.txt current (at most every 5 ticks = 100 ms).
    if (memory_.backingStoreDirty() && tick_ - lastFlushTick_ >= 5) flushBackingStoreLocked();
}

ProcessSnapshot Scheduler::copyProcess(const Process& p) const {
    ProcessSnapshot copy;
    copy.name = p.name;
    copy.pid = p.pid;
    copy.status = p.status;
    copy.currentInstruction = static_cast<std::size_t>(p.pc);
    copy.totalInstructions = static_cast<std::size_t>(p.totalInstructions);
    copy.lastCore = p.lastCore;
    copy.wakeTick = p.wakeTick;
    copy.memorySize = p.memorySize;
    copy.pages = MemoryManager::pagesFor(p.memorySize, memory_.frameBytes());
    copy.residentPages = memory_.residentPages(p);
    copy.residentBytes = static_cast<std::uint32_t>(copy.residentPages * memory_.frameBytes());
    copy.pageFaults = p.pageFaults;
    copy.violationAddress = p.violationAddress;
    copy.logs = p.logs;
    if (p.status == Status::Finished || p.status == Status::Crashed) {
        for (const auto& v : p.finalVariables) copy.variables[v.first] = v.second;
    } else {
        for (const auto& entry : p.symbols) {
            const std::uint64_t address = static_cast<std::uint64_t>(entry.second) * 2;
            copy.variables[entry.first] = static_cast<std::uint16_t>(
                memory_.peekByte(p, address) | (memory_.peekByte(p, address + 1) << 8));
        }
    }
    copy.createdAt = p.createdAt;
    copy.finishedAt = p.finishedAt;
    return copy;
}

bool Scheduler::getProcess(const std::string& name, ProcessSnapshot& result) const {
    Lock lock(mutex_);
    const auto it = byName_.find(name);
    if (it == byName_.end()) return false;
    result = copyProcess(*it->second);
    return true;
}

SystemSnapshot Scheduler::snapshot() const {
    Lock lock(mutex_);
    SystemSnapshot snap;
    snap.tick = tick_;
    snap.cpuCount = config_.numCpu;
    snap.generatorActive = generating_;
    snap.activeCoreTicks = activeCoreTicks_;
    snap.totalCoreTicks = tick_ * static_cast<std::uint64_t>(config_.numCpu);
    snap.memory = memory_.stats();
    for (const auto& p : cores_) if (p) ++snap.coresUsed;
    snap.processes.reserve(createdOrder_.size());
    for (const auto& p : createdOrder_) snap.processes.push_back(copyProcess(*p));
    return snap;
}

void Scheduler::startGenerator() {
    Lock lock(mutex_);
    if (!generating_) {
        generating_ = true;
        nextGenerationTick_ = tick_ + config_.batchFrequency;
    }
}

void Scheduler::stopGenerator() {
    Lock lock(mutex_);
    generating_ = false;
}

// --------------------------------------------------------------------------
// Reports
// --------------------------------------------------------------------------

std::string violationMessage(const ProcessSnapshot& p) {
    return "Process " + p.name + " shut down due to memory access violation error that occurred at " +
           formatClock(p.finishedAt) + ". " + hexAddress(p.violationAddress) + " invalid.";
}

std::string processReport(const ProcessSnapshot& p) {
    std::ostringstream out;
    out << "Process name: " << p.name << "\n"
        << "ID: " << p.pid << "\n"
        << "Status: " << statusText(p.status) << "\n"
        << "Memory: " << p.memorySize << " bytes (" << p.pages << " page(s), "
        << p.residentPages << " resident, " << p.pageFaults << " page fault(s))\n"
        << "Logs:\n";
    if (p.logs.empty()) out << "  (No PRINT instructions executed yet.)\n";
    else for (const auto& log : p.logs) out << log << '\n';
    if (p.status == Status::Finished) out << "Finished!\n";
    else if (p.status == Status::Crashed) out << violationMessage(p) << '\n';
    else {
        out << "Current instruction line: " << p.currentInstruction << '\n'
            << "Lines of code: " << p.totalInstructions << '\n';
        if (p.status == Status::Sleeping) out << "Sleeping until tick: " << p.wakeTick << '\n';
    }
    return out.str();
}

std::string systemReport(const SystemSnapshot& snap) {
    std::ostringstream out;
    const double percent = snap.cpuCount > 0 ? (100.0 * snap.coresUsed / snap.cpuCount) : 0;
    const std::uint64_t used = static_cast<std::uint64_t>(snap.memory.usedFrames) * snap.memory.frameBytes;
    out << std::fixed << std::setprecision(1)
        << "CPU utilization: " << percent << "%\n"
        << "Cores used: " << snap.coresUsed << '\n'
        << "Cores available: " << (snap.cpuCount - snap.coresUsed) << '\n'
        << "Memory used: " << used << " / " << snap.memory.totalBytes << " bytes\n"
        << "CPU tick: " << snap.tick << '\n'
        << "Process generator: " << (snap.generatorActive ? "ON" : "OFF") << "\n"
        << "-----------------------------------------------\n"
        << "Running processes:\n";
    bool hasActive = false;
    for (const auto& p : snap.processes) {
        if (p.status == Status::Finished || p.status == Status::Crashed) continue;
        hasActive = true;
        out << std::left << std::setw(18) << p.name << " (" << formatTime(p.createdAt) << ")  "
            << std::setw(10) << statusText(p.status) << " Core: ";
        if (p.lastCore < 0 || p.status != Status::Running) out << "-";
        else out << p.lastCore;
        out << "  " << p.currentInstruction << " / " << p.totalInstructions << '\n';
    }
    if (!hasActive) out << "  (none)\n";
    out << "\nFinished processes:\n";
    bool hasFinished = false;
    for (const auto& p : snap.processes) {
        if (p.status != Status::Finished && p.status != Status::Crashed) continue;
        hasFinished = true;
        out << std::left << std::setw(18) << p.name << " (" << formatTime(p.createdAt) << ")  ";
        if (p.status == Status::Finished) out << "Finished  ";
        else out << "Crashed (" << hexAddress(p.violationAddress) << " invalid)  ";
        out << p.currentInstruction << " / " << p.totalInstructions << '\n';
    }
    if (!hasFinished) out << "  (none)\n";
    out << "-----------------------------------------------\n";
    return out.str();
}

std::string processSmiReport(const SystemSnapshot& snap) {
    const std::uint64_t total = snap.memory.totalBytes;
    const std::uint64_t used = static_cast<std::uint64_t>(snap.memory.usedFrames) * snap.memory.frameBytes;
    const int cpu = snap.cpuCount > 0 ? static_cast<int>(100.0 * snap.coresUsed / snap.cpuCount + 0.5) : 0;
    const int mem = total > 0 ? static_cast<int>(100.0 * static_cast<double>(used) / static_cast<double>(total) + 0.5) : 0;
    std::ostringstream out;
    out << "\n-----------------------------------------------\n"
        << "| PROCESS-SMI V01.00 Driver Version: 01.00 |\n"
        << "-----------------------------------------------\n"
        << "CPU-Util: " << cpu << "%\n"
        << "Memory Usage: " << used << "B / " << total << "B\n"
        << "Memory Util: " << mem << "%\n"
        << "Pages paged in: " << snap.memory.pagedIn << "\n"
        << "Pages paged out: " << snap.memory.pagedOut << "\n\n"
        << "===============================================\n"
        << "Running processes and memory usage:\n"
        << "-----------------------------------------------\n";
    bool any = false;
    for (const auto& p : snap.processes) {
        if (p.status == Status::Finished || p.status == Status::Crashed || p.residentBytes == 0) continue;
        any = true;
        out << std::left << std::setw(18) << p.name << ' ' << std::setw(9) << statusText(p.status)
            << ' ' << std::right << std::setw(6) << p.residentBytes << "B"
            << "  (of " << p.memorySize << "B)\n";
    }
    if (!any) out << "  (no process currently holds memory frames)\n";
    out << "-----------------------------------------------\n";
    return out.str();
}

std::string vmstatReport(const SystemSnapshot& snap) {
    const std::uint64_t total = snap.memory.totalBytes;
    const std::uint64_t used = static_cast<std::uint64_t>(snap.memory.usedFrames) * snap.memory.frameBytes;
    std::size_t running = 0, ready = 0, sleeping = 0, finished = 0, crashed = 0;
    for (const auto& p : snap.processes) {
        switch (p.status) {
            case Status::Running: ++running; break;
            case Status::Ready: ++ready; break;
            case Status::Sleeping: ++sleeping; break;
            case Status::Finished: ++finished; break;
            case Status::Crashed: ++crashed; break;
        }
    }
    std::ostringstream out;
    auto row = [&](std::uint64_t value, const std::string& label) {
        out << std::right << std::setw(14) << value << ' ' << label << '\n';
    };
    row(total, "B total memory");
    row(used, "B used memory");
    row(total - used, "B free memory");
    row(snap.memory.frameBytes, "B per frame / page");
    row(snap.memory.totalFrames, "total frames");
    row(snap.memory.usedFrames, "used frames");
    row(snap.memory.totalFrames - snap.memory.usedFrames, "free frames");
    row(running, "active processes (running)");
    row(ready + sleeping, "inactive processes (ready/sleeping)");
    row(finished + crashed, "terminated processes (finished/crashed)");
    row(snap.totalCoreTicks - snap.activeCoreTicks, "idle cpu ticks");
    row(snap.activeCoreTicks, "active cpu ticks");
    row(snap.totalCoreTicks, "total cpu ticks");
    row(snap.memory.pagedIn, "num paged in");
    row(snap.memory.pagedOut, "num paged out");
    row(snap.memory.backingStorePages, "pages in backing store");
    return out.str();
}

} // namespace csopesy
