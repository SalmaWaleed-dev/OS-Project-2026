#pragma once

#include "QtTypes.h"
#include <QObject>
#include <QList>
#include <optional>

class QStackedWidget;

namespace nexora {

class NavigationController final : public QObject {
    Q_OBJECT
public:
    explicit NavigationController(QStackedWidget *stack, QObject *parent = nullptr);
    Page currentPage() const { return page_; }
    ChatSystem selectedSystem() const { return system_; }
    bool isActive() const { return active_; }
    bool isConnecting() const { return connecting_; }

public slots:
    void navigateTo(Page target);
    void openNetworkSetup();
    void openLocalSetup();
    void openChat();
    void goBack();
    void goHome();
    void setConnecting(bool connecting);
    void cancelNavigation();
    void sessionEnded();

signals:
    void pageChanged(Page page);
    void selectedSystemChanged(ChatSystem system);
    void disconnectConfirmationRequired();
    void cancellationRequired();

private:
    struct Destination {
        Page page;
        ChatSystem system;
    };
    void request(Destination target);
    void display(Destination target, bool remember = true);

    QStackedWidget *const stack_;
    Page page_ = Page::Home;
    ChatSystem system_ = ChatSystem::Network;
    QList<Destination> history_;
    std::optional<Destination> pending_;
    bool connecting_ = false;
    bool active_ = false;
};

} // namespace nexora
