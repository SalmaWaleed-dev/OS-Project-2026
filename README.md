<div align="center">

# NEXORA

### Two communication systems. One seamless conversation.

**A multi-threaded desktop chat application exploring computer networks and operating systems**

![C++](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)
![Qt](https://img.shields.io/badge/GUI-Qt%206%20Widgets-41CD52?logo=qt&logoColor=white)
![Windows](https://img.shields.io/badge/Platform-Windows%20x64-0078D4)
![TCP](https://img.shields.io/badge/Networking-TCP%2FIP-398BFF)
![IPC](https://img.shields.io/badge/IPC-Shared%20Memory-19C9B1)
![CMake](https://img.shields.io/badge/Build-CMake-8657F5?logo=cmake&logoColor=white)

[Overview](#overview) · [Communication Systems](#communication-systems) · [Architecture](#system-architecture) · [Quick Start](#quick-start) · [Build](#first-time-setup) · [Controls](#application-controls) · [Testing](#testing) · [Team](#team-nexora)

<p align="center">
  <img src="assets/nexora-ui-reference.webp" width="100%" alt="Nexora approved design reference: Home, session setup, Network Chat and Local Chat">
</p>

*Approved UI design reference — four coordinated desktop screens.*

</div>

---

## Overview

Nexora is an educational C++ desktop application that brings two fundamental communication models to life through a unified Qt interface. It demonstrates how independent users exchange messages across a network using TCP sockets, and how separate processes on the same computer communicate directly through shared memory.

Host a room, invite other participants, exchange messages in real time, and explore the difference between network communication and inter-process communication (IPC). Behind the interface, multithreading, synchronization, message queues and resource management illustrate core operating-system concepts in a practical application.

**Connect. Chat. Communicate.**

## Key Features

- Two independent communication systems within one desktop application.
- TCP group chat with a host-managed server, multiple clients and concurrent connections.
- Local group chat between independent processes using shared memory, semaphores and a circular message queue.
- Host and Join workflows with username validation and session-specific connection details.
- Live participant lists, host identification, connection status and message timestamps.
- Message broadcasting, independent local read positions and bounded queue management.
- Background communication workers designed to keep the Qt interface responsive.
- Unified neon-inspired dark interface with purple, blue and teal accents, reusable components and consistent navigation.
- Disconnect confirmation, room closure handling and resource cleanup.
- Modular C++ architecture, CMake build configuration and automated tests.

## Communication Systems

| Feature | System A — Network Chat | System B — Local Chat |
|---|---|---|
| Communication model | Client–server | Inter-process communication |
| Transport | TCP/IP sockets | Shared memory |
| Windows API | Winsock | File mapping APIs |
| Scope | Same machine or reachable LAN devices | Independent processes on the same machine and Windows session |
| Room identification | IPv4 address and port | Room ID |
| Host responsibility | Start the embedded TCP server and connect as a client | Create and initialize shared room resources |
| Concurrency | Server-side client threads and background reception | Concurrent processes and background reception |
| Synchronization | Mutexes and serialized network writes | Inter-process semaphore and message notifications |
| Message distribution | Server broadcast to participants | Multi-reader circular message buffer |
| Host disconnect | Close the room | Close the room |

### System A — Network Chat

The host runs an embedded TCP server and connects to it as a regular chat client. Other clients join through the server's IPv4 address and port. The server manages participant identities, receives messages and broadcasts accepted messages to the connected clients, including the sender.

```mermaid
flowchart TD
    H[Host application] --> S[TCP server]
    H --> HC[Host TCP client]
    HC <-->|TCP loopback| S
    C1[Client A] <-->|TCP/IP| S
    C2[Client B] <-->|TCP/IP| S
    S --> M[Client registry and broadcast management]
    S --> T[Connection handler threads]
```

The protocol design uses UTF-8 JSON payloads framed by a four-byte length prefix. TCP provides an ordered byte stream, so framing and complete send/receive operations are needed to reconstruct application messages correctly.

### System B — Local Chat

The host creates a named shared memory room. Other Nexora processes open the same room using its ID. A semaphore protects shared data, while per-user notifications allow participants to read newly available messages without treating a single shared queue as a destructive consumer queue.

```mermaid
flowchart TD
    P1[Host process] <--> S[Shared semaphore]
    P2[Participant A] <--> S
    P3[Participant B] <--> S
    S <--> M[Named shared memory]
    M --> Q[Circular message buffer]
    M --> U[Users and independent read positions]
    M --> N[Per-user notifications]
    N --> P1
    N --> P2
    N --> P3
```

Each participant has an independent read position. Reading a message in one process must not remove it before the other intended recipients can read it. Consumed entries can be reclaimed, and a full queue must be handled without silently overwriting unread messages.

## System Architecture

Nexora follows a layered design that separates the visual interface from communication and synchronization logic.

```mermaid
flowchart TD
    A[main.cpp] --> B[Qt Widgets main window]
    B --> C[Home / Setup / Chat pages]
    C <--> D[Chat controllers and background workers]
    D <--> E[Network backend]
    D <--> F[Local IPC backend]
    E --> G[TCP server / client / protocol / threads]
    F --> H[Shared memory / semaphores / queue]
    E --> I[Common models and constants]
    F --> I
```

| Layer | Responsibility |
|---|---|
| Presentation | Windows, pages, message bubbles, participant lists and user input |
| Integration | Session controllers, navigation, callbacks and Qt signals/slots |
| Network backend | TCP connections, packet framing, broadcasting and client lifecycle |
| Local backend | Shared memory, synchronization, message buffering and process lifecycle |
| Common | Shared message models, user models, configuration and status types |

### Message & synchronization model

- Application messages include a message ID, sender identity, text and timestamp.
- Network messages are serialized rather than transferring raw C++ structures across sockets.
- Shared memory uses fixed-size data layouts rather than process-local pointers or dynamic containers.
- Locks protect shared state; blocking communication is kept away from the GUI thread.
- The reference specification sets a default TCP port of `5050`, a room capacity of 10 users and a circular buffer capacity of 100 messages.

## Technology Stack

| Technology | Purpose |
|---|---|
| C++17 | Core application, communication and data structures |
| Qt 6 Widgets | Desktop GUI, events and signals/slots |
| Qt Style Sheets (QSS) | Visual styling and reusable interface components |
| Winsock / TCP | Network communication on Windows |
| Windows file mapping | Shared memory between processes |
| Semaphores and events | Inter-process synchronization and notification |
| `std::thread` / `std::mutex` | Background workers and thread synchronization |
| nlohmann/json | Network message serialization |
| CMake / CTest | Build configuration and automated tests |
| Git & GitHub | Version control and collaboration |

## Quick Start

### Run the portable Windows application

If you have the distributed `Nexora-Windows-x64.zip` package:

1. Extract the entire archive to a folder on your computer.
2. Open the extracted folder and locate `Nexora.exe`.
3. Double-click the executable to launch the application.
4. Launch another instance to test communication between users.

Keep the executable alongside its bundled DLLs and Qt plugin folders. Do not run it directly from inside the ZIP archive or move only the executable to another folder.

The distributed executable is reported to be unsigned. Verify the package and its published checksums before running it. No separate Qt development installation should be necessary for the portable package if its runtime dependencies are included correctly.

## First-Time Setup

The following instructions describe a typical **Windows PowerShell** build from source. Use the compiler kit and dependency versions specified in the actual source package's CMake configuration or build documentation. Do not mix MSVC and MinGW Qt binaries.

### 1. Open the project

Extract `Nexora-Source.zip`, or clone the repository using its GitHub URL. In VS Code select **File → Open Folder** and open the directory containing `CMakeLists.txt`.

```powershell
Get-ChildItem
cmake --version
```

### 2. Install the development tools

- A compatible C++17 compiler and matching Qt 6 desktop kit (MinGW-w64 or MSVC as configured by the project).
- [Qt](https://www.qt.io/download) with Qt Widgets and the modules required by the source configuration.
- [CMake](https://cmake.org/download/) (3.21 or newer according to the design specification).
- The JSON dependency and any additional tools declared in `CMakeLists.txt` or the repository's dependency configuration.
- [Visual Studio Code](https://code.visualstudio.com/) with C/C++ and CMake Tools extensions, or Qt Creator.

### 3. Configure and build

If the project provides CMake presets, inspect them first:

```powershell
cmake --list-presets
```

Select the Windows preset matching your installed compiler and Qt kit. Alternatively, configure through VS Code CMake Tools or Qt Creator, or use the following generic command from a terminal with the matching compiler and build tool available. Replace the example Qt path with your actual installed kit path.

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="C:/Qt/<version>/<kit>"
cmake --build build --config Release --parallel
```

If the configuration cannot find Qt or the JSON dependency, follow the dependency setup documented in the source package rather than switching compiler kits arbitrarily.

### 4. Run the tests

```powershell
ctest --test-dir build -C Release --output-on-failure
```

### 5. Launch the application

Locate the generated executable:

```powershell
Get-ChildItem build -Recurse -Filter Nexora.exe
```

Run the executable from its output directory. Depending on the generator, it may be in `build/` or `build/Release/`. If runtime DLLs are missing, use the matching Qt kit's deployment tools and the source package's deployment instructions.

## Running Again

For the portable package, launch `Nexora.exe` again from its extracted directory. For a source build, reopen the same project folder and rebuild only when code or resources change:

```powershell
cmake --build build --config Release --parallel
```

## Application Controls

| Control | Action |
|---|---|
| Home | Return to the main mode selection |
| Network Chat | Open TCP chat session setup |
| Local Chat | Open shared-memory chat session setup |
| Username | Set the name displayed to participants |
| Host / Create Room | Create a new chat session |
| Join / Join Room | Connect to an existing session |
| Circular back arrow | Return to the previous screen |
| Online / Active Users | View the current room participants |
| Crown indicator | Identify the room host |
| Connection status | View the session state |
| Send | Submit a chat message |
| Enter | Send a message |
| Shift + Enter | Insert a new line |
| Emoji | Insert an emoji into the composer |
| Disconnect | Leave the current session after confirmation |
| About | View application information |
| Settings | View or modify available preferences |

The attachment icon is part of the approved interface; file transfer is outside the first version's scope.

### Try this experiment — Network Chat

1. Launch two instances of Nexora on the same computer.
2. In the first, select Network Chat, enter a username, choose Host and create a room using port `5050` (or another available port).
3. In the second, use a different username, choose Join and enter `127.0.0.1` with the same port.
4. Exchange messages in both directions and observe the participant list.
5. Open a third client, test concurrent messaging, then disconnect a guest and verify that the remaining users can continue.

To test across two devices on a trusted LAN, use the host's reachable LAN IPv4 address rather than `127.0.0.1`. Both devices must be able to reach the selected port; Windows Firewall may require a narrowly scoped rule for the private network.

### Try this experiment — Local Chat

1. Launch two or more independent instances on the same computer.
2. In the first, select Local Chat, enter a username and create a room as Host.
3. Copy the room ID and use it to Join from another instance with a different username.
4. Send messages from multiple participants and verify that all intended recipients see them.
5. Disconnect a guest, then close the host room and observe the remaining participants' session status.

## Testing

Run the configured test suite from the project root:

```powershell
ctest --test-dir build -C Release --output-on-failure
```

The implementation handoff reported the following results:

| Environment / check | Reported result |
|---|---|
| Linux Debug | 6/6 passed |
| Linux Release | 6/6 passed |
| Windows x64 Debug under Wine | 6/6 passed |
| Windows x64 Release under Wine | 6/6 passed |
| Address and undefined-behavior sanitizers | 3/3 passed |
| GUI scaling at 125% and 150% | Passed |

Reported coverage includes real TCP connections, simultaneous broadcasts, four-process shared-memory communication, queue wrapping, semaphore abandonment, host termination, GUI integration and reconnection. The team has also reported a successful local trial of the application.

For final verification, repeat tests on the target Windows 11 environment, including two physical devices on a LAN, repeated session creation and closure, resource cleanup and display scaling. Wine results do not replace native Windows testing. Refer to the test evidence and `PROGRESS.md` from the source distribution for implementation-specific results.

## Project Structure

The following is the planned modular source organization; consult the checked-out repository for the exact final filenames and any additional platform adapters.

```text
Nexora/
├── CMakeLists.txt               # Build configuration
├── README.md                    # Project documentation
├── src/
│   ├── main.cpp                 # Application entry point
│   ├── common/                  # Message, user and configuration models
│   ├── network/
│   │   ├── server/              # TCP server and client registry
│   │   ├── client/              # TCP client
│   │   ├── threads/             # Connection and reception workers
│   │   └── protocol/            # Packet framing and serialization
│   ├── local/
│   │   ├── memory/              # Shared memory and process management
│   │   ├── synchronization/     # Semaphores and notifications
│   │   └── queue/               # Circular message buffer
│   ├── integration/             # Session controllers and navigation
│   └── gui/
│       ├── pages/               # Home, setup and chat interfaces
│       ├── components/          # Reusable widgets
│       └── dialogs/             # Session details, errors and confirmation
├── resources/                   # Qt resources, styles and artwork
├── tests/                       # Automated tests
├── docs/                        # Technical documentation
└── assets/                      # README design reference
```

## Troubleshooting

| Problem | Solution |
|---|---|
| `Nexora.exe` does not launch | Extract the complete portable archive; check that its DLLs and Qt plugins remain alongside the executable. |
| Qt package not found by CMake | Select the correct Qt kit or update `CMAKE_PREFIX_PATH`. |
| Compiler or linker mismatch | Use the compiler architecture and ABI matching the installed Qt kit. |
| Cannot connect to server | Confirm that the host room is running and that IP and port match. |
| Port already in use | Select a different available port and use it for all joining clients. |
| LAN connection fails | Check host LAN address, network reachability and private-network firewall permissions. |
| Local room not found | Confirm the room ID, that the host is still active and that both instances run in the same Windows session. |
| Username already taken | Choose a different username within the room. |
| Queue full or synchronization error | Retry after participants consume pending messages; if the room is unhealthy, close and recreate it safely. |
| Host disconnects | Create or join another room; automatic host migration is outside the current scope. |

## Scope & Limitations

Nexora is an educational application intended for trusted local networks and same-device IPC. The first version does not target internet-wide discovery, NAT traversal, encrypted TCP transport, account authentication, private messaging, persistent chat history or file transfer. Do not exchange sensitive information over its plain TCP connection.

The approved reference above represents the intended visual design, not a runtime screenshot. The implementation handoff reports remaining differences in typography, glow distribution, icon outlines and message bubble dimensions; pixel-perfect equivalence has not been verified.

## Team Nexora

| Member | Role |
|---|---|
| **Salma Waleed** | **Team Leader** |
| Basmala ELshenawy | Team Member |
| Shahd ELsadany | Team Member |
| Menna Allah Abd ElHakim | Team Member |
| Ahmed Ashraf | Team Member |

### Development responsibilities

| Module | Contribution |
|---|---|
| System A — Server | TCP server, client registry and broadcasting |
| System A — Client & Threads | TCP client, connection handlers and background reception |
| System B — Shared Memory | Shared data layout, memory mapping and process management |
| System B — Semaphores & Queue | Synchronization, circular buffer and message notifications |
| Qt GUI & Integration | Interface, controllers, signals/slots and application integration |

---

<div align="center">

### Designed to connect. Built through collaboration.

# 𝓝𝓮𝔁𝓸𝓻𝓪

**TEAM NEXORA**

*Different systems. Shared conversations.*

*Salma · Basmala · Shahd · Menna Allah · Ahmed*

</div>
