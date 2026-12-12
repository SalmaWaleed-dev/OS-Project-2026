# Sending and receiving

One draft can be outstanding at a time. The worker validates its UTF-8 form before submission. An immediate validation error or a rejected request unlocks the original draft. Acceptance clears it. The receiving path alone creates chat bubbles.

## Network broadcast

```mermaid
sequenceDiagram
    participant UI as Sender UI
    participant C as Controller and worker
    participant T as TcpClient
    participant S as Handler and server
    participant R as Other clients
    UI->>C: Submit text and lock draft
    C->>T: Send text with request ID
    T->>S: Framed CHAT_MESSAGE
    alt Submission rejected
        S-->>T: ERROR with request ID
        T--)C: Rejected result
        C-->>UI: Preserve draft and explain failure
    else Accepted
        S->>S: Derive sender, assign ID and timestamp in order
        S-->>T: Broadcast including sender
        S-->>R: Same message ID and sender
        T->>T: Verify sender, request ID and text
        T--)C: Accepted result
        C-->>UI: Clear draft
        T--)C: Received message
        C-->>UI: Display one outgoing bubble
        R->>R: Display incoming bubble through receiver
    end
```

The server writes to a snapshot of connections. The sequence shows logical recipients. It does not impose a particular order between the sender's socket and a guest's socket. The request ID is meaningful only for the sender. Acceptance gives no evidence that another user has read the message.

## Local enqueue and independent drains

```mermaid
sequenceDiagram
    participant S as Sending worker
    participant M as Mapping under semaphore
    participant E as User events
    participant R as Each receiver including sender
    participant U as Corresponding UI
    S->>M: Acquire, validate and reclaim consumed slots
    alt Queue remains full
        M-->>S: Release with QueueFull
        S--)U: Preserve sender draft and report backpressure
    else Space available
        M->>M: Commit ID, timestamp and message at tail
        M-->>S: Capture recipients and release
        S->>E: Signal each recipient
        par Sender acceptance
            S--)U: Clear sender draft on enqueue result
        and Independent reader progress
            E-->>R: Wake on event or periodic check
            R->>M: Acquire, validate and copy unread messages
            M->>M: Advance this cursor and reclaim common prefix
            M-->>R: Release with owned batch
            R--)U: Display each message once by sender ID
        end
    end
```

Acceptance and local echo can arrive in either order. A missed signal cannot invalidate a committed enqueue. Readers use the shared cursor and message IDs to determine what remains unread. A cursor marks a successful process-local copy, independent of rendering and human attention.
