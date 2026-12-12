# Network protocol v1

## Trust and transport

The server binds one IPv4 TCP port to all interfaces when the user explicitly hosts. This is cleartext LAN chat. The host uses an ordinary loopback TCP connection with a random, single-use 96-bit token. The registry accepts that token only on a connection from 127.0.0.1. The host token stays inside the application and its loopback exchange. This establishes a room role only. Users, hosts and messages have no cryptographic authentication or transport encryption.

An unsigned 32-bit payload length in network byte order precedes each JSON object. The length is 1 through 65536 bytes. UTF-8 is mandatory. No trailing NUL is sent. NetworkProtocol decodes at most one frame per call. It checks the length before allocating, rejects malformed JSON and duplicate keys, bounds the nesting depth and validates the type, required field set, UTF-8 and numeric range of each value. Additional keys are rejected.

## Packet definitions

All packets include integer `version` equal to 1 and the case-sensitive string `type`. Brackets below mark optional fields. IDs are positive integers serialized directly in decimal. User IDs are unsigned 32-bit. Message and request IDs are unsigned 64-bit. Timestamps are positive Unix UTC seconds in a signed 64-bit field. A username is case-sensitive and unique after trimming, with a limit of 49 UTF-8 bytes. Message text is preserved up to 255 UTF-8 bytes. Blank input and NUL are invalid.

| Direction | Type | Remaining fields |
|---|---|---|
| Client → server | JOIN_REQUEST | username, [hostToken] |
| Server → client | JOIN_ACCEPTED | userId, username, role |
| Server → client | JOIN_REJECTED | code, message |
| Client → server | CHAT_MESSAGE | text, requestId |
| Server → all | CHAT_MESSAGE | messageId, senderId, senderName, text, timestamp, requestId |
| Server → client | ERROR | code, message, [requestId] |
| Server → all | USER_LIST | users, an array of objects with id, username, role |
| Client → server | DISCONNECT | No additional fields |
| Server → all | ROOM_CLOSED | reason |

Roles are `host` or `join`. Error codes are the exact ErrorCode enumerator names other than None. No technical details, raw OS errors or tokens are included in an error packet. Each user list contains one host, unique IDs and unique names. Every listed user is online. There are no incremental membership notices.

For example, the payload of a client submission can be

```json
{"version":1,"type":"CHAT_MESSAGE","text":"Hello","requestId":4}
```

## Ordering and ownership

1. A client sends its join request first. While holding the server order mutex, a handler verifies host readiness and the optional token, atomically checks and registers the username and capacity, sends the acceptance, then broadcasts the authoritative user list. A rejected connection is closed. The client verifies that the accepted name and role match the request.
2. Only client-shaped messages and disconnects are legal after acceptance. Server-shaped fields cannot supply an identity. A structurally valid submission with invalid text receives a correlated error. Malformed frames end the connection. Each accepted broadcast obtains an ID and timestamp in server order. ID zero is reserved, and ID exhaustion requires restarting the room.
3. The request ID is scoped to the sender. All clients receive the same message, including the sender. Only the owner checks its pending request and text and emits a send result. That acceptance is evidence of server acceptance. It carries no read receipt. The client checks the sender against its current list and requires increasing message IDs.
4. A guest exit causes another user list. Host loss ends the room. Server shutdown tries to send ROOM_CLOSED to each live connection before interrupting outstanding reads. EOF is terminal even if the final reason could not be delivered.

TcpServer owns the listener and accept thread. The accept thread owns at most 20 handlers including up to 10 active users. It reaps finished handlers, stops all remaining handlers on exit, and joins them before clearing the registry. A handler and registry snapshots share ownership of ClientConnection. Socket shutdown wakes readers. Only the final owner closes the socket. The server order mutex can precede a registry lock or a connection write lock. The registry releases its lock before writes. No registry or order lock spans a thread join.

The integration worker serializes start, stop, connect and disconnect. TcpClient owns the socket and borrows it to ReceiverThread until join. The worker and receiver synchronize the pending request map. There are at most 256 outstanding submissions per native client, and the GUI allows one. Callbacks receive owned copies after data locks are released. A callback may post work to the owner, and must never synchronously disconnect or join its own thread. Both client and server keep their own balanced WinsockRuntime alive until the sockets have closed.

## Deadlines and limitations

Sockets use nonblocking I/O with readiness checks. The client shares one five-second deadline across connect and handshake. A cancellation token is polled at intervals of up to 50 ms during those waits. The server limits initial handshakes to five seconds. Established connections can be idle indefinitely. Once a frame starts it must complete within five seconds. Partial reads and writes resume at the correct offset until completion or failure. A failed transfer ends that stream. The client allows up to five seconds for a send, and uses up to 100 ms for a graceful disconnect.

The accept loop checks for shutdown at least every 60 ms while idle. Each server write has a 400 ms deadline and shutdown notices have 80 ms per peer. A slow recipient is shut down on the first failed write. Serialized broadcasts can delay other messages while that deadline runs. No application heartbeat is sent. A silent network partition can take time to detect, especially while idle. Use Disconnect and rejoin if a connection becomes unresponsive. There is no message history, retransmission or host migration.
