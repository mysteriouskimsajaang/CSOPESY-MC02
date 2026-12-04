#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace csopesy {

struct Process;

struct MemoryStats {
    std::uint32_t totalBytes = 0;
    std::uint32_t frameBytes = 0;
    std::size_t totalFrames = 0;
    std::size_t usedFrames = 0;
    std::uint64_t pagedIn = 0;
    std::uint64_t pagedOut = 0;
    std::size_t backingStorePages = 0;
};

// Demand-paging memory manager.
//
// Physical memory is one pre-allocated byte array split into equal frames
// (max-overall-mem / mem-per-frame). A process owns a virtual address space of
// memorySize bytes, divided into pages of the same size as a frame. Nothing is
// loaded when a process is created: the first time an instruction touches a
// page, a page fault loads it into a free frame. If no frame is free, the
// oldest loaded frame (FIFO replacement) is evicted to the backing store.
//
// Every byte access goes through readByte/writeByte, so an instruction can
// complete even when physical memory has a single frame.
class MemoryManager {
public:
    MemoryManager(std::uint32_t totalBytes, std::uint32_t frameBytes);

    static std::size_t pagesFor(std::uint32_t memoryBytes, std::uint32_t frameBytes);

    std::uint8_t readByte(Process& process, std::uint64_t address);
    void writeByte(Process& process, std::uint64_t address, std::uint8_t value);
    // Inspection without page faults (used by snapshots / process-smi).
    std::uint8_t peekByte(const Process& process, std::uint64_t address) const;
    // Frees all frames and backing-store pages of a finished process.
    void release(Process& process);
    std::size_t residentPages(const Process& process) const;
    // Number of physical frames that no process is using right now.
    std::size_t freeFrameCount() const { return freeFrames_.size(); }
    // True if the process can get at least one frame right now: it already holds one,
    // a frame is free, or a frame can be taken from a process that is not on a CPU core.
    bool canObtainFrame(const Process& process) const;

    MemoryStats stats() const;
    std::uint32_t frameBytes() const { return frameBytes_; }
    bool backingStoreDirty() const { return dirty_; }
    // Rewrites the backing-store text file with every paged-out page.
    bool writeBackingStore(const std::string& path, std::uint64_t tick);

private:
    struct Frame {
        Process* owner = nullptr;
        std::size_t page = 0;
        std::uint64_t loadedOrder = 0;
    };
    struct StoredPage {
        std::string processName;
        std::vector<std::uint8_t> bytes;
    };
    using PageKey = std::pair<unsigned long long, std::size_t>; // (pid, page)

    std::size_t ensureResident(Process& process, std::size_t page);
    std::size_t chooseVictim(const Process& requester) const;
    void evict(std::size_t frame);
    std::uint8_t* frameData(std::size_t frame) { return physical_.data() + frame * frameBytes_; }

    static constexpr std::size_t kNoFrame = static_cast<std::size_t>(-1);

    std::uint32_t totalBytes_;
    std::uint32_t frameBytes_;
    std::vector<std::uint8_t> physical_;
    std::vector<Frame> frames_;
    std::vector<std::size_t> freeFrames_;
    std::map<PageKey, StoredPage> backingStore_;
    std::uint64_t loadCounter_ = 0;
    std::uint64_t pagedIn_ = 0;
    std::uint64_t pagedOut_ = 0;
    bool dirty_ = true;
};

} // namespace csopesy
