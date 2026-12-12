#pragma once

#include "IChatController.h"

namespace nexora {

class NetworkChatController final : public ThreadedChatController {
    Q_OBJECT
public:
    explicit NetworkChatController(QObject *parent = nullptr);
};

} // namespace nexora
