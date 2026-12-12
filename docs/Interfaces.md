# Interfaces and ownership

All types live in `nexora`. Public headers in `src/common` use standard C++17 types. The Qt bridge includes `integration/QtTypes.h`. Call `registerMetaTypes()` before constructing the main window. This registers the page, system, role, connection and message enums plus `SessionConfig`, `Message`, `UserInfo` and `UserList`.

## Common values

| Value | Contract |
|---|---|
| `UserInfo` | `uint32_t userId`, UTF-8 `std::string username`, `UserRole role`, `bool isOnline` |
| `UserList` | `std::vector<UserInfo>`, the complete authoritative snapshot |
| `Message` | `uint64_t messageId`, `uint32_t senderId`, UTF-8 strings `senderName` and `text`, `int64_t timestamp` in UTC seconds, `MessageType type` |
| `Result` | `ErrorCode code`, `std::string message` for presentation and `std::string detail` for diagnostics. Explicit boolean conversion tests for success. |
| `CancelToken` | `std::shared_ptr<std::atomic_bool>` shared by the owner and native connection attempt |
| `SessionConfig` | `ChatSystem system`, `UserRole role`, `QString username`, `QString serverIp`, `int port`, `QString roomId`, in that order |

## Native to worker

Set `Callbacks` before opening a transport. Each optional field is a `std::function<void(...)>` and takes its arguments by value. Callbacks can run on worker or receiver threads. They must return promptly, avoid throwing and never stop or destroy the transport synchronously. The native caller releases data locks before dispatch. The bridge queues owned values to its worker. It derives lifecycle status and identity from start results and native getters instead of relying on the timing of status callbacks.

| Field | Arguments | Meaning |
|---|---|---|
| `onMessage` | `Message` | One received item, including an echo to its sender |
| `onUsers` | `UserList` | Replace the displayed list |
| `onStatus` | `ConnectionStatus` | Native lifecycle notice |
| `onError` | `Result` | Operational error |
| `onCurrentUser` | `UserInfo` | Accepted identity |
| `onEnded` | `Result` | Unexpected end, including room closure |
| `onSendResult` | `uint64_t requestId, Result` | Server acknowledgement or IPC commit. An immediate failure is returned directly by `sendMessage`. |

For network hosting, the worker owns a `TcpServer` and a `TcpClient`. It starts the server, obtains its one-use token, and opens an IPv4 loopback client. Guests own only a client. The token never enters a Qt signal. For local hosting, the worker creates a random room ID and passes it to `LocalChatSession`. A local guest supplies the existing ID. The local path never enumerates network interfaces.

The following native methods form the worker boundary. One owner serializes lifecycle and send calls. The receiver delivers independently. Call `disconnect()` before reusing a client or local session. The room ID reference is valid only while its session owns that room.

```cpp
// TcpServer
Result start(int port);
Result startEphemeral();  // Tests only
int getPort() const;
std::string hostToken() const;
void stop();

// TcpClient
Result connectToServer(std::string ip, int port, std::string username,
                       std::string hostToken = {}, CancelToken cancel = {});
uint32_t getClientId() const;
ConnectionStatus getStatus() const;

// LocalChatSession
Result hostRoom(std::string username, std::string roomId, CancelToken cancel = {});
Result joinRoom(std::string username, std::string roomId, CancelToken cancel = {});
uint32_t getUserId() const;
const std::string& getRoomId() const;

// Both TcpClient and LocalChatSession
void setCallbacks(Callbacks callbacks);
Result sendMessage(std::string text, uint64_t requestId = 0);
bool isConnected() const;
void disconnect();
```

## Controller API

Both `NetworkChatController(QObject *parent = nullptr)` and `LocalChatController(QObject *parent = nullptr)` implement `IChatController` through `ThreadedChatController`. The shared implementation in `IChatController.cpp` holds all main-thread state. Each concrete controller fixes the transport even if handed an inconsistent `SessionConfig::system`.

| Public method | Behavior |
|---|---|
| `void startSession(SessionConfig config)` | Start only while disconnected. Create a fresh worker, generation and cancellation token. |
| `void sendMessage(QString text)` | Serialize one outstanding request. Extra clicks while pending are ignored. |
| `void disconnectSession()` | Set the token immediately and queue worker shutdown. Repeated calls are safe. |
| `bool isConnected() const`, `ConnectionStatus status() const` | Read cached state without native calls. |
| `quint32 getCurrentUserId() const` | Accepted user ID, or zero without an identity. |
| `QStringList endpoints() const`, `bool localOnly() const` | For a TCP host, non-loopback IPv4 candidates on running interfaces with private ranges first. With no candidates the list contains a loopback endpoint and `localOnly()` is true. A TCP guest retains the selected endpoint. Local IPC has an empty list. Adapter availability cannot guarantee reachability through a firewall. |

Signals are emitted on the GUI thread.

* `connectionStatusChanged(ConnectionStatus)` announces connecting, connected, disconnecting, error or disconnected.
* Success publishes `currentUserUpdated(UserInfo)`, `roomInfoUpdated(QString)` with the first endpoint or room ID, connected status and `sessionStarted()` in that order. Native callbacks are queued even if made synchronously during start. The worker processes them after publishing readiness.
* `messageReceived(Message)` and `usersUpdated(UserList)` carry copied transport data. Display only `messageReceived` as a bubble.
* `sendAccepted(quint64 requestId)` releases the pending draft after a matching echo for TCP or a successful enqueue for IPC. It makes no claim about other readers. `sendRejected(quint64 requestId, QString reason)` preserves a rejected draft. A ten-second TCP acknowledgement timeout ends the session with uncertain delivery, without resending. Teardown cancels any remaining pending action.
* `errorOccurred(QString)` carries a user-facing issue. An unexpected terminal error or start failure reports the error before `sessionEnded()`. Explicit cancellation is quiet. Each started attempt ends exactly once after native teardown and thread completion.

## Thread lifetime

`SessionWorker(SessionConfig, CancelToken)` moves to a dedicated `QThread`. Queued `start()`, `send(quint64, QString)` and `stop()` execute there. Receiver callbacks post to the worker context, which remains valid until native shutdown joins those receivers. Finishing first disables delivery, then stops the owned server and disconnects the relevant transport. Native objects are released before the worker exits its event loop. Qt schedules the worker and thread for deletion on their owning threads. The GUI keeps no callable native pointer, checks both generation and live status before forwarding data, and never waits synchronously for a thread. The window defers closure until the session has ended.

## Navigation

Construct `NavigationController(QStackedWidget *stack, QObject *parent = nullptr)` with pages in `Page` enum order, Home, Setup, Chat, About and Settings. The stack owns its widgets. `currentPage()`, `selectedSystem()`, `isActive()` and `isConnecting()` are local reads.

* `navigateTo(Page)`, `openNetworkSetup()`, `openLocalSetup()`, `goHome()` and `goBack()` request a change. Only `openChat()` enters Chat after successful start. `pageChanged(Page)` and `selectedSystemChanged(ChatSystem)` announce committed choices.
* `setConnecting(bool)` marks a pending attempt. Navigation during startup emits `cancellationRequired()`. During chat it emits `disconnectConfirmationRequired()`. Use `cancelNavigation()` to stay, or call the controller's `disconnectSession()` to leave.
* Call navigation's `sessionEnded()` once from controller completion. It commits any pending destination, otherwise returns an ended chat to Setup. About and Settings retain up to 16 previous destinations, excluding ended chat sessions.

## Native library reference

The entry points above are sufficient to embed either transport. The following lower-level interfaces support tests and maintenance. Each block groups members by their declaring class. Consult [NetworkProtocol.md](NetworkProtocol.md) and [SharedMemoryLayout.md](SharedMemoryLayout.md) for wire and layout contracts.

### Common validation

These functions are declared in `common/Constants.h`. UTF-8 validation also excludes NUL. Usernames are trimmed before checking the byte limit, while message whitespace is retained.

```cpp
std::string trim(const std::string& value);
bool validUtf8(const std::string& value);
Result validateUsername(const std::string& name);
Result validateMessage(const std::string& text);
Result validatePort(int port);
Result validateIPv4(const std::string& ip);
Result validateRoomId(const std::string& id);
std::string generateRoomId();
```

### TCP server, registry and thread ownership

`WinsockRuntime` precedes owned sockets in declaration order, so its destructor runs last. A `net::UniqueSocket` owns the OS handle until moved, released or reset. The server owns handlers. Handlers and registry snapshots share each `ClientConnection` through `ConnectionPtr`. The connection serializes writes, permits shutdown to interrupt receive, and waits until the final owner disappears to close the socket.

```cpp
// WinsockRuntime
const Result& status() const;

// net::UniqueSocket
explicit UniqueSocket(Socket handle = Invalid);
Socket get() const;
Socket release();
void reset(Socket handle = Invalid);

// TcpServer, in addition to the lifecycle methods above
bool isRunning() const;
size_t getClientCount() const;
UserList getOnlineUsers() const;
Result broadcastMessage(uint32_t senderId, const std::string& text, uint64_t requestId);

// ClientManager
Result add(const ConnectionPtr&, const std::string& name, UserRole);
bool remove(uint32_t id);
ConnectionPtr find(uint32_t id) const;
UserList getOnlineUsers() const;
std::vector<ConnectionPtr> getConnectionsSnapshot() const;
size_t count() const;
void clear();

// ClientConnection
ClientConnection(net::UniqueSocket socket, bool loopback);
net::Socket socket() const;
bool loopback() const;
bool stopped() const;
const CancelToken& stopToken() const;
void requestStop();
bool send(const NetworkProtocol::Packet& packet, int timeoutMs = 400);

// ClientHandler
ClientHandler(TcpServer& server, ConnectionPtr connection);
void start();

// ReceiverThread
using OnPacket = std::function<Result(NetworkProtocol::Packet)>;
using OnDisconnect = std::function<void(Result)>;
void start(net::Socket socket, OnPacket onPacket, OnDisconnect onDisconnect);

// Both ClientHandler and ReceiverThread
void requestStop();
void join();
bool isRunning() const;
```

The handler supplies `senderId` from the registered connection when calling `broadcastMessage`. Application sends must use the client path so its pending request matches the echo. The receiver borrows the client's socket through `join()`. Only its owner requests shutdown and joins from outside the receiver.

### NetworkProtocol

These members are static. `Packet` contains `MessageType type`, `UserInfo user`, `std::string hostToken`, `Message message`, `uint64_t requestId`, `UserList users` and `Result error`. Use the typed builders for valid combinations. Each operation borrows the socket. A steady-clock deadline covers the frame. The infinite default for receive applies only while waiting for the first byte.

```cpp
static Packet joinRequest(std::string name, std::string token = {});
static Packet joinAccepted(UserInfo user);
static Packet joinRejected(Result error);
static Packet chatRequest(std::string text, uint64_t id);
static Packet chatMessage(Message message, uint64_t id);
static Packet userList(UserList users);
static Packet disconnect();
static Packet roomClosed();
static Packet error(Result reason, uint64_t id);
static Result validate(const Packet&);
static Result encode(const Packet&, std::string& payload);
static Result decode(const std::string& payload, Packet&);
static Result sendPacket(net::Socket s, const Packet&, net::Deadline deadline = net::after(),
                         const CancelToken& cancel = {});
static Result receivePacket(net::Socket s, Packet&, net::Deadline deadline = net::Deadline::max(),
                            const CancelToken& cancel = {});
static Result sendAll(net::Socket s, const char* data, size_t size, net::Deadline deadline,
                      const CancelToken& cancel = {});
static Result receiveAll(net::Socket s, char* data, size_t size, net::Deadline deadline,
                         const CancelToken& cancel = {});
```

### Local memory and queue

`SharedMemory` owns its mapped view. Every access to shared bytes, including open, creation, registry methods using a shared reference and the entire lifetime of a `CircularQueue` view, requires the room semaphore. Process identity probes run outside the lock. The registry verifies slot identity against its saved snapshot after reacquisition. The queue copies a reader's full batch to process-owned memory before updating its cursor.

```cpp
// SharedMemory
Result create(const std::string& roomId);
Result open(const std::string& roomId);
SharedData* getData() const;
bool isOpen() const;
bool isHost() const;
Result validateMemoryLocked() const;
void close();
static void unlinkAbandoned(const std::string& roomId);

// ProcessManager
static Identity currentProcess();
static Peers snapshotLocked(const SharedData& data);
static void probe(Peers& snapshot);
static bool removeInactiveProcesses(SharedData& data, const Peers& snapshot, Recipients& removed);
Result registerUser(SharedData& data, const std::string& username, UserRole role,
                    Identity process, const std::string& roomId, MessageNotifier& notifier);
void unregisterUser(SharedData& data) const;
static bool usernameExists(const SharedData& data, const std::string& username);
static uint32_t getActiveUserCount(const SharedData& data);
static UserList getActiveUsers(const SharedData& data);
uint32_t getCurrentUserId() const;
int getCurrentUserSlot() const;

// CircularQueue
explicit CircularQueue(SharedData& data);
Result enqueue(uint32_t userId, const std::string& text);
Result readUnreadMessages(uint32_t userId, std::vector<Message>& batch);
bool isEmpty() const;
bool isFull() const;
uint32_t size() const;
void reclaimConsumedMessages();
```

### Local synchronization

A `SemaphoreGuard` borrows the binary lock and releases it only if acquisition succeeded. Capture recipients under the lock, then notify after release. `EventKey` contains a user ID and generation, and `Recipients` holds up to ten keys. `Wake` distinguishes notification, health check, stop and failure. Stop and join the receiving thread before closing the notifier. The `unlinkAbandoned` methods clean names on Linux for demonstrably dead owners. Windows reclaims named objects after their last reference closes.

```cpp
// Semaphore
Result create(const std::string& name, int initial = 1, int maximum = 1);
Result open(const std::string& name);
Result wait(int timeoutMs = TimeoutMs, const CancelToken& cancel = {});
Result signal();
bool isValid() const;
void close();
static void unlinkAbandoned(const std::string& name);

// SemaphoreGuard
explicit SemaphoreGuard(Semaphore& lock, int timeoutMs = TimeoutMs, const CancelToken& cancel = {});
explicit operator bool() const;
const Result& result() const;

// MessageNotifier
Result createUserEvent(const std::string& roomId, uint32_t id, uint32_t generation);
static Recipients snapshotLocked(const SharedData& data);
static bool notifyUser(const std::string& roomId, EventKey key);
static void notifyUsers(const std::string& roomId, const Recipients& users) noexcept;
static void unlinkAbandoned(const std::string& roomId, EventKey key);
Wake waitForNotification(int timeoutMs);
void requestStop();
void close();
```
