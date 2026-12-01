#include "memory.hpp"
#include "scheduler.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace csopesy {

MemoryManager::MemoryManager(std::uint32_t totalBytes, std::uint32_t frameBytes)
    : totalBytes_(totalBytes), frameBytes_(frameBytes == 0 ? 1 : frameBytes),
      physical_(totalBytes, 0), frames_(totalBytes / (frameBytes == 0 ? 1 : frameBytes)) {
    // Free list is a stack; push in reverse so frame 0 is used first.
    for (std::size_t i = frames_.size(); i-- > 0;) freeFrames_.push_back(i);
}

std::size_t MemoryManager::pagesFor(std::uint32_t memoryBytes, std::uint32_t frameBytes) {
    if (frameBytes == 0) return 0;
    return (static_cast<std::size_t>(memoryBytes) + frameBytes - 1) / frameBytes;
}

std::size_t MemoryManager::chooseVictim(const Process& requester) const {
    // FIFO: the frame that has been resident the longest. Frames of other processes
    // that are executing on a CPU core right now are skipped, so a running process
    // never loses a page in the middle of its time on the core.
    std::size_t victim = kNoFrame;
    std::uint64_t oldest = UINT64_MAX;
    for (std::size_t i = 0; i < frames_.size(); ++i) {
        const Process* owner = frames_[i].owner;
        if (!owner) continue;
        if (owner != &requester && owner->status == Status::Running) continue;
        if (frames_[i].loadedOrder < oldest) {
            oldest = frames_[i].loadedOrder;
            victim = i;
        }
    }
    return victim;
}

bool MemoryManager::canObtainFrame(const Process& process) const {
    return !freeFrames_.empty() || chooseVictim(process) != kNoFrame;
}

void MemoryManager::evict(std::size_t frame) {
    Frame& f = frames_[frame];
    Process& owner = *f.owner;
    owner.pageTable[f.page] = -1;
    StoredPage stored;
    stored.processName = owner.name;
    stored.bytes.assign(frameData(frame), frameData(frame) + frameBytes_);
    backingStore_[{owner.pid, f.page}] = std::move(stored);
    ++pagedOut_;
    dirty_ = true;
    f = Frame{};
    freeFrames_.push_back(frame);
}

std::size_t MemoryManager::ensureResident(Process& process, std::size_t page) {
    if (process.pageTable.empty())
        process.pageTable.assign(pagesFor(process.memorySize, frameBytes_), -1);
    if (process.pageTable[page] >= 0) return static_cast<std::size_t>(process.pageTable[page]);

    // Page fault: find a free frame, evicting a victim to the backing store if needed.
    ++process.pageFaults;
    if (freeFrames_.empty()) {
        std::size_t victim = chooseVictim(process);
        if (victim == kNoFrame) { // not reachable when the scheduler checks canObtainFrame first
            std::uint64_t oldest = UINT64_MAX;
            for (std::size_t i = 0; i < frames_.size(); ++i)
                if (frames_[i].owner && frames_[i].loadedOrder < oldest) { oldest = frames_[i].loadedOrder; victim = i; }
        }
        evict(victim);
    }
    const std::size_t frame = freeFrames_.back();
    freeFrames_.pop_back();

    std::uint8_t* data = frameData(frame);
    const auto it = backingStore_.find({process.pid, page});
    if (it != backingStore_.end()) {
        std::copy(it->second.bytes.begin(), it->second.bytes.end(), data);
        backingStore_.erase(it);
        dirty_ = true;
    } else {
        std::fill(data, data + frameBytes_, std::uint8_t{0}); // first touch: zero page
    }
    frames_[frame].owner = &process;
    frames_[frame].page = page;
    frames_[frame].loadedOrder = ++loadCounter_;
    process.pageTable[page] = static_cast<std::int32_t>(frame);
    ++pagedIn_;
    return frame;
}

std::uint8_t MemoryManager::readByte(Process& process, std::uint64_t address) {
    const std::size_t frame = ensureResident(process, static_cast<std::size_t>(address / frameBytes_));
    return frameData(frame)[address % frameBytes_];
}

void MemoryManager::writeByte(Process& process, std::uint64_t address, std::uint8_t value) {
    const std::size_t frame = ensureResident(process, static_cast<std::size_t>(address / frameBytes_));
    frameData(frame)[address % frameBytes_] = value;
}

std::uint8_t MemoryManager::peekByte(const Process& process, std::uint64_t address) const {
    const std::size_t page = static_cast<std::size_t>(address / frameBytes_);
    const std::size_t offset = static_cast<std::size_t>(address % frameBytes_);
    if (page < process.pageTable.size() && process.pageTable[page] >= 0)
        return physical_[static_cast<std::size_t>(process.pageTable[page]) * frameBytes_ + offset];
    const auto it = backingStore_.find({process.pid, page});
    if (it != backingStore_.end()) return it->second.bytes[offset];
    return 0;
}

void MemoryManager::release(Process& process) {
    for (std::size_t page = 0; page < process.pageTable.size(); ++page) {
        const auto frame = process.pageTable[page];
        if (frame >= 0) {
            frames_[static_cast<std::size_t>(frame)] = Frame{};
            freeFrames_.push_back(static_cast<std::size_t>(frame));
        }
        if (backingStore_.erase({process.pid, page})) dirty_ = true;
    }
    process.pageTable.clear();
}

std::size_t MemoryManager::residentPages(const Process& process) const {
    return static_cast<std::size_t>(std::count_if(process.pageTable.begin(), process.pageTable.end(),
                                                  [](std::int32_t f) { return f >= 0; }));
}

MemoryStats MemoryManager::stats() const {
    MemoryStats s;
    s.totalBytes = totalBytes_;
    s.frameBytes = frameBytes_;
    s.totalFrames = frames_.size();
    s.usedFrames = frames_.size() - freeFrames_.size();
    s.pagedIn = pagedIn_;
    s.pagedOut = pagedOut_;
    s.backingStorePages = backingStore_.size();
    return s;
}

bool MemoryManager::writeBackingStore(const std::string& path, std::uint64_t tick) {
    std::ofstream out(path, std::ios::trunc);
    if (!out) return false;
    out << "CSOPESY BACKING STORE\n"
        << "CPU tick: " << tick << '\n'
        << "Page size: " << frameBytes_ << " bytes\n"
        << "Pages stored: " << backingStore_.size() << '\n'
        << "Paged in: " << pagedIn_ << "   Paged out: " << pagedOut_ << '\n'
        << "Format: address: 16 bytes in hex (all-zero rows omitted)\n"
        << "===============================================\n";
    std::ostringstream body;
    body << std::hex << std::uppercase << std::setfill('0');
    for (const auto& entry : backingStore_) {
        const std::uint64_t base = static_cast<std::uint64_t>(entry.first.second) * frameBytes_;
        body << "[" << entry.second.processName << " | PID " << std::dec << entry.first.first
             << " | page " << entry.first.second << " | " << hexAddress(base) << " - "
             << hexAddress(base + frameBytes_ - 1) << "]\n" << std::hex;
        bool any = false;
        const auto& bytes = entry.second.bytes;
        for (std::size_t row = 0; row < bytes.size(); row += 16) {
            const auto end = std::min(bytes.size(), row + 16);
            if (std::all_of(bytes.begin() + static_cast<long>(row), bytes.begin() + static_cast<long>(end),
                            [](std::uint8_t b) { return b == 0; })) continue;
            any = true;
            body << "  0x" << std::setw(4) << (base + row) << ":";
            for (std::size_t i = row; i < end; ++i) body << ' ' << std::setw(2) << static_cast<int>(bytes[i]);
            body << '\n';
        }
        if (!any) body << "  (all zero)\n";
    }
    out << body.str();
    dirty_ = false;
    return out.good();
}

} // namespace csopesy
