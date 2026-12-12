#pragma once

#include "common/UserInfo.h"
#include <QWidget>

namespace nexora {
class UserItem final : public QWidget {
    Q_OBJECT
public:
    explicit UserItem(QWidget *parent = nullptr);
    void setUser(const UserInfo &user);
    void setCurrentUser(uint32_t currentUserId);
    void updateOnlineStatus(bool online);
    QString generateInitials() const;

protected:
    void paintEvent(QPaintEvent *) override;

private:
    void refresh();
    UserInfo user_;
    uint32_t currentUserId_ = 0;
    QString name_;
};
}
