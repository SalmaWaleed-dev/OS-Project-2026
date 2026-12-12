# Nexora architecture

A Nexora process owns a window and can participate in one room at a time. Each participant runs a separate instance. A network host runs an embedded TCP server and joins it with a real client. A local host creates an operating system mapping and joins it as the first reader. Subsequent participants use the same conversation UI in both systems. A room ends with its host.

## Reading the design

| Diagram | What to trace |
|---|---|
| [Application structure](diagrams/Overview.md) | Persistent rail, page stack, controller selection and native library boundaries |
| [Network room](diagrams/Network.md) | Loopback registration, remote guests, server ordering and handler ownership |
| [Local room](diagrams/Local.md) | Named objects, separate readers, event delivery and slot reclamation |
| [Thread lifecycle](diagrams/Lifecycle.md) | Startup, cancellation, receiver callbacks, asynchronous shutdown and navigation |
| [Send and receive](diagrams/Messages.md) | Draft handling, native acceptance, echoes, ordered delivery and failure |

The diagrams are editable Mermaid source in Markdown. [Interfaces](Interfaces.md) records signatures and ownership. [Network protocol](NetworkProtocol.md) and [shared memory layout](SharedMemoryLayout.md) specify the two independent data formats.

## Code boundaries

| CMake target | Source and responsibility | Dependencies |
|---|---|---|
| `nexora_common` | `src/common` supplies typed values, validation, results and cancellation. `src/platform/RoomId.cpp` implements random IDs. | Standard C++ and operating system randomness |
| `nexora_network` | `src/network` implements socket lifetime, framed JSON, the server registry, handlers, client and receiver. | Common, native sockets, threads, nlohmann/json |
| `nexora_local` | `src/local` implements the shared data layout, mapping, process registry, semaphore, queue and notifications. | Common, native IPC and threads |
| `nexora_integration` | `src/integration` owns controller state, Qt metatypes, session workers and navigation. | Both native libraries, Qt Widgets and Qt Network for address enumeration |
| `nexora_gui` | `src/gui` implements the window, pages, components, dialogs and visual helpers. | Integration and Qt Widgets |
| `Nexora` | `src/main.cpp` initializes Qt, the theme and metatypes, then enters the event loop. | GUI and embedded resources |

Neither native transport uses Qt. Only the network host enumerates network adapters. The local transport communicates through named OS objects. Windows uses Winsock2 for TCP, pagefile-backed mappings, a binary semaphore and auto-reset user events for local chat. Linux uses POSIX sockets, shared memory and named semaphores, including separate per-user wakeups. The TCP wire format is portable. The local layout requires compatible builds in the same OS session.

## Window and navigation

`MainWindow` owns the title bar, persistent sidebar, page stack and two controller objects. It routes composer submissions to one active controller. `NavigationController` retains the selected system and a short history for About and Settings. Home and Setup select the transport and role. The themed details dialog requests connection parameters when needed. The initial Setup highlight follows the reference, while the selected system remains in navigation state.

The initial submit marks Setup busy. The worker validates input and opens the selected backend. On success the controller publishes identity, room details and connected status before entering Chat. A local host sees the generated ID immediately. The chat header and footer reopen details. TCP hosts can choose a non-loopback adapter address. Where no suitable address exists, the dialog identifies loopback as local testing only. An advertised address still depends on appropriate routing and firewall policy.

A failed start retains the setup form and reports the error. Active navigation stores the destination until confirmation and teardown. Cancel clears that destination. Back during connection cancels the attempt. A close request during a session defers actual window closure until cleanup finishes. Unexpected closure returns Chat to Setup with the reason.

`QSettings` stores the last username and default port. Chat text stays in memory. The UI retains at most 300 bubbles and follows new messages only near the bottom. The explicit `--ui-preview` path supplies deterministic sample users and messages for screenshot comparison. Normal initialization opens no room and injects no sample data.

## Thread ownership and delivery

1. Widgets, navigation and controller facades stay on the GUI thread. Each accepted start creates a fresh `SessionWorker` on a `QThread` and a shared atomic cancellation token. Start, send and stop commands are queued. The token can interrupt native startup waits while a queued stop is still pending.
2. The worker owns the transport objects and serializes lifecycle operations. Native receive threads post copied values to the worker after releasing locks. This also handles callbacks fired during startup. The worker posts readiness before its event loop can deliver the first list or message.
3. The controller checks the generation and live state before forwarding events to widgets. It allows one pending send. Request IDs correlate a result with the draft. A bubble appears only through the receive path, including the sender's own echo. A TCP acknowledgement timeout ends the session with delivery unknown and no automatic retry.
4. The worker disables event delivery, stops the server if owned, disconnects the client or local session, joins native receivers and releases resources. Only then does the worker quit its Qt event loop. The GUI handles thread completion asynchronously, resets the current identity and completes the requested navigation. No widget waits for native I/O or joins a thread.

## Ordering and failure boundaries

### TCP

Each accepted connection has one handler. Registration, membership broadcasts and chat broadcasts share the server's ordering mutex. The order mutex may precede the registry mutex or a per-connection write mutex. Registry lookups and snapshots release their mutex before socket writes. Shutdown joins threads outside these locks. The connection remains alive through shared ownership until its users finish. Client sends serialize socket writes, and the separate pending-request mutex protects echo correlation. No pending-request lock spans a callback.

### Local IPC

One semaphore protects the entire map. Queue and registry helpers borrow a locked, validated view and never take a second lock. Process health checks snapshot identities, probe outside the lock and recheck the user ID, generation, PID and creation time before removing anyone. Exit detection requires positive evidence. Notification recipients are copied while locked and signaled after release. Receivers drain the queue on startup, on notification and on periodic checks. A slow reader can fill the 100-slot queue. New submissions then fail until enough readers advance or leave.

### Operational limits

Plain TCP assumes a trusted LAN. A single-use token establishes the host role during loopback registration. It supplies no account authentication or encryption. Idle TCP loss may remain undetected until the OS reports an error or a send times out. Local participants must trust one another. A process killed while holding a binary semaphore can strand the room. A timed-out session releases its own resources and requires a new room. There is no forced unlock, host migration, disk message archive or automatic resend.
