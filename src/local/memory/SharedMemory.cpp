#include "SharedMemory.h"
#include "local/IpcNames.h"
#include <cstring>
#include <new>
#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#endif

namespace nexora {
Result SharedMemory::create(const std::string& roomId) {
    auto result = mapMemory(roomId, true);
    if (result) initializeMemoryLocked();
    return result;
}

Result SharedMemory::open(const std::string& roomId) {
    auto result = mapMemory(roomId, false);
    if (!result) return result;
    result = validateMemoryLocked();
    if (result && data_->roomClosed) result = localClosed();
    if (!result) close();
    return result;
}

Result SharedMemory::mapMemory(const std::string& roomId, bool create) {
    close();
    if (auto r = validateRoomId(roomId); !r) return r;
    const auto name = ipcName(roomId, "Memory");
#ifdef _WIN32
    const auto key = wideName(name);
    mapping_ = create ? CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                           0, sizeof(SharedData), key.c_str())
                      : OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, key.c_str());
    const auto error = GetLastError();
    if (!mapping_) {
        if (!create && error == ERROR_FILE_NOT_FOUND) return noLocalRoom();
        return ipcError(create ? "CreateFileMappingW" : "OpenFileMappingW", error);
    }
    if (create && error == ERROR_ALREADY_EXISTS) {
        close();
        return ipcError("CreateFileMappingW (room already exists)", error);
    }
    // Never request a zero-length view: the entire known ABI must fit.
    data_ = static_cast<SharedData*>(MapViewOfFile(mapping_, FILE_MAP_ALL_ACCESS, 0, 0,
                                                   sizeof(SharedData)));
    if (!data_) {
        const auto mapError = GetLastError();
        close();
        return ipcError("MapViewOfFile", mapError);
    }
#else
    name_ = name;
    const int fd = shm_open(name_.c_str(), O_RDWR | (create ? O_CREAT | O_EXCL : 0), 0600);
    if (fd < 0) {
        const int error = errno;
        return error == ENOENT ? noLocalRoom() : ipcError("shm_open", error);
    }
    struct stat info{};
    void* view = MAP_FAILED;
    const bool sized = create ? ftruncate(fd, sizeof(SharedData)) == 0
                              : fstat(fd, &info) == 0 && info.st_size == sizeof(SharedData);
    if (sized) view = mmap(nullptr, sizeof(SharedData), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    const int error = errno;
    ::close(fd);
    if (view == MAP_FAILED) {
        if (create) shm_unlink(name_.c_str());
        return !create && !sized ? invalidLayout() : ipcError("ftruncate/mmap", error);
    }
    data_ = static_cast<SharedData*>(view);
#endif
    owner_ = create;
    return {};
}

void SharedMemory::initializeMemoryLocked() {
    ::new (data_) SharedData{};
    data_->magic = SharedMagic;
    data_->version = ProtocolVersion;
    data_->layoutSize = sizeof(SharedData);
    data_->nextUserId = 1;
    data_->queue.nextMessageId = 1;
    // Register the host and its event before committing initialized.
}

namespace {
template<std::size_t N> bool goodText(const char (&buf)[N], bool name) {
    if (!std::memchr(buf, 0, N)) return false;
    const std::string text(buf);
    return name ? validateUsername(text) && trim(text) == text : bool(validateMessage(text));
}
}

Result SharedMemory::validateMemoryLocked() const {
    if (!data_) return noLocalRoom();
    const auto& d = *data_;
    if (d.magic != SharedMagic || d.version != ProtocolVersion || d.layoutSize != sizeof(d))
        return invalidLayout();
    if (!d.initialized) return Result::fail(ErrorCode::RoomNotFound, "The host is still starting the room.");
    if (d.initialized != 1 || d.roomClosed > 1 || !d.hostProcessId || d.nextUserId < 2 ||
        d.activeUsers > MaxUsers || d.activeUsers >= d.nextUserId) return invalidLayout();
    // Each published user increments revision once on entry and once on departure.
    const uint64_t registrations = d.nextUserId - 1;
    if (d.revision != 2 * registrations - d.activeUsers) return invalidLayout();

    const auto& q = d.queue;
    if (q.head >= QueueCapacity || q.tail >= QueueCapacity || q.count > QueueCapacity ||
        q.tail != (q.head + q.count) % QueueCapacity || q.nextMessageId <= q.count)
        return invalidLayout();
    const uint64_t oldest = q.nextMessageId - q.count;
    for (uint32_t k = 0; k < q.count; ++k) {
        const auto& m = q.messages[(q.head + k) % QueueCapacity];
        if (m.messageId != oldest + k || !m.senderId || m.senderId >= d.nextUserId ||
            m.timestamp < 0 || !goodText(m.senderName, true) || !goodText(m.text, false))
            return invalidLayout();
    }

    uint32_t count = 0, hosts = 0;
    for (int i = 0; i < MaxUsers; ++i) {
        const auto& u = d.users[i];
        if (!u.active) continue;
        if (u.active != 1 || u.isHost > 1 || !u.userId || u.userId >= d.nextUserId ||
            !u.processId || !u.processCreationTime || !u.generation ||
            u.lastReadMessageId < oldest - 1 || u.lastReadMessageId >= q.nextMessageId ||
            !goodText(u.username, true)) return invalidLayout();
        if ((u.userId == 1) != bool(u.isHost) ||
            (u.isHost && (i != 0 || u.processId != d.hostProcessId))) return invalidLayout();
        ++count;
        hosts += u.isHost;
        for (int j = 0; j < i; ++j) {
            const auto& v = d.users[j];
            if (v.active && (u.userId == v.userId || !std::strcmp(u.username, v.username)))
                return invalidLayout();
        }
    }
    if (count != d.activeUsers || hosts != (d.roomClosed ? 0U : 1U)) return invalidLayout();
    return {};
}

void SharedMemory::close() {
#ifdef _WIN32
    if (data_) UnmapViewOfFile(data_);
    if (mapping_) CloseHandle(mapping_);
    mapping_ = nullptr;
#else
    if (data_) munmap(data_, sizeof(SharedData));
    if (owner_) shm_unlink(name_.c_str());
    name_.clear();
#endif
    data_ = nullptr;
    owner_ = false;
}

void SharedMemory::unlinkAbandoned(const std::string& roomId) {
#ifdef _WIN32
    (void)roomId;
#else
    if (validateRoomId(roomId)) shm_unlink(ipcName(roomId, "Memory").c_str());
#endif
}
}
