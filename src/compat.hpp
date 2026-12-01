#pragma once

// Portability layer: threads, mutex and sleeping.
//
// Modern compilers use std::thread / std::mutex directly. Older MinGW builds
// (e.g. GCC 6 with the "win32" thread model) ship <thread>/<mutex> without
// std::thread or std::mutex, so on those we fall back to the Win32 API.

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>

#if defined(CSOPESY_FORCE_WIN32_THREADS) || \
    (defined(_WIN32) && defined(__GNUC__) && !defined(_GLIBCXX_HAS_GTHREADS))
#  define CSOPESY_WIN32_THREADS 1
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#  include <process.h>
#endif

namespace csopesy {

#ifdef CSOPESY_WIN32_THREADS

class Mutex {
public:
    Mutex() { InitializeCriticalSection(&section_); }
    ~Mutex() { DeleteCriticalSection(&section_); }
    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;
    void lock() { EnterCriticalSection(&section_); }
    void unlock() { LeaveCriticalSection(&section_); }
private:
    CRITICAL_SECTION section_;
};

class Thread {
public:
    Thread() = default;
    template <class Object>
    Thread(void (Object::*method)(), Object* object) {
        auto* task = new std::function<void()>([method, object] { (object->*method)(); });
        handle_ = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, &Thread::entry, task, 0, nullptr));
        if (!handle_) delete task;
    }
    Thread(Thread&& other) noexcept : handle_(other.handle_) { other.handle_ = nullptr; }
    Thread& operator=(Thread&& other) noexcept {
        if (this != &other) {
            if (handle_) CloseHandle(handle_);
            handle_ = other.handle_;
            other.handle_ = nullptr;
        }
        return *this;
    }
    Thread(const Thread&) = delete;
    Thread& operator=(const Thread&) = delete;
    ~Thread() { if (handle_) CloseHandle(handle_); }
    bool joinable() const { return handle_ != nullptr; }
    void join() {
        WaitForSingleObject(handle_, INFINITE);
        CloseHandle(handle_);
        handle_ = nullptr;
    }
private:
    static unsigned __stdcall entry(void* argument) {
        std::unique_ptr<std::function<void()>> task(static_cast<std::function<void()>*>(argument));
        (*task)();
        return 0;
    }
    HANDLE handle_ = nullptr;
};

inline void sleepUntil(std::chrono::steady_clock::time_point when) {
    const auto now = std::chrono::steady_clock::now();
    if (when > now)
        Sleep(static_cast<DWORD>(std::chrono::duration_cast<std::chrono::milliseconds>(when - now).count()));
}

#else

using Mutex = std::mutex;
using Thread = std::thread;
inline void sleepUntil(std::chrono::steady_clock::time_point when) { std::this_thread::sleep_until(when); }

#endif

// RAII lock that works with either Mutex type.
class Lock {
public:
    explicit Lock(Mutex& mutex) : mutex_(mutex) { mutex_.lock(); }
    ~Lock() { mutex_.unlock(); }
    Lock(const Lock&) = delete;
    Lock& operator=(const Lock&) = delete;
private:
    Mutex& mutex_;
};

} // namespace csopesy
