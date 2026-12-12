#include "NetworkChatController.h"

namespace nexora {

NetworkChatController::NetworkChatController(QObject *parent)
    : ThreadedChatController(ChatSystem::Network, parent)
{
}

} // namespace nexora
