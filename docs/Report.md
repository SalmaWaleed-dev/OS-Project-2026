# Nexora • Operating systems project report

## Objective

Nexora lets a group exchange text in a shared room. It demonstrates two ways for independent processes to communicate. Network Chat orders messages at an embedded TCP server. Local Chat coordinates readers of the same fixed-size memory mapping. A participant sees one conversation window and one identity for either transport. The host controls the room lifetime.

The implementation targets Windows 11 x64 and uses C++17, Qt 6 Widgets and CMake. It includes a Linux development port for exercising the concurrency algorithms. [The README](../README.md) lists exact kits, build steps, run commands, scope and privacy limitations.

## Responsibilities and design

| Area | Code | Responsibilities |
|---|---|---|
| P01 | [Server](../src/network/server) | Listener, admission, synchronized membership and globally ordered broadcasts |
| P02 | [Client](../src/network/client) and [threads](../src/network/threads) | Connection state, send correlation, handler and receiver lifetime |
| P01 and P02 | [Protocol](../src/network/protocol) | Length framing, UTF-8 JSON schema, limits, direction and deadlines |
| P03 | [Memory](../src/local/memory) | ABI, mapped view, membership slots, PID and process creation time |
| P04 | [Queue](../src/local/queue) and [synchronization](../src/local/synchronization) | Independent cursors, bounded semaphore waits, event notifications and stop signals |
| P03 and P04 | [Local session](../src/local/LocalChatSession.cpp) | Transactional startup, enqueue, receiver, liveness and teardown |
| P05 | [Integration](../src/integration), [GUI](../src/gui) and [build](../CMakeLists.txt) | Workers, signals, state transitions, accessible widgets, resources and test targets |

These labels define code ownership boundaries. See [overall architecture](diagrams/Overview.md), [lifecycle](diagrams/Lifecycle.md) and [send and receive diagrams](diagrams/Messages.md). The [interface reference](Interfaces.md) describes how to change a component without passing native handles to the UI.

## System A

Hosting opens the chosen port and connects the first user over loopback. The server accepts its single-use token once. Guests cannot set the Host role or provide their own sender identity. A handler checks the first frame before admission. Each frame has a four-byte network-order length and a strictly validated UTF-8 JSON object.

An ordering lock serializes registration, roster changes and chat ID assignment. A snapshot lets the registry lock go before any network write. Each connection serializes its own writes. A stalled write has a deadline. The handler leaves on shutdown or a failed frame and the server reaps it. A client correlates its request with the returned broadcast. A repeated submission while the composer is locked has no effect. This design keeps order clear for a maximum of ten participants. A slow write can briefly delay later broadcasts.

Read the [network diagram](diagrams/Network.md) and [wire specification](NetworkProtocol.md). This is unencrypted group chat for a trusted LAN. A user-chosen name provides no proof of identity. A silent network outage can remain undetected while TCP is idle.

## System B

The creator opens a named semaphore and pagefile-backed mapping. It creates its own event and commits a complete first slot before publishing readiness. Each reader has a slot generation, process identity and last consumed message ID. Under the same lock a sender first reclaims records consumed by every active reader. With room available it appends to the circular queue and advances the tail. When all 100 entries are still in use, the sender gets a rejection and retains the draft.

Each process waits for its own event, a stop signal or a periodic health check. The receiver copies all unread records before advancing its cursor. It releases the lock before calling the application. Coalesced signals are safe because progress comes from the cursor. A late join starts after the latest committed ID. Verified process death permits cleanup after rechecking the slot. Host death ends the room.

The [IPC diagram](diagrams/Local.md) and [layout contract](SharedMemoryLayout.md) detail the 33,664-byte mapping. A process lost inside the critical section can strand the semaphore. An acquisition timeout ends the affected session, leaving the other process's lock untouched. A new room is required.

## User interface and lifetime

The persistent navigation rail opens Home, Setup, Chat, About or Settings. Setup retains the selected system and requests connection details in a separate dialog. Validation uses byte counts in the same encoding as the transports. The window switches to Chat after identity and room details arrive. QSettings stores the username and default port. Conversation history stays in memory and is cleared on departure.

A Qt worker owns each session and runs off the GUI thread. It forwards copied snapshots and messages through queued signals. A generation guard filters old events. During a pending connection, Back or Close sets a cancellation token immediately. During chat, the host receives an explicit warning that confirming closes the room. Navigation and closure wait asynchronously for worker completion.

The original image supplied four separate states. The implementation uses real layout-managed and custom-painted controls, local artwork and selectable text. The [visual inventory](../design/Inventory.md) and [side-by-side images](screenshots/wine/comparison.png) show the resulting proportions. The source image did not identify a typeface. The application ships Lato and an emoji fallback. Font rendering, bubble dimensions and the glow around some elements still differ from the compressed image.

## Evaluation

Debug and Release builds on Linux and the corresponding Windows x64 builds under Wine each passed six CTest targets. Three concurrent TCP senders yielded 60 messages in identical order. Four independent local processes each observed 144 ordered broadcasts. A separate two-process Qt test exchanged messages through the local GUI. The suite also exercises cancellation, unsuccessful admission, slow readers, lock abandonment, draft retention, teardown and immediate reuse. Three native Linux suites passed under address and undefined-behavior sanitizers.

Testing exposed a delayed dialog-deletion guard that suppressed the next disconnect request, a race between TCP shutdown and the closure notification, and missing emoji on the test Windows runtime. Fixes clear guards on dialog completion, centralize room shutdown and use bundled glyphs when appropriate. The [test record](TestCases.md) contains commands, logs and the remaining manual checks. Native Windows 11, communication between two physical LAN devices, real multi-monitor DPI and extended handle profiling still need verification.

## Recording a live demonstration

Use a clean desktop and test names. Keep unrelated notifications and personal data out of the recording. Open two or three ordinary instances of the extracted application. Leave preview and capture options unset. Use a trusted private network or loopback. If using only one PC, identify the network exercise as loopback.

| Time | What to show |
|---|---|
| 0:00–0:25 | Show the offline profile, Home cards, Setup role selection, and validation of a blank username. |
| 0:25–1:10 | Host Network Chat as Ana. Open room details. Join a second window as Sam using the chosen port. Send a short message each way, use the emoji picker and point to the crown, count and one sender echo. |
| 1:10–1:35 | Cancel a guest disconnect. Leave, rejoin, then close the network host. Show the guest's closure notice. |
| 1:35–2:25 | Host Local Chat. Copy the generated ID, join from two processes on the same desktop and send messages. Demonstrate Shift+Enter and a long word. Compare the three rosters and bubble order. |
| 2:25–3:00 | Disconnect one guest and send again. Confirm the host's room-close prompt. Show the empty setup and saved settings, then the CTest results and architecture diagrams. |

Save the recording with its actual platform and run date. This is an editable report and recording guide. No pre-recorded demonstration is included.
