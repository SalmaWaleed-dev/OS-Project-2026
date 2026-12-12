# Application structure

The two controllers share a Qt contract. Only the selected controller creates a worker for a live attempt. Arrows show ownership, calls or data delivery as labeled. The two native libraries share value types and have no dependency on one another.

```mermaid
flowchart TB
    subgraph UI["GUI thread"]
        App["QApplication and embedded theme"] --> Window["MainWindow"]
        Window --> Chrome["Title bar and sidebar"]
        Window --> Stack["Home · Setup · Chat · About · Settings"]
        Chrome --> Nav["NavigationController"]
        Nav -->|Select page| Stack
        Stack -->|Role, settings, confirmation and details| Dialogs["Qt dialogs"]
        Window -->|Select one| Controllers["NetworkChatController or LocalChatController"]
        Controllers -->|Identity, users, status and messages| Stack
    end
    subgraph Work["One QThread per attempt"]
        Worker["SessionWorker"]
    end
    Controllers -->|Queued commands| Worker
    Worker -->|Queued results| Controllers
    Worker -->|Network session| TCP["TcpClient and optional TcpServer"]
    Worker -->|Local session| IPC["LocalChatSession"]
    TCP -.->|Native callbacks| Worker
    IPC -.->|Native callbacks| Worker
    TCP --> Values["Common values, validation and Result"]
    IPC --> Values
```

Window controls, user input and visible state remain on the GUI thread. The worker owns the selected native resources through the final receiver join. See the [thread lifecycle](Lifecycle.md) for the session boundary.
