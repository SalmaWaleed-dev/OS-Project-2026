#pragma once

#include "common/Callbacks.h"
#include "common/Constants.h"
#include <QMetaType>
#include <QString>

namespace nexora {

enum class Page { Home, Setup, Chat, About, Settings };

struct SessionConfig {
    ChatSystem system = ChatSystem::Network;
    UserRole role = UserRole::Join;
    QString username;
    QString serverIp = QStringLiteral("127.0.0.1");
    int port = DefaultPort;
    QString roomId;
};

} // namespace nexora

Q_DECLARE_METATYPE(nexora::Page)
Q_DECLARE_METATYPE(nexora::ChatSystem)
Q_DECLARE_METATYPE(nexora::UserRole)
Q_DECLARE_METATYPE(nexora::ConnectionStatus)
Q_DECLARE_METATYPE(nexora::MessageType)
Q_DECLARE_METATYPE(nexora::Message)
Q_DECLARE_METATYPE(nexora::UserInfo)
Q_DECLARE_METATYPE(nexora::UserList)
Q_DECLARE_METATYPE(nexora::SessionConfig)

namespace nexora {

inline void registerMetaTypes()
{
    qRegisterMetaType<Page>();
    qRegisterMetaType<ChatSystem>();
    qRegisterMetaType<UserRole>();
    qRegisterMetaType<ConnectionStatus>();
    qRegisterMetaType<MessageType>();
    qRegisterMetaType<Message>();
    qRegisterMetaType<UserInfo>();
    qRegisterMetaType<UserList>();
    qRegisterMetaType<SessionConfig>();
}

} // namespace nexora
