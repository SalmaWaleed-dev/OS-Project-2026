#include "LocalChatController.h"

namespace nexora {

LocalChatController::LocalChatController(QObject *parent)
    : ThreadedChatController(ChatSystem::Local, parent)
{
}

} // namespace nexora
