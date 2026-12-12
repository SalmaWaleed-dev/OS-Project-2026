# Local chat shared memory, version 1

## Object lifetime and trust boundary

Local chat uses a pagefile-backed Windows mapping in the current logon session. All participants must be trusted and able to open the same named objects. A room ID selects a room and supplies no authentication or encryption. The host normally uses 6 OS-random bytes rendered as 12 uppercase hexadecimal characters. The API accepts 1–32 ASCII letters or digits. Names are case sensitive.

| Windows object | Purpose |
|---|---|
| `Local\Nexora_<roomId>_Memory` | `CreateFileMappingW(INVALID_HANDLE_VALUE, ...)` for host, `OpenFileMappingW` for guests. `MapViewOfFile` requests the full 33,664-byte layout. |
| `Local\Nexora_<roomId>_Lock` | A single named binary semaphore with initial and maximum counts of 1. |
| `Local\Nexora_<roomId>_User_<id>_<generation>_Event` | One auto-reset wake event per active participant. |
| Unnamed, private manual-reset event | Interrupts the local receiver on shutdown. |

The host rejects an existing semaphore or mapping. Under the semaphore it zero-initializes the layout, fills the header, starts both ID counters at 1, creates its event, registers in slot 0, then commits `initialized = 1`. A guest opens the semaphore first, acquires it, opens and validates the map and snapshots peers. An early join may be rejected with `RoomNotFound` until initialization completes. After probing the snapshot outside the lock, the guest reacquires the semaphore, checks the layout again and atomically registers. Name uniqueness, capacity, event creation, cursor and membership publication share that critical section. A closed room rejects new joins. Only the creator takes the Host role. Early failures close partial resources.

## Binary layout

[SharedData.h](../src/local/memory/SharedData.h) is the ABI contract. V1 assumes matching little-endian x64 builds and uses natural alignment, fixed-width scalars, fixed arrays and explicit reserved bytes. Fields are unsigned unless identified as signed. Offsets below are decimal bytes relative to the enclosing structure. The compiler checks structure sizes, selected offsets, standard layout and trivial copyability. No mapping contains native handles, pointers, strings with dynamic storage or Qt objects.

| Structure | Offset | Field and storage |
|---|---:|---|
| SharedData (33,664 bytes) | 0, 4, 8 | `magic` = 0x4152584E (NXRA), `version` = 1, `layoutSize` = 33,664, all 32-bit |
| | 12, 16, 20 | `hostProcessId`, `nextUserId`, `activeUsers`, all 32-bit |
| | 24, 25, 26 | `initialized`, `roomClosed`, each 8-bit, then 6 reserved bytes |
| | 32 | `revision`, 64-bit membership change counter |
| | 40 | `users[10]`, 800 bytes |
| | 840 | `queue`, 32,824 bytes |
| SharedUser (80 bytes) | 0, 4 | `userId`, `processId`, each 32-bit |
| | 8, 16 | `processCreationTime`, `lastReadMessageId`, each 64-bit |
| | 24, 28, 29 | `generation` 32-bit, `active` and `isHost` each 8-bit |
| | 30 | `username[50]` |
| SharedQueueData (32,824 bytes) | 0, 4, 8, 12 | `head`, `tail`, `count`, reserved, each 32-bit |
| | 16 | `nextMessageId`, 64-bit |
| | 24 | `messages[100]`, 32,800 bytes |
| SharedMessage (328 bytes) | 0, 8 | `messageId` 64-bit, `senderId` 32-bit |
| | 12, 62, 318 | `senderName[50]`, `text[256]`, then 2 reserved bytes |
| | 320 | `timestamp`, signed 64-bit UTC Unix seconds |

Names and text are valid UTF-8 with a terminating NUL. Names are trimmed and compared exactly, including case. Limits excluding the terminator are 49 and 255 bytes. Blank values, embedded NULs and invalid encodings are rejected. `SharedMemory::validateMemoryLocked()` checks the ABI, flags, membership count and revision, host identity, unique active IDs and names, generation and cursor bounds, ring indices and counts, live message sequence, timestamps and strings. The protocol assumes cooperative processes. A process with write access can bypass the semaphore.

A user ID increases once per registration and is never reused. Each slot retains its generation on removal and increments it on reuse. An exhausted generation excludes the slot. A next user ID of UINT32_MAX or next message ID of UINT64_MAX rejects further allocation rather than wrapping. The 64-bit membership revision equals twice the number of registrations minus the active count, so its range is bounded by the user ID limit.

## Serialization, notification and delivery

1. `SessionWorker` serializes start, send and disconnect. The receiver is the only additional thread in a local session. Acquire the room semaphore once before any map access. Queue and registry operations borrow that guard and never reacquire it. `SemaphoreGuard` releases only a successful acquisition. Never wait on events, probe other processes, signal recipients, call observers or join threads while holding this guard.
2. A new cursor is `nextMessageId - 1`. A sender first reclaims entries whose IDs are at or below the minimum cursor of all active users. A full retained ring returns `QueueFull` without allocating an ID. Otherwise the sender copies the registered slot identity and text, assigns the ID and timestamp, increments count and advances tail modulo 100. Head always identifies the oldest retained entry. Tail equals `(head + count) % 100`.
3. Commit and snapshot recipient IDs and generations under the guard. Release it before opening recipient events and calling `SetEvent`. Only the local sender observes `onSendResult(requestId, success)` after the commit. Immediate failures return a structured result. A lost wake cannot revoke a commit. Retrying an accepted message could duplicate it.
4. Each receiver drains immediately, then calls `WaitForMultipleObjects` on stop and user events with a 350 ms timeout. On a wake or timeout it copies every unread message in order into process-local storage before advancing its cursor and reclaiming the common prefix. The sender consumes its own echo this way. A changed revision causes a complete membership snapshot. Callbacks receive owned values after lock release. Cursors track transport consumption only. A message may be consumed before its bubble is painted.
5. A disconnect signals stop and joins the local receiver before closing resources. Under the semaphore it removes the participant, reclaims newly consumed entries and snapshots remaining recipients. Host removal also sets `roomClosed`. After release it signals survivors, closes events, unmaps the view and closes mapping and semaphore handles. Windows destroys each object when its last reference closes. A guest observing closure drains committed unread messages before reporting `RoomClosed`.

## Failure handling and portability

The initial operation shares a 5,000 ms lock budget. Lock waits poll the cancellation token in slices of at most 50 ms. During periodic health checks, participants copy PID, creation time, ID and generation under the lock. Outside it they use `OpenProcess`, `GetProcessTimes` and a zero-time process wait. A signaled process, definitively absent PID or differing creation time indicates death. Access denied alone leaves membership intact. On reacquisition, removal requires the same slot identity and generation. A dead guest no longer holds back the ring. A dead host ends the room. A live but stalled participant can still fill the ring.

A Windows semaphore has no ownership recovery. After a persistent timeout or invalid map, the affected session marks itself unusable, stops delivery and reports the terminal result. Its owner disconnects and closes handles without writing into suspect state or releasing someone else's lock. Start a fresh room with a new ID. No process can safely repair an interrupted write in place.

The Linux test path uses `shm_open`, exact `fstat` size checking, `mmap`, named POSIX semaphores and `sem_clockwait` on a monotonic clock. It requires Linux with glibc 2.34+ with the supplied build and access to `/proc`. Per-user semaphore posts and an atomic local stop flag provide wakeups. Names start with `/Nexora_<uid>_` and are created with mode 0600. Process lifetime comes from the PID and start ticks in `/proc/<pid>/stat`. Normal owners unlink POSIX names, and surviving participants unlink names for peers they conclusively reap. If all participants crash or the lock is abandoned, orphaned POSIX names can remain. Never reuse that room ID. Windows and Linux sessions do not interoperate via local IPC.
