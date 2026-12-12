#include "MainWindow.h"
#include "WindowChrome.h"
#include "components/Sidebar.h"
#include "pages/HomePage.h"
#include "pages/SetupPage.h"
#include "pages/ChatPage.h"
#include "pages/SettingsPage.h"
#include "pages/AboutPage.h"
#include "dialogs/ErrorDialog.h"
#include "dialogs/DisconnectDialog.h"
#include "dialogs/SessionDetailsDialog.h"
#include "integration/NavigationController.h"
#include "integration/LocalChatController.h"
#include "integration/NetworkChatController.h"
#include <QCloseEvent>
#include <QDateTime>
#include <QHBoxLayout>
#include <QPainterPath>
#include <QScreen>
#include <QSettings>
#include <QStackedWidget>
#include <QTimer>

namespace nexora {
MainWindow::MainWindow(QWidget *parent): QMainWindow(parent) {
    setWindowTitle("Nexora");
    setWindowFlags(Qt::Window|Qt::FramelessWindowHint|Qt::WindowMinMaxButtonsHint|Qt::WindowCloseButtonHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setMinimumSize(800,450);
    const auto avail=screen()->availableGeometry().size();
    QSize size(1440,810);
    if (size.width()>avail.width() || size.height()>avail.height())
        size.scale(avail*.96, Qt::KeepAspectRatio);
    resize(size);
    setupLayout();
    createPages();
    nav_=new NavigationController(stack_,this);
    network_=new NetworkChatController(this);
    local_=new LocalChatController(this);
    connectSignals();
    updateSidebar();
}
void MainWindow::setupLayout() {
    frame_=new QWidget(this);
    setCentralWidget(frame_);
    auto *outer=new QVBoxLayout(frame_);
    outer->setContentsMargins(1,1,1,1);
    outer->setSpacing(0);
    title_=new TitleBar(frame_);outer->addWidget(title_);
    auto *row=new QHBoxLayout;
    row->setSpacing(0);
    rail_=new Sidebar(frame_);row->addWidget(rail_);
    stack_=new QStackedWidget(frame_);
    stack_->setObjectName("pages");
    row->addWidget(stack_,1);
    outer->addLayout(row,1);
    edge_=new Edge(this);
}
void MainWindow::createPages() {
    stack_->addWidget(home_=new HomePage);
    stack_->addWidget(setup_=new SetupPage);
    stack_->addWidget(chat_=new ChatPage);
    stack_->addWidget(about_=new AboutPage);
    stack_->addWidget(settings_=new SettingsPage);
}
void MainWindow::resizeEvent(QResizeEvent *e) {
    QMainWindow::resizeEvent(e);
    title_->setFixedHeight(qRound(qBound(34.,height()*60./810.,width()*.06)));
    rail_->setFixedWidth(qRound(width()*250./1440.));
    QPainterPath outline;
    double radius=isMaximized()?0:width()*.0145;
    outline.addRoundedRect(QRectF(rect()),radius,radius);
    frame_->setMask(QRegion(outline.toFillPolygon().toPolygon()));
    edge_->setGeometry(rect());edge_->raise();
}
void MainWindow::updateSidebar() {
    rail_->setActiveSystem(nav_->selectedSystem());
    rail_->setActivePage(nav_->currentPage());
    if(nav_->currentPage()==Page::Setup) {
        setup_->setChatSystem(nav_->selectedSystem());
        setup_->focusUsername();
    }
    if(nav_->currentPage()==Page::Settings) settings_->load();
}
void MainWindow::connectSignals() {
    connect(home_,&HomePage::networkSelected,nav_,&NavigationController::openNetworkSetup);
    connect(home_,&HomePage::localSelected,nav_,&NavigationController::openLocalSetup);
    connect(rail_,&Sidebar::homeRequested,nav_,&NavigationController::goHome);
    connect(rail_,&Sidebar::networkRequested,nav_,&NavigationController::openNetworkSetup);
    connect(rail_,&Sidebar::localRequested,nav_,&NavigationController::openLocalSetup);
    connect(rail_,&Sidebar::settingsRequested,this,[this]{nav_->navigateTo(Page::Settings);});
    connect(rail_,&Sidebar::aboutRequested,this,[this]{nav_->navigateTo(Page::About);});
    connect(settings_,&SettingsPage::backRequested,nav_,&NavigationController::goBack);
    connect(settings_,&SettingsPage::saved,setup_,&SetupPage::resetForm);
    connect(about_,&AboutPage::backRequested,nav_,&NavigationController::goBack);
    connect(setup_,&SetupPage::backRequested,nav_,&NavigationController::goBack);
    connect(setup_,&SetupPage::startSessionRequested,this,&MainWindow::start);
    connect(nav_,&NavigationController::pageChanged,this,&MainWindow::updateSidebar);
    connect(nav_,&NavigationController::disconnectConfirmationRequired,this,[this]{confirmDisconnect(false);});
    connect(nav_,&NavigationController::cancellationRequired,this,[this]{if(active_)active_->disconnectSession();});
    connect(chat_,&ChatPage::disconnectRequested,nav_,&NavigationController::goBack);
    connect(chat_,&ChatPage::backRequested,nav_,&NavigationController::goBack);
    connect(chat_,&ChatPage::detailsRequested,this,&MainWindow::showDetails);
    connect(chat_,&ChatPage::sendMessageRequested,this,[this](QString text){
        if(active_) active_->sendMessage(text);
        else chat_->sendFinished(false);
    });
    for(auto *controller : {network_,local_}) {
        connect(controller,&IChatController::currentUserUpdated,this,[this](UserInfo user){
            user_=user;chat_->setCurrentUser(user);rail_->setCurrentUser(user);
        });
        connect(controller,&IChatController::roomInfoUpdated,this,[this](QString room){
            roomInfo_=room;
            chat_->updateRoomInfo(room);
        });
        connect(controller,&IChatController::connectionStatusChanged,chat_,&ChatPage::updateConnectionStatus);
        connect(controller,&IChatController::connectionStatusChanged,rail_,&Sidebar::updateStatus);
        connect(controller,&IChatController::sessionStarted,this,[this]{
            QSettings().setValue("username",QString::fromStdString(user_.username));
            nav_->openChat();
            if (active_==local_ && user_.role==UserRole::Host) showDetails();
        });
        connect(controller,&IChatController::messageReceived,chat_,&ChatPage::displayMessage);
        connect(controller,&IChatController::usersUpdated,chat_,&ChatPage::updateUsers);
        connect(controller,&IChatController::errorOccurred,this,&MainWindow::showError);
        connect(controller,&IChatController::sendAccepted,this,[this]{chat_->sendFinished(true);});
        connect(controller,&IChatController::sendRejected,this,[this](quint64,QString reason){
            chat_->sendFinished(false);showError(reason);
        });
        connect(controller,&IChatController::sessionEnded,this,&MainWindow::end);
    }
}
void MainWindow::start(SessionConfig config) {
    if (active_ || closing_ || config.system!=nav_->selectedSystem()) return;
    active_=config.system==ChatSystem::Network?network_:local_;
    chat_->clearChat();chat_->setChatSystem(config.system);
    setup_->setLoading(true);
    nav_->setConnecting(true);
    active_->startSession(config);
}
void MainWindow::end() {
    active_=nullptr;
    if(confirmation_) {confirmation_->blockSignals(true);confirmation_->close();}
    if(details_) details_->close();
    user_={};roomInfo_.clear();
    chat_->clearChat();
    rail_->clearCurrentUser();
    setup_->setLoading(false);
    nav_->sessionEnded();
    if(closing_) QTimer::singleShot(0,this,&QWidget::close);
    else if(nav_->currentPage()==Page::Setup) setup_->focusUsername();
}
void MainWindow::showError(const QString& error) {
    if(closing_) return;
    auto *d=new ErrorDialog(error,this);
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->open();
}
void MainWindow::showDetails() {
    if(!active_ || !active_->isConnected() || details_)return;
    auto addresses=active_==local_?QStringList{roomInfo_}:active_->endpoints();
    details_=new SessionDetailsDialog(nav_->selectedSystem(),addresses,active_->localOnly(),this);
    details_->setAttribute(Qt::WA_DeleteOnClose);
    connect(details_,&QDialog::finished,this,[this]{details_.clear();});
    details_->open();
}
void MainWindow::confirmDisconnect(bool closing) {
    if(!active_) {end();return;}
    if(confirmation_ || closing_)return;
    confirmation_=new DisconnectDialog(user_.role==UserRole::Host,this);
    confirmation_->setAttribute(Qt::WA_DeleteOnClose);
    // A closed WA_DeleteOnClose dialog survives until DeferredDelete. Clear the guard
    // synchronously so cancelling can be followed immediately by another request.
    connect(confirmation_,&QDialog::rejected,this,[this]{
        confirmation_.clear();
        nav_->cancelNavigation();
    });
    connect(confirmation_,&QDialog::accepted,this,[this,closing]{
        confirmation_.clear();
        closing_=closing;
        if(active_)active_->disconnectSession();
    });
    confirmation_->open();
}
void MainWindow::closeEvent(QCloseEvent *e) {
    if(!active_) { e->accept();return; }
    e->ignore();
    if(closing_) return;
    if(active_->isConnected()) confirmDisconnect(true);
    else {closing_=true;active_->disconnectSession();}
}

void MainWindow::preview(Page page,ChatSystem system) {
    // Only invoked by the explicit command-line screenshot mode. No network or mapping is opened.
    bool local=system==ChatSystem::Local;
    setup_->clearPreviewName();
    if(page!=Page::Home) {
        if(local)nav_->openLocalSetup();else nav_->openNetworkSetup();
    }
    UserList users={{1,local?"Sara":"Ahmed",UserRole::Host},{2,local?"Mona":"Sara"},{3,local?"Ali":"Omar"}};
    if(!local) users.push_back({4,"Youssef"});
    rail_->setCurrentUser(page==Page::Chat?users.front():UserInfo{1,"Sara"});
    rail_->updateStatus(ConnectionStatus::Connected);
    if(page!=Page::Chat) return;
    chat_->setChatSystem(system);chat_->setCurrentUser(users.front());
    nav_->openChat();chat_->updateConnectionStatus(ConnectionStatus::Connected);chat_->updateUsers(users);
    chat_->setInputEnabled(false);
    uint64_t id=0;
    auto message=[&](int sender,std::string body,int hour,int minute) {
        auto stamp=QDateTime(QDate::currentDate(),QTime(hour,minute)).toSecsSinceEpoch();
        chat_->displayMessage({++id,users[sender].userId,users[sender].username,std::move(body),stamp});
    };
    if(local) {
        message(0,"Hi in local chat! 👋",23,2);
        message(1,"Nice! Shared memory is working. 🔥",23,3);
        message(2,"And the synchronization is perfect! ✅",23,3);
    } else {
        message(0,"Hi everyone! 👋",22,24);
        message(1,"Hello Ahmed! 👋",22,25);
        message(2,"Great! The network chat is working. ✅",22,25);
        message(0,"Perfect! 🎉",22,26);
    }
}
}
