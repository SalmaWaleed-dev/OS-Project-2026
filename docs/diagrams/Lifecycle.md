# Thread lifecycle

Each accepted start owns a fresh generation, worker and Qt event loop. The main thread sets the cancellation token directly. Native connect, handshake and initial semaphore waits inspect it without needing a free worker event loop.

```mermaid
sequenceDiagram
    participant UI as MainWindow and pages
    participant C as GUI controller
    participant W as SessionWorker on QThread
    participant N as Native session
    participant R as Receiver thread
    UI->>C: startSession with validated config
    C->>C: Allocate generation and cancellation token
    C--)W: Queue start
    W->>N: Install callbacks and open transport
    alt Cancel while opening
        UI->>C: Back, switch or close
        C->>C: Set token immediately
        C--)W: Queue stop
        N-->>W: Cancelled or completed during cancellation
        W->>N: Roll back any acquired resources
    else Start failed
        N-->>W: Failure with user-facing reason
        W->>N: Release partial resources
    else Accepted
        N->>R: Start receiving
        N-->>W: Registration succeeded
        W--)C: Publish identity and room details
        C->>UI: Connected and sessionStarted
        loop While active
            R--)W: Queue copied snapshot or message after unlock
            W--)C: Forward values
            C->>UI: Present only if generation remains live
        end
        alt User confirms departure
            UI->>C: disconnectSession
            C->>C: Set cancellation token
            C--)W: Queue stop
        else Unexpected end
            R--)W: Queue terminal reason
        end
        W->>N: Stop owned server and disconnect transport
        N->>R: Interrupt socket or signal stop event
        R-->>N: Exit and join
        N-->>W: Release handles and mappings
    end
    W--)C: Queue final result
    W->>W: Quit event loop
    W--)C: Thread finished
    C->>UI: Report error if needed, then sessionEnded
    UI->>UI: Clear session and navigate or close
```

The receiver may enqueue its initial values during startup. The worker does not process them until its startup slot returns. Completion disables further forwarding, and the receiver joins before the callback context is destroyed. The controller filters old-generation events after a restart. A cancelled confirmation leaves the worker untouched.

The server has additional native threads in the [network room](Network.md). Its accept thread stops and joins handlers before the worker releases the server. The local receiver wakes on its own stop event before the process unregisters and unmaps its view.
