#pragma once
namespace nexora {
enum class ChatSystem { Network, Local };
enum class UserRole { Host, Join };
enum class ConnectionStatus { Disconnected, Connecting, Connected, Disconnecting, Error };
enum class MessageType { JoinRequest, JoinAccepted, JoinRejected, ChatMessage, UserJoined,
                         UserLeft, UserList, Disconnect, RoomClosed, Error };
}
