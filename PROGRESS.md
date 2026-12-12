# Nexora checkpoint • 2026-12-12

## Resume inventory
The workspace has no Git checkout. Existing sources were preserved. Rechecked MASTER_PROMPT.md and the original UI_REFERENCE.webp (SHA-256 18b62c582dafc64de4e36d290861502c3453eea731cf3aa64410a2bd74a2a745) against the supplied ZIP.

* Implemented in src/common, src/network, src/local and src/integration — native TCP framing, threaded host and client, shared memory, binary semaphore, ring and event notifications, queued Qt session and navigation controllers. Independent common, TCP, IPC and controller tests had run before interruption. The full project suite was still pending.
* Implemented in src/gui and resources — all five pages, dialogs, components, window controls, settings, preview harness, isolated artwork and fonts. Last build failed on the window maximize helper colliding with QAbstractButton::toggle. No source TODOs or stub markers found.
* Tests in tests/{network,local,gui,integration} and tests/common.cpp are present. Existing Linux Debug build and Qt 6.8.2, MinGW and Wine tools retained in the workspace outside the source tree.
* Remaining at checkpoint — complete builds, CTest, screenshot comparison and corrections, documentation, release deployment and verification. No native Windows 11 or second physical LAN host here.

## Work log
1. Modified src/gui/WindowChrome.cpp to disambiguate the maximize helper. Next step is to build the app and all test targets, then inspect the four previews and fix any test failures.
2. The Linux Debug build and MinGW Release cross-build linked Nexora and the six test binaries. On Linux the first five suites passed. Both live GUI scenarios failed immediate retry after Cancel. Fixed stale deferred-dialog guards in MainWindow.cpp. The Linux GUI suite then passed.
3. Captured all previews, compared with the original, replaced the unreadable gradient wordmark and fixed clipping, spacing and shading in HomePage, SetupPage, Sidebar, ChoiceCard, ChatPage, MessageBubble and UserItem. Added design/compare.sh. Preview setup now ignores saved names.
4. Initial Windows network run via Wine exposed an early close while a broadcast was in progress. Updated ClientHandler.cpp and TcpServer.cpp to finish an accepted broadcast and have the accept thread send room closure before waking the receivers. Next step is repeat testing of Windows and Linux shutdown, GUI and DPI coverage.

5. Linux passed 6/6 and repeated both GUI suites at 125% and 150%. A second Windows test exposed slow select cancellation when a handler was waiting for a first packet. Added cancellation tokens in ClientConnection, ClientHandler and ReceiverThread. Windows network tests passed three consecutive times under Wine. The Wine Qt window tests needed a virtual display and passed all eight entries with qwindows and Xvfb. Moved the OS randomness implementation to src/platform/RoomId.cpp and added the native icon and version resource. Next step is to rerun both complete builds, verify deployment and save final evidence.
6. Added the Windows icon to resources/Nexora.rc, explicit --ui-preview capture handling in src/main.cpp, a fallback for missing system color emoji in gui/components/EmojiFallback, Theme, ChatInput and MessageBubble, the corresponding font and bitmap assets in resources, and design/artwork/emoji.py. Fixed an actual missing-glyph issue in the Windows screenshots. tests/gui/chat.cpp checks color rendering and unchanged selection. tests/gui/main.cpp now launches a second GUI process, verifies room join, message exchange and host shutdown.
7. Linux Debug, a clean Linux Release build and Windows x64 Release via Wine each passed all six CTest targets. Linux GUI checks also passed at 125% and 150%. Native Linux sanitizer targets passed 3/3. Both the Windows package and native previews were captured at 1440 × 810 and compared against all four original quadrants. Evidence is under docs/evidence and docs/screenshots. Drafted README, docs/Architecture, Interfaces, TechnicalAgreement, NetworkProtocol, SharedMemoryLayout, LocalTests and editable diagrams.
8. Next step is a final visual alignment pass, extra startup and stalled-reader regression coverage, documentation of exact acceptance results, then a full rebuild and archive validation. Outstanding physical tests require Windows 11 and a second LAN machine.

9. Tightened duplicate rejection assertions in tests/gui/main.cpp. Added stalledMember in tests/network/main.cpp and joinDuringInitialization in tests/local/main.cpp. The stalled guest was removed, the host could send again and a joining IPC guest saw the complete room after the startup lock was released. Refined src/gui/components/ChoiceCard.cpp and src/gui/pages/ChatPage.{h,cpp} for the Join icon, Host edge, local message offset, composer alignment and scroll range. Rebuilt and captured all screens after the changes.
10. Finished README.md, design/Inventory.md, design/artwork/README.md, docs/Architecture.md, docs/Interfaces.md, docs/LocalTests.md, docs/TestCases.md and docs/Report.md. Added final logs under docs/evidence and comparisons under docs/screenshots including the wine subdirectory. Verified the uploaded WebP against the source tree, the embedded asset inventory, local Markdown references and vendored JSON digest.
11. Built the unsigned Windows Release ZIP with Qt, the platform and style plugins, MinGW runtimes, notices and SHA256SUMS.txt. Verified the extracted archive against the manifest, compared its executable with the build and captured all four views from that extracted copy under Wine without the SDK in the runtime search path. Created the separate editable source archive from Nexora, excluding development kits and intermediate build trees.

## Current status

Implementation phases 0–5 are complete in the available environment. This workspace has no Git repository or branch. No code was pushed. The editable tree is Nexora. The shared downloads contain Nexora-Windows-x64.zip, Nexora-Source.zip, Nexora-Comparison.png, PROGRESS.md and SHA256SUMS.txt.

| Final run | Observed |
|---|---|
| Linux Debug, Release | 6/6 in each build |
| MinGW x64 Debug and Release under Wine 10.0 with qwindows | 6/6 in each build, both using release Qt DLLs |
| Windows Release network repeat under Wine | Passed three consecutive runs |
| Linux ASan, UBSan and leak detection | 3/3 native targets |
| Linux Qt scale 1.25 and 1.5 | 2/2 GUI targets at each scale |
| UI captures | Four 1440 × 810 images per platform and two paired comparisons, inspected after revision |

Remaining limitations are documented in docs/TestCases.md. Windows 11 native deployment, real dual-machine LAN and firewall behavior, physical display scaling and shell interaction, assistive technology and extended Windows handle profiling are unverified. Font, icon, glow, margin and bubble details remain approximate. The source uses Lato and a conditional Noto fallback. The network preview resolves the conflicting Sara/Ahmed label in favor of the current sender. The OS can leave a local semaphore locked after a crash. Create a fresh room in that case. TCP is unencrypted and suitable only for trusted networks.

**Exact next step** — Run W1 in docs/TestCases.md. Extract Nexora-Windows-x64.zip into a clean Windows 11 x64 session without Qt on PATH. Verify SHA256SUMS.txt, open two normal copies and record the result. Run the kit builds, then W2 on a second trusted LAN machine and W3–W7 in order. If any check fails, save the diagnostic and a screenshot for visual issues, add a focused regression, rebuild both configurations and refresh the affected evidence and ZIP checksums.
