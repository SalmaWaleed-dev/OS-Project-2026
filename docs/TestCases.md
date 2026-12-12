# Acceptance record

The tests use the real native transports and Qt event loops. Each CTest executable has a 120-second timeout. TCP tests allocate ephemeral ports on the test machine. IPC tests use generated room names. The GUI suite isolates QSettings in a temporary directory and uses the system clipboard. Run it in a test session. The Windows results come from x64 Windows binaries executed under Wine 10 with the Qt Windows platform plugin on Xvfb. Physical Windows acceptance is separate.

## Execution and evidence

| Run | Expected | Observed | Status |
|---|---|---|---|
| [Linux Debug](evidence/Linux-Debug.txt) | All suites complete | 6 of 6 | PASS |
| [Linux Release](evidence/Linux-Release.txt) | Build and run from a separate source copy | 6 of 6 | PASS |
| [Windows x64 Debug under Wine](evidence/Windows-Debug-Wine.txt) | All Windows test executables complete | 6 of 6 | PASS |
| [Windows x64 Release under Wine](evidence/Windows-Wine.txt) | All Windows test executables complete | 6 of 6 | PASS |
| [Network repeat under Wine](evidence/Windows-network-repeat.txt) | Run until failure or three completions | Three completions | PASS |
| [Linux 125%](evidence/Linux-scale-1.25.txt) and [150%](evidence/Linux-scale-1.5.txt) | Both widget suites complete at each Qt scale | 2 of 2 at each scale | PASS |
| [Linux ASan and UBSan](evidence/Linux-sanitized.txt) | Clean exit with native instrumentation and leak detection | 3 of 3 with no reported violation | PASS |
| [Windows package](evidence/Package.txt) | Manifest verifies and deployed program starts without the development Qt path | Extracted executable and runtime files verified. Four PNG captures at 1440 × 810 | PASS |

A separate [verbose Debug run](evidence/Linux-Verbose.txt) records each group and Qt test case. Failure codes in its intentional invalid-input, duplicate-name and room-close cases are expected. Linux offscreen Qt reports unsupported raising, keyboard grabs and window size hint propagation. These checks cannot validate native window-manager behavior.

The [Windows Debug configure](evidence/Windows-Debug-Configure.txt) and [build log](evidence/Windows-Debug-Build.txt) came from a fresh build directory. The Windows Debug run used application debug symbols with the available release Qt 6.8.2 runtime DLLs. CMake reported optional Vulkan headers unavailable. The application uses QWidget and QPainter and builds without Vulkan. Final incremental build logs are included for [Windows Release](evidence/Windows-Release-Rebuild.txt) and [Linux Release](evidence/Linux-Release-Rebuild.txt).

Use the [kit setup](../README.md) and run from the source root. The same presets work on Linux with Ninja and Qt in the environment.

```sh
cmake --preset debug
cmake --build --preset debug --parallel 2
ctest --preset debug
cmake --preset release
cmake --build --preset release --parallel 2
ctest --preset release
ctest --preset release -R '^network_tests$' --repeat until-fail:3
ctest --preset release -V -R 'local_tests|gui_tests'
```

For Linux instrumentation and Qt scaling, use a POSIX shell and GCC.

```sh
QT_SCALE_FACTOR=1.25 ctest --preset debug -R '(chat|gui)_tests'
QT_SCALE_FACTOR=1.5 ctest --preset debug -R '(chat|gui)_tests'
cmake -S . -B build/sanitize -G Ninja -DNEXORA_GUI=OFF -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie" \
  -DCMAKE_EXE_LINKER_FLAGS=-no-pie
cmake --build build/sanitize --parallel 2
UBSAN_OPTIONS=halt_on_error=1 ASAN_OPTIONS=detect_leaks=1 \
  ctest --test-dir build/sanitize --output-on-failure
```

## Automated acceptance matrix

Each PASS below refers to assertions in a passing test executable. Counts are per run. The normal application is launched without any fixture options for live use. Qt tests construct the actual pages and windows, and use isolated peers to trigger exceptional conditions.

| Action and test | Expected | Observed | Status |
|---|---|---|---|
| [Common](../tests/common.cpp) – UTF-8, trimming, ranges and room IDs | Accept multilingual text and boundary lengths. Reject malformed, NUL, blank, bad addresses and out-of-range input | 49 and 255 bytes accepted, 50 and 256 rejected, including emoji. Generated 100 distinct valid IDs | PASS |
| [TCP](../tests/network/main.cpp) – schemas and framing | Preserve full-width IDs, recognize packet types, reject bad JSON, fields, duplicates, version and lengths before unsafe allocation | Round trips including maximum IDs passed. Zero, 65537 and larger lengths rejected. Split and adjacent packets decoded. Early EOF and timeout distinguished | PASS |
| TCP – force short writes, then stop reading | No missing bytes, bounded failure and stalled-member removal | 256 KiB transfer matched. Blocked write hit deadline. Separately a registered guest that stopped reading was evicted and the host got a new list and another echo | PASS |
| TCP – contend for a port, join before host, spoof role and identity, race two duplicate names | Exclusive listener, one-use loopback token, connection-derived sender, atomic admission | Other listener failed, host spoof and forged message rejected, one duplicate admitted. Case variation accepted. Ten members admitted including host, eleventh rejected | PASS |
| TCP – send 20 messages each from three concurrent clients | One global order, one echo and acceptance per send | Each received IDs 1 through 60 with matching senders and text. Each saw 20 own echoes and 20 matched results | PASS |
| TCP – abrupt EOF, guest departure, host shutdown, five restarts | Membership shrinks, remaining peers continue, host ends room | Surviving peer sent message 61. Server stop and host-triggered closes ended sessions. Connection to closed port failed | PASS |
| TCP – silent first packet, partial packet, idle registered peer, blocked handshake cancellation | Bound startup, keep registered peer usable, stop all receivers | Both stalled handshakes expired, idle send succeeded, pending connect cancelled and shutdown met time bounds | PASS |
| [Local](../tests/local/main.cpp) – create, open, reject incompatible maps, join during locked initialization | No second initialization or partial state | Missing, unready, malformed and incompatible rooms rejected. Joining guest waited until publication and saw both users | PASS |
| Local – ring and cursors | Preserve unread data over wrap and slow reads, avoid replay and reclaim consumed records | Four complete wraps. The 101st retained write was rejected and retry received ID 101 after removal. Late join received no history | PASS |
| Local – membership, notifications, process identity | Reject duplicates or overflow, coalesce wakeups, recover from missing events | Verified case policy and capacity. One wake drained twelve messages and the periodic check recovered a thirteenth. Simulated different creation time detected | PASS |
| Local – host and three child processes send concurrently | All four participants observe the same order and each sender sees its own sends | Each process received and verified 144 broadcasts including sequence reports | PASS |
| Local – graceful and abrupt exits, process killed holding semaphore, reuse | Remove dead guests, end on host death, fail safely on abandoned lock | Name reuse, ten room cycles and host closure passed. Stuck lock caused bounded timeout without forced release | PASS |
| [Controllers](../tests/integration/main.cpp) – start twice, reject an invalid send, reenter on teardown, cancel stalled TCP and lock waits | GUI delivery after identity, one active session, no stale snapshot, prompt cancellation | Correct GUI thread, identity and sequence verified. Duplicate starts and submits suppressed. Both transports rejoined and shut down | PASS |
| [Widgets](../tests/gui/chat.cpp) – status, roster, crown, message placement, wrapping, scrolling | Mode-specific names and indicators, own right, others left, plain text, scroll retention | Sender and membership flags matched. Duplicate ID suppressed. Long word wrapped, reading position held, 300-bubble bound enforced | PASS |
| Widgets – whitespace, byte count, Enter, Shift+Enter, emoji and attachments | Invalid sends disabled, one pending draft, Unicode preserved | Draft survived rejection and cleared on success. Picker inserted a wave. Fallback glyph color and selection checked. Attachment disabled with tooltip | PASS |
| [Window](../tests/gui/main.cpp) – pages, settings, dialogs, failure and clipboard | Guest starts disconnected. No Home back button. Setup arrow has no text. Reject bad inputs and retain user choice | Checked both navigation paths, About, Settings save/reset, invalid port and room, endpoint paste, adapter choice and copying. Duplicate-name error visible in each system | PASS |
| Window – join, send, reply, leave, rejoin and change mode in both systems | Chat only after registration. Current identity, count, crown and status agree. Confirm leaving active room | Each window received exactly two multilingual or plain bubbles. Cancel stayed in chat. Guest rejoined with no history. Host switching closed the room and guest saw an error | PASS |
| Window – two local Qt processes and pending TCP cancellation | Independent GUI instances exchange real IPC messages. Back or Close during stalled login finishes quietly | Child joined by ID, exchanged three messages, handled host Close and exited normally. Both handshake cancellation paths ended once | PASS |
| Resize and scale | Cards inside Home, no collision. Long chat word stays in its bubble | Home geometry assertions at 800 × 450 through 1920 × 1080. Chat assertions at three sizes. Both suites repeated at Qt scale factors 1.25 and 1.5 on Linux | PASS |

See [local case details](LocalTests.md) for failure injection, scheduling and process-exit coverage. The tests cannot prove the absence of races or leaks under all schedules.

## Visual review

Each row of the [Windows under Wine comparison](screenshots/wine/comparison.png) and [Linux comparison](screenshots/comparison.png) has a resized reference crop on the left and a live widget render with deterministic fixture values on the right. These captures document presentation only. The live-session tests above cover delivery. The original file is [UI_REFERENCE.webp](../design/UI_REFERENCE.webp) and retains its original bytes. The [inventory](../design/Inventory.md) describes the sampling and crop coordinates.

| State | Windows build under Wine | Linux | Observations after corrections |
|---|---|---|---|
| Home | [PNG](screenshots/wine/home.png) | [PNG](screenshots/home.png) | Logo and waves aligned with the rail and mode cards. Fixed the low-contrast wordmark and adjusted the spacing and glows. The lower mesh behind the controls is reconstructed. |
| Setup | [PNG](screenshots/wine/setup.png) | [PNG](screenshots/setup.png) | Centered heading, outline arrow, field and Host and Join controls. Adjusted crown, entry icon and blue flare. The field has no blinking cursor during capture. |
| Network | [PNG](screenshots/wine/network.png) | [PNG](screenshots/network.png) | Aligned the users panel, composer and bubbles. Removed a spurious scrollbar by excluding the final inter-row gap. The original shows Sara in the header and Ahmed as the current sender. The fixture uses Ahmed throughout. |
| Local | [PNG](screenshots/wine/local.png) | [PNG](screenshots/local.png) | Active pill, status, purple highlight and sent bubble, teal avatars and crown visible. Adjusted top spacing and fixed missing color emoji on the test Windows runtime. Both modes share one responsive users panel. |

Pixel identity has not been achieved. The original contains slightly different window aspect ratios and no font metadata. Lato, system antialiasing, glyph fallback and content-based text measurement change some line widths and bubble sizes. Gradients, card edges, highlights, icon outlines and the outer corners also vary. Luminous edges, particularly the Host corner and the bottom rail, are softer or more sharply bounded in some captures. Both preview sets use the same 1440 × 810 logical window. Preview-only names appear on Home and Setup to match the image. In normal use these pages show the disconnected profile before admission.

For a reproducible check, the 8-bit mean absolute RGB differences of the final normalized Windows comparison were 9.01 for Home, 10.75 for Setup, 9.83 for Network and 11.34 for Local. These values use the mean of the absolute differences over three channels and every pixel of each pair on the 0–255 scale. They include any text changes. In the comparison PNG, for zero-based row index i, take 820 × 461 regions at x = 1 and x = 831 with y = 5 + 471i. Ignore alpha. The numbers quantify pixel differences and have no pass threshold.

On a 100% display, capture the Windows application from a PowerShell session as follows. The capture option requires explicit preview mode. Use a separate directory to keep the bundled evidence intact.

```powershell
New-Item -ItemType Directory -Force .\review
foreach ($page in 'home','setup','network','local') {
    $argsForApp = @('--ui-preview',$page,'--capture',"review\$page.png")
    $capture = Start-Process .\build\release\Nexora.exe -ArgumentList $argsForApp -Wait -PassThru
    if ($capture.ExitCode -ne 0) { throw "Capture failed for $page" }
}
```

From a Bash shell with ImageMagick and WebP support, run `bash design/compare.sh --existing review`. For the native Linux build use `bash design/compare.sh build/release/Nexora review` to capture and compare in one command.

## Manual Windows checks

Use fresh test names and clear the clipboard afterward. Record the Windows version, adapter, scaling, observed results and issue details before changing a status. Any failure should be marked FAIL and retested after the fix.

| Action | Expected | Actual | Status |
|---|---|---|---|
| W1. Extract the entire Windows ZIP on clean Windows 11 x64 with no Qt in PATH. Confirm checksums. Start two copies, then run the source builds and CTest in the supported kit on a development machine. | App starts without missing DLLs. Both copies begin offline. Debug and Release tests pass | No native Windows 11 machine | NOT RUN |
| W2. On two machines on one trusted private LAN, host on an unused port, copy the correct adapter endpoint, join from the other PC. Send both ways, disconnect the guest, rejoin, then close the host. | One crown, consistent roster and order, one echo per send, no old history. Guest sees room closure | Only single-machine TCP was available. Real routing, adapter reachability and firewall prompts pending | NOT RUN |
| W3. Run three local copies in one session. Use a copied ID and distinct names. Send simultaneously, leave, rejoin and end the room. | All instances receive every accepted message once. A returning guest sees only new messages | Automated multiprocess coverage passed on Linux and Wine. Interactive native run pending | NOT RUN |
| W4. Try a duplicate, full room, missing room and unavailable port. Leave during connection and close during sustained traffic. | Recoverable errors, retained setup values and safe asynchronous shutdown | Corresponding automated paths covered in part. Full physical desktop sequence pending | NOT RUN |
| W5. Drag, resize, maximize, restore and minimize from the title bar. Use Alt+F4 during chat, then cancel. Move between 100%, 125% and 150% monitors. | Intact frame, legible controls, visible focus, usable restored window and no hidden composer | Qt scale factors tested on Linux. Physical DPI and Windows shell pending | NOT RUN |
| W6. Traverse with Tab and Shift+Tab, choose with keyboard, inspect screen-reader names, contrast, Arabic text, emoji, selection, error dismissal and copy operations. | Logical traversal and understandable feedback without a mouse. Content remains plain text | Automated key and selection checks passed. Full assistive-technology and contrast review pending | NOT RUN |
| W7. Repeat room creation and teardown for an extended period. Observe threads, sockets and handle counts in Task Manager or Process Explorer after settling. | No continuing growth, no surviving guest processes after normal exit | Bounded repetitions and native sanitizer runs passed. Windows soak and handle profiling pending | NOT RUN |
