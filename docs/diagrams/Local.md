# System B · shared-memory room

Each participant owns its own mapping view, receive thread and wake object. All views point to one room layout. The semaphore protects every read and write of the shared data. Event signals occur outside that critical section.

```mermaid
flowchart TB
    subgraph Host["Host process"]
        H["LocalChatSession"]
        HE["Host event and stop event"] --> HR["Host receiver"]
        HR -->|Owned batch| H
    end
    subgraph Guest["Guest process"]
        G["LocalChatSession"]
        GE["Guest event and stop event"] --> GR["Guest receiver"]
        GR -->|Owned batch| G
    end
    subgraph Objects["Named objects in one desktop session"]
        Lock["Binary room semaphore"]
        Map["SharedData · header and revision"]
        Users["10 user slots · identity, generation, read cursor"]
        Ring["100 messages · head, tail, count, next ID"]
        Lock -->|Protects| Map
        Map --> Users
        Map --> Ring
    end
    H -->|Register, enqueue or leave| Lock
    G -->|Register, enqueue or leave| Lock
    HR -->|Drain and advance host cursor| Lock
    GR -->|Drain and advance guest cursor| Lock
    H -.-> Notify["Notify the captured recipients after release"]
    G -.-> Notify
    Notify -.-> HE
    Notify -.-> GE
```

## Reclamation example

Suppose messages 41, 42 and 43 are retained. The host has read through 43 and a guest through 40. The minimum cursor is 40, so all three messages remain. A newcomer starts at 43. Once the guest copies the batch and advances to 43, all three slots can be reclaimed. If that guest leaves first, removing its cursor allows the same reclamation. A slow reader never loses unread data through silent overwrite.

An event only asks the receiver to check progress. Coalesced notifications and a missed wakeup cannot change any cursor. A bounded periodic wait triggers a fresh drain and process health check. See the [layout](../SharedMemoryLayout.md) for offsets, object names and recovery limits.
