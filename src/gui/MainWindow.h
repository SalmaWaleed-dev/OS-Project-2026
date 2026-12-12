#pragma once
#include "integration/QtTypes.h"
#include <QMainWindow>
#include <QPointer>
class QStackedWidget;
class QDialog;
namespace nexora {
class NavigationController;
class Sidebar;
class HomePage;
class SetupPage;
class ChatPage;
class SettingsPage;
class AboutPage;
class IChatController;
class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent=nullptr);
    void preview(Page,ChatSystem);
protected:
    void closeEvent(QCloseEvent*) override;
    void resizeEvent(QResizeEvent*) override;
private:
    void setupLayout();
    void createPages();
    void connectSignals();
    void start(SessionConfig);
    void end();
    void confirmDisconnect(bool closing);
    void showError(const QString&);
    void showDetails();
    void updateSidebar();
    QWidget *frame_, *title_, *edge_;
    QStackedWidget *stack_;
    Sidebar *rail_;
    HomePage *home_;
    SetupPage *setup_;
    ChatPage *chat_;
    SettingsPage *settings_;
    AboutPage *about_;
    NavigationController *nav_;
    IChatController *network_, *local_, *active_=nullptr;
    UserInfo user_;
    QString roomInfo_;
    QPointer<QDialog> confirmation_, details_;
    bool closing_=false;
};
}
