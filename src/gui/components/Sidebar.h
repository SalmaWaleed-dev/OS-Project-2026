#pragma once
#include "integration/QtTypes.h"
#include <QWidget>
#include <QPixmap>
#include <array>
class QPushButton;
namespace nexora {
class Sidebar final : public QWidget {
    Q_OBJECT
public:
    explicit Sidebar(QWidget *parent=nullptr);
    void setCurrentUser(UserInfo);
    void clearCurrentUser();
    void updateStatus(ConnectionStatus);
    void setActivePage(Page);
    void setActiveSystem(ChatSystem system);
signals:
    void homeRequested();
    void networkRequested();
    void localRequested();
    void aboutRequested();
    void settingsRequested();
private:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void arrange();
    std::array<QPushButton*,5> buttons_;
    QString name_;
    ChatSystem system_=ChatSystem::Network;
    Page page_=Page::Home;
    ConnectionStatus status_=ConnectionStatus::Disconnected;
    QPixmap bg_{":/images/rail.png"};
};
}
