#pragma once

#include "common/ChatTypes.h"
#include <QPushButton>

namespace nexora {

// Each version is also a keyboard-accessible shortcut to the room details.
class StatusIndicator final : public QPushButton {
    Q_OBJECT
public:
    enum class Style { Header, Footer, Pill };
    explicit StatusIndicator(Style style, QWidget *parent = nullptr);
    void setStatus(ConnectionStatus status, ChatSystem system);
    void setUsername(const QString &name);
    void setScale(qreal scale);
    QString getStatusText() const;
    QColor getStatusColor() const;

protected:
    void paintEvent(QPaintEvent *) override;

private:
    void updateAppearance();
    Style style_;
    ChatSystem system_ = ChatSystem::Network;
    ConnectionStatus status_ = ConnectionStatus::Disconnected;
    QString username_;
    qreal scale_ = 1;
};
}
