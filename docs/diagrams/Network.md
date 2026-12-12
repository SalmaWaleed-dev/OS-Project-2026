# System A · TCP room

The host registers over loopback before guests can join. Each connection has its own handler and write serialization. The server verifies the identity on that connection, assigns increasing IDs and broadcasts in one order, including to the sender.

```mermaid
flowchart TB
    subgraph Host["Host process"]
        HW["SessionWorker"] --> Server["TcpServer"]
        HW --> HostClient["TcpClient"]
        HostClient --> HR["ReceiverThread"]
        Server --> Accept["Accept thread and IPv4 listener"]
        Accept --> H1["ClientHandler for host"]
        Accept --> H2["ClientHandler for guest"]
        HostClient -->|Loopback and one-use token| H1
        H1 --> Order["Ordered join, leave and send"]
        H2 --> Order
        Order -->|Take snapshot| Registry["ClientManager"]
        Order -->|Bounded writes| Conn["Shared ClientConnection objects"]
        Conn -->|Loopback| HR
        HR -.->|Owned callback values| HW
    end
    subgraph Guest["Guest process"]
        GW["SessionWorker"] --> Client["TcpClient"]
        Client --> GR["ReceiverThread"]
        GR -.->|Owned callback values| GW
    end
    Client -->|IPv4 TCP| H2
    Conn -->|IPv4 TCP| GR
```

The listener caps pending and active handlers together. A failed write interrupts that peer to prevent continued use of a partial frame. The accept thread reaps completed handlers. Guest departure updates membership. Host departure closes the room and interrupts remaining reads. Each client treats EOF as terminal even if the room closure packet could not be delivered.

The [protocol](../NetworkProtocol.md) defines lengths, UTF-8 JSON fields, direction checks, deadlines and request correlation.
