#pragma once

#include "common/Message.h"
#include <QWidget>
class QLabel;
class QTextEdit;

namespace nexora {
class MessageBubble final : public QWidget {
    Q_OBJECT
public:
    MessageBubble(const Message &message, bool ownMessage, ChatSystem system,
                  QWidget *parent = nullptr);
    // Geometries are in the scroll content widget's logical coordinates.
    void positionInRow(int rowWidth, int top, qreal scale);
    bool isOwnMessage() const { return own_; }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    bool own_;
    QLabel *sender_;
    QLabel *time_;
    QTextEdit *body_;
    QString senderName_;
    qreal scale_ = 1;
};
}
