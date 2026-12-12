#pragma once

#include "IChatController.h"

namespace nexora {

class LocalChatController final : public ThreadedChatController {
    Q_OBJECT
public:
    explicit LocalChatController(QObject *parent = nullptr);
};

} // namespace nexora
