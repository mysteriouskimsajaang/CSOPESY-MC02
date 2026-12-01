#include "scheduler.hpp"

#include <chrono>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#ifdef _WIN32
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#  ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#    define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004 // missing from older MinGW headers
#  endif
#endif

using namespace csopesy;

namespace {
const std::string BLUE = "\033[34m";
const std::string GREEN = "\033[32m";
const std::string YELLOW = "\033[33m";
const std::string CYAN = "\033[36m";
const std::string RESET = "\033[0m";

void showHelp();

void clearConsole() {
    // ANSI escape codes work in Linux/macOS and modern Windows Terminal.
    std::cout << "\033[2J\033[H";
}

void enableAnsiWindows() {
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &mode))
        SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#endif
}

std::string trim(const std::string& value) {
    const auto begin = value.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) return "";
    const auto end = value.find_last_not_of(" \t\r\n");
    return value.substr(begin, end - begin + 1);
}

void printHeader() {
    std::cout << BLUE
              << R"(   ______ _____ ____  ____  ________________  )" << "\n"
              << R"(  / ____// ___// __ \/ __ \/ ____/ ___/\ \/ / )" << "\n"
              << R"( / /     \__ \/ / / / /_/ / __/  \__ \  \  /  )" << "\n"
              << R"(/ /___  ___/ / /_/ / ____/ /___ ___/ /  / /   )" << "\n"
              << R"(\____/ /____/\____/_/   /_____//____/  /_/    )"
              << RESET << "\n\n"
              << GREEN << "Welcome to the CSOPESY Multitasking OS Emulator!" << RESET << "\n"
              << "CPU scheduler + demand-paging memory manager\n"
              << "\nDevelopers (Group 6, CSOPESY S03):\n"
              << "Li, Bowen; Teoxon, John Albert; Ibanez, Kane Joshua; Fabregas, Matthew Drew\n\n"
              << "Last updated: 12-01-2026\n\n"
              << YELLOW << "Type 'initialize' to load config.txt, 'clear' to clear the screen, "
                         "or 'exit' to quit." << RESET << "\n\n";
    showHelp();
}

void showHelp() {
    std::cout << "Commands:\n"
              << "  initialize                          Load configuration from config.txt\n"
              << "  screen -s <name> <mem>              Create a process (random program) and attach\n"
              << "  screen -c <name> [mem] \"<instr>\"    Create a process with 1-50 ';'-separated instructions\n"
              << "  screen -r <name>                    Reattach to a live process / show a finished one\n"
              << "  screen -ls                          Show CPU utilization and all processes\n"
              << "  scheduler-start                     Begin periodic dummy-process generation (alias: scheduler-test)\n"
              << "  scheduler-stop                      Stop generating new dummy processes\n"
              << "  process-smi                         Summary of CPU/memory and memory per process\n"
              << "  vmstat                              Detailed memory, CPU tick and paging statistics\n"
              << "  report-util                         Write csopesy-log.txt (includes finished processes)\n"
              << "  clear                               Clear the screen and show this menu again\n"
              << "  exit                                Quit the emulator\n"
              << "  <mem> is a power of 2 in [64, 65536] bytes. Backing store: csopesy-backing-store.txt\n";
}

void runExitAnimation() {
    std::cout << "\n" << YELLOW << "Command Line Interface shutting down..." << RESET;
    for (int i = 0; i < 3; ++i) {
        sleepUntil(std::chrono::steady_clock::now() + std::chrono::milliseconds(250));
        std::cout << YELLOW << "." << std::flush;
    }
    std::cout << "\n\n";

    const int barWidth = 30;
    for (int i = 0; i <= barWidth; ++i) {
        std::cout << "\r" << CYAN << "[";
        for (int j = 0; j < i; ++j) std::cout << "=";
        if (i < barWidth) std::cout << ">";
        for (int j = (i < barWidth ? i + 1 : i); j < barWidth; ++j) std::cout << " ";
        std::cout << "] " << (i * 100 / barWidth) << "%" << RESET << std::flush;
        sleepUntil(std::chrono::steady_clock::now() + std::chrono::milliseconds(25));
    }
    std::cout << "\n\n" << GREEN << "System shutdown complete. Goodbye!" << RESET << "\n\n";
    sleepUntil(std::chrono::steady_clock::now() + std::chrono::milliseconds(400));
}

// Turns "\"a; PRINT(\\\"x\\\")\"" into: a; PRINT("x")
bool unquoteInstructions(const std::string& raw, std::string& out) {
    const std::string text = trim(raw);
    if (text.size() < 2 || text.front() != '"' || text.back() != '"') return false;
    out.clear();
    for (std::size_t i = 1; i + 1 < text.size(); ++i) {
        if (text[i] == '\\' && i + 2 < text.size() && (text[i + 1] == '"' || text[i + 1] == '\\')) ++i;
        out += text[i];
    }
    return true;
}

void attachScreen(Scheduler& scheduler, const std::string& name) {
    clearConsole();
    std::cout << "Attached to '" << name << "'. Type process-smi to refresh, exit to detach.\n\n";
    ProcessSnapshot initial;
    if (scheduler.getProcess(name, initial)) std::cout << processReport(initial);
    std::string command;
    for (;;) {
        std::cout << "screen:" << name << "> ";
        std::cout.flush();
        if (!std::getline(std::cin, command)) break;
        command = trim(command);
        if (command == "exit") {
            clearConsole();
            printHeader();
            return;
        }
        if (command == "process-smi") {
            ProcessSnapshot info;
            if (scheduler.getProcess(name, info)) std::cout << processReport(info);
            else std::cout << "Process not found.\n";
        } else if (!command.empty()) {
            std::cout << "Unknown screen command. Use process-smi or exit.\n";
        }
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc > 1) {
        std::cerr << "Usage: " << argv[0] << "\nRun from the folder containing config.txt.\n";
        return 1;
    }
#ifdef _WIN32
    char executablePath[MAX_PATH] = {};
    if (GetModuleFileNameA(nullptr, executablePath, MAX_PATH) != 0) {
        std::string directory(executablePath);
        const std::size_t separator = directory.find_last_of("\\/");
        if (separator != std::string::npos)
            SetCurrentDirectoryA(directory.substr(0, separator).c_str());
    }
#endif
    enableAnsiWindows();
    clearConsole();
    printHeader();
    std::unique_ptr<Scheduler> scheduler;
    std::string line;
    for (;;) {
        std::cout << "root:\\> ";
        std::cout.flush();
        if (!std::getline(std::cin, line)) break;
        std::istringstream stream(line);
        std::string command, option, name, memoryText, leftover;
        stream >> command;
        if (command.empty()) continue;
        if (command == "exit" && !(stream >> leftover)) break;
        if (command == "clear" && !(stream >> leftover)) {
            clearConsole();
            printHeader();
            continue;
        }
        if (command == "initialize") {
            if (stream >> leftover) { std::cout << "Usage: initialize\n"; continue; }
            if (scheduler) { std::cout << "Scheduler already initialized.\n"; continue; }
            Config config;
            std::string error;
            if (!Config::load("config.txt", config, error)) {
                std::cout << "Initialization failed: " << error << '\n';
                continue;
            }
            scheduler = std::make_unique<Scheduler>(config);
            scheduler->start();
            std::cout << "Initialized " << config.numCpu << " CPU(s), "
                      << (config.algorithm == "rr" ? "round robin" : "first-come first-served")
                      << " scheduler. (" << kTickMilliseconds << " ms per simulated CPU tick)\n"
                      << "Memory: " << config.maxOverallMem << " bytes, " << config.memPerFrame
                      << "-byte frames (" << (config.maxOverallMem / config.memPerFrame)
                      << " frames), demand paging with FIFO replacement.\n";
            showHelp();
            continue;
        }
        if (!scheduler) {
            std::cout << "Please enter 'initialize' first (or 'exit').\n";
            continue;
        }
        if (command == "screen") {
            const char* usage = "Usage: screen -s <name> <memory> | screen -c <name> <memory> \"<instructions>\" | "
                                "screen -r <name> | screen -ls\n";
            if (!(stream >> option)) { std::cout << usage; continue; }
            if (option == "-ls" && !(stream >> leftover)) {
                std::cout << systemReport(scheduler->snapshot());
            } else if (option == "-s" && (stream >> name)) {
                std::uint32_t memory = 0;
                if (!(stream >> memoryText) || (stream >> leftover)) { std::cout << usage; continue; }
                if (!parseMemorySize(memoryText, memory)) { std::cout << "invalid memory allocation\n"; continue; }
                std::string error;
                if (!scheduler->createProcess(name, memory, error)) { std::cout << error << '\n'; continue; }
                attachScreen(*scheduler, name);
            } else if (option == "-c" && (stream >> name)) {
                std::uint32_t memory = 0;
                std::string rest, instructions;
                std::getline(stream, rest);
                rest = trim(rest);
                if (rest.empty()) { std::cout << "invalid command\n" << usage; continue; }
                if (rest.front() == '"') {
                    // screen -c <name> "<instructions>": no size given, use the default.
                    memory = kDefaultUserMemory;
                } else {
                    const std::size_t space = rest.find_first_of(" \t");
                    memoryText = rest.substr(0, space);
                    rest = space == std::string::npos ? "" : rest.substr(space);
                    if (!parseMemorySize(memoryText, memory)) { std::cout << "invalid memory allocation\n"; continue; }
                }
                if (!unquoteInstructions(rest, instructions)) {
                    std::cout << "invalid command: put the instructions in double quotes.\n";
                    continue;
                }
                std::string error;
                if (!scheduler->createUserProcess(name, memory, instructions, error)) {
                    std::cout << error << '\n';
                    continue;
                }
                attachScreen(*scheduler, name);
            } else if (option == "-r" && (stream >> name) && !(stream >> leftover)) {
                ProcessSnapshot p;
                if (scheduler->getProcess(name, p) && p.status == Status::Crashed)
                    std::cout << violationMessage(p) << '\n';
                else if (!scheduler->getProcess(name, p))
                    std::cout << "Process " << name << " not found.\n";
                else if (p.status == Status::Finished)
                    std::cout << processReport(p); // final output of a finished process (not attached)
                else attachScreen(*scheduler, name);
            } else {
                std::cout << usage;
            }
        } else if ((command == "scheduler-start" || command == "scheduler-test") && !(stream >> leftover)) {
            scheduler->startGenerator();
            std::cout << "Scheduler process generation started.\n";
        } else if (command == "scheduler-stop" && !(stream >> leftover)) {
            scheduler->stopGenerator();
            std::cout << "Scheduler process generation stopped; existing processes continue.\n";
        } else if (command == "process-smi" && !(stream >> leftover)) {
            std::cout << processSmiReport(scheduler->snapshot());
        } else if (command == "vmstat" && !(stream >> leftover)) {
            std::cout << vmstatReport(scheduler->snapshot());
        } else if (command == "report-util" && !(stream >> leftover)) {
            const auto report = systemReport(scheduler->snapshot());
            std::ofstream out("csopesy-log.txt", std::ios::trunc);
            if (!out) std::cout << "Cannot write csopesy-log.txt in the current folder.\n";
            else {
                out << report;
                if (out.good()) std::cout << "Report generated at csopesy-log.txt\n";
                else std::cout << "Failed to write report.\n";
            }
        } else {
            std::cout << "Unrecognized command. Valid commands: screen, scheduler-start, scheduler-stop, "
                         "process-smi, vmstat, report-util, exit.\n";
        }
    }
    if (scheduler) scheduler->stop();
    runExitAnimation();
    return 0;
}
