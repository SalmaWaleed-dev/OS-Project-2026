# Local IPC verification

Run the native test from the Nexora source directory with a configured C++17 toolchain. The host launches the same executable in helper modes using `CreateProcessW` on Windows and `posix_spawn` on Linux. CTest limits the suite to 120 seconds. The helper wrapper bounds process waits, checks exit status and reaps unfinished children on failure. Tests use unique room names and do not need Qt, TCP or a running Nexora window.

```sh
cmake -S . -B build-native -DNEXORA_GUI=OFF -DBUILD_TESTING=ON
cmake --build build-native --config Release --target local_tests
ctest --test-dir build-native -C Release -R "^local_tests$" --output-on-failure -V
```

## Observations

Direct builds of [tests/local/main.cpp](../tests/local/main.cpp), the common implementation and the local sources completed with GCC 14.2.0 on Debian x64 and MinGW-w64 GCC 14-posix for x64 Windows. The Linux binary and the Windows executable under Wine 10.0 each exited 0 with the five success lines below. The early standalone Windows test binary used static compiler runtimes and linked bcrypt. The CMake suites also cover the startup race in the table below and load the same compiler runtime DLLs as the application on Windows. These observations exercise the native IPC test harness. A physical Windows 11 run is still required.

```text
PASS queue, ABI, locking and cancellation
PASS membership, history, lifecycle and missed notifications
PASS four processes, 144 ordered broadcasts per process
PASS normal and abrupt process exits
PASS bounded failure after lock abandonment
```

| Test | Expected result | Observed in Linux and Wine runs | Status |
|---|---|---|---|
| queueCases | Empty reads are safe. Oversized and embedded-NUL sends fail. Four complete wraps retain unread entries for the slower cursor. | Each 100-entry cycle delivered sequential IDs, a second read was empty, full rejected writes, leaving released retained data, ID exhaustion failed. | PASS |
| layoutCases | Unready or incompatible mappings reject joins. A duplicate create preserves the original room. | Uninitialized, wrong version, wrong size, invalid head and unterminated message were rejected. A stale generation could not evict an active slot. | PASS |
| joinDuringInitialization | A guest waits through a partially initialized map under the startup semaphore. | Join stayed pending while the host held the lock. The guest received ID 2 and both members after publication. Graceful leave restored a valid one-member map. | PASS |
| timeoutCases | An unsuccessful guard cannot release another user's lock. Cancellation interrupts an in-progress join. | Two 25 ms waits timed out, the cancelled join completed within the 1.5 s assertion, the owner released and reacquired successfully. | PASS |
| sessions | Enforce trimmed case-sensitive names, room capacity, no replay, sender echo, current membership and clean reuse. | The sender and host saw the same Arabic and emoji message. The late joiner saw no history. The eleventh user failed. The same room could be created and closed ten more times. | PASS |
| missedEvents | One notification drains a batch. Periodic polling recovers from missing notifications. A stale creation time detects PID reuse. | Twelve queued messages arrived after a single notification. A thirteenth arrived without a signal. The simulated different creation time was detected. | PASS |
| slowReader | A silent participant with a missing event retains unread data. An unsuccessful send must produce no acceptance. | The 101st send returned QueueFull, ID 1 remained intact, removal reclaimed all 100 entries and retry received ID 101. | PASS |
| multiprocess | Four distinct processes receive identical messages and order, including their own sends. | Host and three children each sent 35 values plus one sequence report. Every process verified contiguous IDs, per-sender order, all four matching reports and 36 local acceptances. | PASS |
| guestDeath | An abruptly exiting guest is reaped and its name becomes reusable. | Host observed the roster shrink, accepted a replacement and remained connected. | PASS |
| hostExit | Graceful and abrupt host termination both end the guest session. | Guest saw RoomClosed in both cases and rejected the next send. | PASS |
| abandonedLock | A subprocess exits while holding the room semaphore. No participant fabricates a release. | Host reported Timeout and terminated within the eight-second bound. A separate semaphore wait still timed out. | PASS |

The layout and missing-wakeup tests deliberately construct controlled state under the real lock. They do not emulate OS failures such as a denied process handle. PID reuse is simulated by changing a copied process creation time. One initialization test opens an explicitly unready mapping. Another starts an asynchronous join before publishing the host slot and releasing the semaphore. The cancellation test contends for a held startup semaphore. They do not exhaustively enumerate OS scheduling races.

## Windows acceptance checks

| Action | Expected | Actual | Status |
|---|---|---|---|
| Run the command above on Windows 11 x64 in the selected MinGW Qt kit. | All five groups complete, no residual test processes. | Native Windows 11 was unavailable. | NOT RUN |
| Open three Nexora windows in the same Windows session. Host Local, join twice with the copied room ID, then exchange Unicode text. | Three participants, one crown, identical ordered bubbles, one echo per sender. | Native interactive desktop check pending. | NOT RUN |
| Close a guest, rejoin, then disconnect the host. | Guest removal updates each roster. Rejoining displays only new messages. Remaining guests return to setup on host closure. | Native interactive desktop check pending. | NOT RUN |
| Compare handle counts after many cycles using Task Manager or Process Explorer. | No steady growth in mapping, thread, event or semaphore handles after teardown. | Room-name reuse was tested. No handle profiler was run. | NOT RUN |
