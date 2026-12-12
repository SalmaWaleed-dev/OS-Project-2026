# Technical agreement

Windows 11 x64, C++17 and Qt 6 Widgets. One process per user and at most one live session per window. P01/P02 own the TCP registry, serialized broadcasts, authenticated host loopback and receiving threads. P03/P04 own a fixed-width v1 map, single named binary semaphore, multi-reader ring and generation-specific wake events. P05 owns the Qt boundary, navigation, presentation and build. Linux equivalents enable testing outside Windows.

All native operations report Result. A new session installs its Callbacks before connecting. Callbacks take values outside locks, must return promptly, and never tear down a session synchronously. Request IDs correlate a send with server echo or a local queue commit. The UI shows only receiver echoes. Closing a host ends its room. Never transfer data between transports. Each live identity comes from the backend.

Names are trimmed, case sensitive, unique and limited to 49 UTF-8 bytes. Messages preserve whitespace up to 255 bytes. Both require valid UTF-8, no NUL and nonblank content. IDs and timestamps use the widths in common headers. One host and nine guests, 100 slots, default port 5050, v1, 65536-byte maximum JSON, five-second initial deadline. Plain TCP assumes trusted peers. Local participants share a session and trust boundary. No persistence beyond settings.
