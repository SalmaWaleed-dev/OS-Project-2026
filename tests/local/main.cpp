#include "local/LocalChatSession.h"
#include "local/IpcNames.h"
#include "local/queue/CircularQueue.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <future>
#include <iostream>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace nexora;
using namespace std::chrono_literals;

namespace {
#define CHECK(expr) do { if (!(expr)) throw std::runtime_error( \
    std::string("line ") + std::to_string(__LINE__) + ": " #expr); } while (false)
using Clock = std::chrono::steady_clock;

void must(const Result& result) {
    if (!result) throw std::runtime_error(result.message + " (" + result.detail + ")");
}

template<class Test>
void eventually(Test ok, std::chrono::milliseconds timeout = 8000ms) {
    const auto until = Clock::now() + timeout;
    while (!ok()) {
        if (Clock::now() >= until) throw std::runtime_error("Timed out waiting for IPC observation");
        std::this_thread::sleep_for(8ms);
    }
}

// No external runner, shell, temporary files or fixed room names. Reap on every exit path.
class Child {
public:
    Child(std::string mode, std::string room) {
#ifdef _WIN32
        wchar_t module[32768]{};
        CHECK(GetModuleFileNameW(nullptr, module, 32768) > 0);
        auto cmd = L"\"" + std::wstring(module) + L"\" " + wideName(mode) + L" " + wideName(room);
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        CHECK(CreateProcessW(module, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr,
                             &startup, &process));
        CloseHandle(process.hThread);
        handle_ = process.hProcess;
#else
        char program[] = "/proc/self/exe";
        char* argv[] = {program, mode.data(), room.data(), nullptr};
        CHECK(posix_spawn(&pid_, program, nullptr, nullptr, argv, environ) == 0);
#endif
    }
    Child(const Child&) = delete;
    Child& operator=(const Child&) = delete;
    ~Child() {
#ifdef _WIN32
        if (WaitForSingleObject(handle_, 0) == WAIT_TIMEOUT) {
            TerminateProcess(handle_, 99);
            WaitForSingleObject(handle_, 2000);
        }
        CloseHandle(handle_);
#else
        if (pid_ > 0) {
            kill(pid_, SIGKILL);
            while (waitpid(pid_, nullptr, 0) < 0 && errno == EINTR) {}
        }
#endif
    }
    void check() {
#ifdef _WIN32
        CHECK(WaitForSingleObject(handle_, 10000) == WAIT_OBJECT_0);
        DWORD code;
        CHECK(GetExitCodeProcess(handle_, &code) && code == 0);
#else
        int status = 0;
        eventually([&] {
            const auto result = waitpid(pid_, &status, WNOHANG);
            CHECK(result >= 0 || errno == EINTR);
            if (result != pid_) return false;
            pid_ = -1;
            return true;
        });
        CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
#endif
    }
private:
#ifdef _WIN32
    HANDLE handle_{};
#else
    pid_t pid_ = -1;
#endif
};

struct Inbox {
    std::mutex mutex;
    std::vector<Message> messages;
    UserList users;
    std::atomic_size_t count{}, members{}, commits{};
    std::atomic_uint64_t lastAccepted{};
    std::atomic<ErrorCode> ended{ErrorCode::None};

    Callbacks callbacks() {
        Callbacks cb;
        cb.onMessage = [this](Message m) {
            std::lock_guard<std::mutex> lock(mutex);
            messages.push_back(std::move(m));
            count = messages.size();
        };
        cb.onUsers = [this](UserList list) {
            std::lock_guard<std::mutex> lock(mutex);
            users = std::move(list);
            members = users.size();
        };
        cb.onSendResult = [this](uint64_t id, Result r) {
            if (r) {
                lastAccepted = id;
                ++commits;
            }
        };
        cb.onEnded = [this](Result r) { ended = r.code; };
        return cb;
    }

    std::vector<Message> copy() {
        std::lock_guard<std::mutex> lock(mutex);
        return messages;
    }
};

void queueCases() {
    SharedData data{};
    data.queue.nextMessageId = 1;
    data.activeUsers = 2;
    for (unsigned i = 0; i < 2; ++i) {
        data.users[i].active = 1;
        data.users[i].userId = i + 1;
        data.users[i].username[0] = static_cast<char>('A' + i);
    }
    CircularQueue q(data);
    CHECK(q.isEmpty());
    std::vector<Message> batch;
    must(q.readUnreadMessages(1, batch));
    CHECK(batch.empty());
    CHECK(q.enqueue(2, std::string(256, 'x')).code == ErrorCode::InvalidInput);
    CHECK(q.enqueue(2, std::string("a\0b", 3)).code == ErrorCode::InvalidInput);
    for (int n = 0; n < 4; ++n) {
        for (int i = 0; i < QueueCapacity; ++i) must(q.enqueue(1, std::string(255, 'x')));
        CHECK(q.isFull());
        must(q.readUnreadMessages(1, batch));
        CHECK(batch.size() == QueueCapacity);
        must(q.readUnreadMessages(1, batch));
        CHECK(batch.empty());
        CHECK(q.enqueue(2, "Wait for me").code == ErrorCode::QueueFull);
        must(q.readUnreadMessages(2, batch));
        CHECK(batch.size() == QueueCapacity && q.isEmpty());
        for (size_t i = 0; i < batch.size(); ++i) {
            CHECK(batch[i].messageId == n * QueueCapacity + i + 1);
            CHECK(batch[i].senderId == 1 && batch[i].text.size() == 255);
        }
    }
    must(q.enqueue(1, "retained"));
    must(q.readUnreadMessages(1, batch));
    CHECK(q.size() == 1);
    data.users[1].active = 0;
    q.reclaimConsumedMessages();
    CHECK(q.isEmpty());
    data.queue.nextMessageId = UINT64_MAX;
    CHECK(!q.enqueue(1, "wrap"));
}

void layoutCases() {
    const auto room = generateRoomId();
    Semaphore lock;
    must(lock.create(ipcName(room, "Lock")));
    SemaphoreGuard guard(lock);
    CHECK(guard);
    SharedMemory mapping, second;
    must(mapping.create(room));
    auto& d = *mapping.getData();
    CHECK(second.open(room).code == ErrorCode::RoomNotFound); // not ready
    MessageNotifier notifier;
    ProcessManager manager;
    must(manager.registerUser(d, "host", UserRole::Host, ProcessManager::currentProcess(), room, notifier));
    CHECK(!second.create(room));
    CHECK(d.activeUsers == 1 && d.initialized);
    must(second.open(room));
    CHECK(!second.isHost() && second.getData()->hostProcessId == d.hostProcessId);
    second.close();
    ++d.version;
    CHECK(second.open(room).code == ErrorCode::ProtocolError);
    --d.version;
    --d.layoutSize;
    CHECK(second.open(room).code == ErrorCode::ProtocolError);
    ++d.layoutSize;
    d.queue.head = QueueCapacity;
    CHECK(!mapping.validateMemoryLocked());
    d.queue.head = 0;
    must(CircularQueue(d).enqueue(1, "hello"));
    auto& msg = d.queue.messages[0];
    std::memset(msg.text, 'x', sizeof(msg.text));
    CHECK(!mapping.validateMemoryLocked());
    msg.text[255] = 0;
    must(mapping.validateMemoryLocked());
    auto stale = ProcessManager::snapshotLocked(d);
    stale[0].dead = true;
    ++stale[0].key.generation;
    Recipients removed{};
    CHECK(!ProcessManager::removeInactiveProcesses(d, stale, removed));
    CHECK(d.activeUsers == 1);
}

void joinDuringInitialization() {
    const auto room = generateRoomId();
    const auto identity = ProcessManager::currentProcess();
    Semaphore lock;
    must(lock.create(ipcName(room, "Lock")));
    SharedMemory mapping;
    ProcessManager host;
    MessageNotifier hostEvent;
    Inbox box;
    std::promise<void> connecting;
    auto started = connecting.get_future();
    LocalChatSession guest;
    auto callbacks = box.callbacks();
    callbacks.onStatus = [&](ConnectionStatus status) {
        if (status == ConnectionStatus::Connecting) connecting.set_value();
    };
    guest.setCallbacks(std::move(callbacks));
    std::future<Result> join;
    {
        SemaphoreGuard startup(lock);
        CHECK(startup);
        must(mapping.create(room));
        auto& data = *mapping.getData();
        CHECK(!data.initialized);
        // Coordinate on the actual join attempt, independently of worker scheduling.
        join = std::async(std::launch::async, [&] { return guest.joinRoom("guest", room); });
        CHECK(started.wait_for(2s) == std::future_status::ready);
        CHECK(join.wait_for(100ms) == std::future_status::timeout);
        CHECK(data.activeUsers == 0 && box.members == 0);
        must(host.registerUser(data, "host", UserRole::Host, identity, room, hostEvent));
        CHECK(data.initialized && data.activeUsers == 1);
        CHECK(join.wait_for(0ms) == std::future_status::timeout);
    }
    CHECK(join.wait_for(2s) == std::future_status::ready);
    must(join.get());
    eventually([&] { return box.members == 2; });
    CHECK(guest.getUserId() == 2 && guest.isConnected());
    guest.disconnect();
    SemaphoreGuard teardown(lock);
    CHECK(teardown);
    must(mapping.validateMemoryLocked());
    CHECK(mapping.getData()->activeUsers == 1);
    host.unregisterUser(*mapping.getData());
}

void timeoutCases() {
    const auto room = generateRoomId();
    Semaphore lock, contender;
    const auto key = ipcName(room, "Lock");
    must(lock.create(key));
    must(contender.open(key));
    must(lock.wait());
    {
        SemaphoreGuard failed(contender, 25);
        CHECK(!failed && failed.result().code == ErrorCode::Timeout);
    }
    CHECK(contender.wait(25).code == ErrorCode::Timeout);
    auto cancel = std::make_shared<std::atomic_bool>(false);
    auto join = std::async(std::launch::async, [&] {
        LocalChatSession guest;
        return guest.joinRoom("guest", room, cancel);
    });
    std::this_thread::sleep_for(75ms);
    *cancel = true;
    CHECK(join.wait_for(1500ms) == std::future_status::ready);
    CHECK(join.get().code == ErrorCode::Cancelled);
    must(lock.signal());
    SemaphoreGuard again(contender);
    CHECK(again);
}

void sessions() {
    Inbox hostBox, guestBox;
    LocalChatSession host, guest;
    host.setCallbacks(hostBox.callbacks());
    guest.setCallbacks(guestBox.callbacks());
    const auto room = generateRoomId();
    CHECK(!host.hostRoom(" ", room));
    CHECK(!host.hostRoom("x", "not/a/room"));
    CHECK(guest.joinRoom("x", room).code == ErrorCode::RoomNotFound);
    must(host.hostRoom("  Host  ", room));
    CHECK(host.getUserId() == 1 && host.getRoomId() == room);
    CHECK(!guest.hostRoom("second", room));
    CHECK(guest.joinRoom(" Host ", room).code == ErrorCode::DuplicateUsername);
    must(host.sendMessage("history", 101));
    CHECK(hostBox.lastAccepted == 101);
    must(guest.joinRoom("host", room));
    eventually([&] { return hostBox.members == 2 && guestBox.members == 2; });
    {
        std::lock_guard<std::mutex> guard(guestBox.mutex);
        CHECK(guestBox.users.at(0).role == UserRole::Host);
        CHECK(guestBox.users.at(0).username == "Host");
        CHECK(guestBox.users.at(1).role == UserRole::Join);
    }
    CHECK(!guest.sendMessage("  "));
    must(guest.sendMessage(u8"مرحبا 🌍", 202));
    eventually([&] { return hostBox.count >= 2 && guestBox.count > 0; });
    CHECK(hostBox.count == 2 && guestBox.count == 1 && guestBox.lastAccepted == 202);
    CHECK(guestBox.copy()[0].messageId == 2 && guestBox.copy()[0].text == u8"مرحبا 🌍");
    CHECK(hostBox.copy()[1].senderId == guest.getUserId());
    {
        std::array<LocalChatSession, MaxUsers - 2> guests;
        for (size_t i = 0; i < guests.size(); ++i)
            must(guests[i].joinRoom("name" + std::to_string(i), room));
        eventually([&] { return hostBox.members == MaxUsers; });
        LocalChatSession excess;
        CHECK(excess.joinRoom("excess", room).code == ErrorCode::RoomFull);
    }
    guest.disconnect();
    eventually([&] { return hostBox.members == 1; });
    must(host.sendMessage("still here"));
    eventually([&] { return hostBox.count == 3; });
    host.disconnect();
    for (int i = 0; i < 10; ++i) {
        must(host.hostRoom("owner", room));
        must(guest.joinRoom("guest", room));
        guest.disconnect();
        host.disconnect();
        CHECK(guest.joinRoom("guest", room).code == ErrorCode::RoomNotFound);
    }
}

void missedEvents() {
    Inbox box;
    LocalChatSession host;
    host.setCallbacks(box.callbacks());
    const auto room = generateRoomId();
    must(host.hostRoom("host", room));
    eventually([&] { return box.members == 1; });
    Semaphore lock;
    must(lock.open(ipcName(room, "Lock")));
    SharedMemory map;
    Recipients targets{};
    {
        SemaphoreGuard guard(lock);
        CHECK(guard);
        must(map.open(room));
        auto& data = *map.getData();
        CircularQueue q(data);
        for (int i = 0; i < 12; ++i) must(q.enqueue(1, "coalesce"));
        targets = MessageNotifier::snapshotLocked(data);
    }
    MessageNotifier::notifyUsers(room, targets);
    eventually([&] { return box.count == 12; });
    {
        SemaphoreGuard guard(lock);
        CHECK(guard);
        must(CircularQueue(*map.getData()).enqueue(1, "no signal"));
    }
    CHECK(!MessageNotifier::notifyUser(room, {1000, 1}));
    eventually([&] { return box.count == 13; }, 2500ms);
    CHECK(box.copy().back().text == "no signal");
    Peers peers{};
    {
        SemaphoreGuard guard(lock);
        CHECK(guard);
        peers = ProcessManager::snapshotLocked(*map.getData());
    }
    ++peers[0].process.creation; // same PID, other process lifetime
    ProcessManager::probe(peers);
    CHECK(peers[0].dead);
    host.disconnect();
}

void slowReader() {
    // Register a live participant but never consume messages on its behalf.
    // Its event is intentionally lost after publication.
    Inbox box;
    LocalChatSession host;
    host.setCallbacks(box.callbacks());
    const auto room = generateRoomId();
    must(host.hostRoom("host", room));
    Semaphore lock;
    must(lock.open(ipcName(room, "Lock")));
    SharedMemory mapping;
    ProcessManager slow;
    MessageNotifier event;
    const auto self = ProcessManager::currentProcess();
    {
        SemaphoreGuard guard(lock);
        CHECK(guard);
        must(mapping.open(room));
        must(slow.registerUser(*mapping.getData(), "slow", UserRole::Join, self, room, event));
    }
    event.close();
    for (unsigned i = 1; i <= QueueCapacity; ++i) must(host.sendMessage(std::to_string(i), i));
    eventually([&] { return box.count == QueueCapacity; });
    CHECK(host.sendMessage("too early", QueueCapacity + 1).code == ErrorCode::QueueFull);
    CHECK(box.commits == QueueCapacity && box.lastAccepted == QueueCapacity);
    {
        SemaphoreGuard guard(lock);
        CHECK(guard);
        must(mapping.validateMemoryLocked());
        auto& data = *mapping.getData();
        CHECK(data.queue.count == QueueCapacity);
        CHECK(data.queue.messages[data.queue.head].messageId == 1);
        slow.unregisterUser(data);
        CHECK(data.queue.count == 0);
    }
    must(host.sendMessage("retry", QueueCapacity + 1));
    eventually([&] { return box.count == QueueCapacity + 1; });
    CHECK(box.copy().back().messageId == QueueCapacity + 1 && host.isConnected());
    host.disconnect();
}

void sendWithRetry(LocalChatSession& client, const std::string& message) {
    eventually([&] {
        const auto result = client.sendMessage(message);
        if (result.code == ErrorCode::QueueFull) return false;
        must(result);
        return true;
    });
}

void exchange(LocalChatSession& client, Inbox& box) {
    constexpr int participants = 4, each = 35, total = participants * each;
    eventually([&] { return box.members == participants; });
    for (int i = 0; i < each; ++i) sendWithRetry(client, std::to_string(i));
    eventually([&] { return box.count >= total; });
    std::string order;
    std::map<uint32_t, int> sequences;
    const auto messages = box.copy();
    for (unsigned i = 0; i < total; ++i) {
        const auto& m = messages[i];
        CHECK(m.messageId == i + 1 && m.senderId > 0 && m.senderId <= participants);
        CHECK(m.text == std::to_string(sequences[m.senderId]++));
        order += std::to_string(m.senderId);
    }
    CHECK(sequences.size() == participants);
    for (const auto& row : sequences) CHECK(row.second == each);
    // Every participant publishes the complete sender sequence it observed. Comparing
    // equal sequence strings and per-sender indices checks exact global order.
    sendWithRetry(client, order);
    eventually([&] { return box.count >= total + participants; });
    const auto all = box.copy();
    CHECK(all.size() == total + participants && box.commits == each + 1);
    for (size_t i = total; i < all.size(); ++i)
        CHECK(all[i].messageId == i + 1 && all[i].text == order);
}

int childMain(const std::string& mode, const std::string& room) {
    if (mode == "stuck") {
        Semaphore lock;
        must(lock.open(ipcName(room, "Lock")));
        must(lock.wait());
        std::_Exit(0); // Deliberately abandon a binary semaphore.
    }
    Inbox box;
    LocalChatSession peer;
    auto callbacks = box.callbacks();
    const bool abrupt = mode == "deadHost" || mode == "deadGuest";
    if (abrupt) callbacks.onMessage = [](Message) { std::_Exit(0); };
    peer.setCallbacks(std::move(callbacks));
    if (mode == "deadHost" || mode == "host") must(peer.hostRoom("host", room));
    else must(peer.joinRoom(mode, room));
    if (mode.find("peer") == 0) exchange(peer, box);
    else eventually([&] { return box.count > 0; });
    peer.disconnect();
    return 0;
}

void multiprocess() {
    const auto room = generateRoomId();
    Inbox box;
    LocalChatSession host;
    host.setCallbacks(box.callbacks());
    must(host.hostRoom("host", room));
    Child first("peer1", room), second("peer2", room), third("peer3", room);
    exchange(host, box);
    first.check();
    second.check();
    third.check();
    eventually([&] { return box.members == 1; });
    host.disconnect();
}

void guestDeath() {
    const auto room = generateRoomId();
    Inbox box;
    LocalChatSession host;
    host.setCallbacks(box.callbacks());
    must(host.hostRoom("host", room));
    Child dead("deadGuest", room);
    eventually([&] { return box.members == 2; });
    must(host.sendMessage("exit now"));
    dead.check();
    eventually([&] { return box.members == 1; });
    LocalChatSession replacement;
    must(replacement.joinRoom("deadGuest", room));
    replacement.disconnect();
    CHECK(host.isConnected());
    host.disconnect();
}

void hostExit(const std::string& mode) {
    const auto room = generateRoomId();
    Child owner(mode, room);
    Inbox box;
    LocalChatSession guest;
    guest.setCallbacks(box.callbacks());
    eventually([&] {
        auto r = guest.joinRoom("guest", room);
        if (r.code == ErrorCode::RoomNotFound) return false;
        must(r);
        return true;
    });
    must(guest.sendMessage("exit now"));
    owner.check();
    eventually([&] { return box.ended == ErrorCode::RoomClosed; });
    CHECK(!guest.isConnected() && !guest.sendMessage("too late"));
    guest.disconnect();
}

void abandonedLock() {
    Inbox box;
    LocalChatSession host;
    host.setCallbacks(box.callbacks());
    const auto room = generateRoomId();
    must(host.hostRoom("host", room));
    Child stuck("stuck", room);
    stuck.check();
    const auto start = Clock::now();
    eventually([&] { return box.ended == ErrorCode::Timeout; });
    CHECK(!host.isConnected());
    Semaphore check;
    must(check.open(ipcName(room, "Lock")));
    CHECK(check.wait(20).code == ErrorCode::Timeout);
    host.disconnect();
    CHECK(Clock::now() - start < 8s);
}
}

int main(int argc, char** argv) {
    try {
        if (argc == 3) return childMain(argv[1], argv[2]);
        queueCases();
        layoutCases();
        joinDuringInitialization();
        timeoutCases();
        std::cout << "PASS queue, ABI, locking and cancellation" << std::endl;
        sessions();
        missedEvents();
        slowReader();
        std::cout << "PASS membership, history, lifecycle and missed notifications" << std::endl;
        multiprocess();
        std::cout << "PASS four processes, 144 ordered broadcasts per process" << std::endl;
        guestDeath();
        hostExit("host");
        hostExit("deadHost");
        std::cout << "PASS normal and abrupt process exits" << std::endl;
        abandonedLock();
        std::cout << "PASS bounded failure after lock abandonment" << std::endl;
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL " << (argc > 1 ? argv[1] : "local") << ": " << ex.what() << std::endl;
        return 1;
    }
}
