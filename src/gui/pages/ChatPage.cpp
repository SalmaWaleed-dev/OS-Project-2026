#include "ChatPage.h"
#include "gui/Theme.h"
#include "gui/components/ChatInput.h"
#include "gui/components/MessageBubble.h"
#include "gui/components/StatusIndicator.h"
#include "gui/components/UserItem.h"

#include <QDateTime>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>

namespace nexora {
namespace {
class DisconnectButton final : public QPushButton {
public:
    explicit DisconnectButton(QWidget *parent) : QPushButton(tr("Disconnect"), parent) {
        setObjectName("disconnectButton");
        setCursor(Qt::PointingHandCursor);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal s = height()/63.;
        if (!isEnabled())
            p.setOpacity(.65);
        QLinearGradient surface(0, 0, 0, height());
        surface.setColorAt(0, QColor("#590b30"));
        surface.setColorAt(.53, QColor("#350722"));
        surface.setColorAt(1, QColor("#5b0a2b"));
        const QRectF outline = QRectF(rect()).adjusted(2*s,2*s,-2*s,-2*s);
        p.setPen(QPen(hasFocus() ? QColor("#ffa7c3") : QColor("#ca2454"), 2*s));
        p.setBrush(surface);
        p.drawRoundedRect(outline, 29*s,29*s);
        if (underMouse()) {
            p.setBrush(QColor(255,48,100,43));
            p.drawRoundedRect(outline, 29*s,29*s);
        }

        p.scale(s,s);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#fa567c"), 3.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        QPainterPath door;
        door.moveTo(42,26);
        door.lineTo(42,20);
        door.lineTo(29,20);
        door.lineTo(29,43);
        door.lineTo(42,43);
        door.lineTo(42,37);
        door.moveTo(38,31.5);
        door.lineTo(54,31.5);
        door.moveTo(49,26);
        door.lineTo(54,31.5);
        door.lineTo(49,37);
        p.drawPath(door);
        p.resetTransform();
        p.setFont(theme::font(24*s,700));
        p.setPen(QColor("#ff6688"));
        p.drawText(QRectF(68*s,0,width()-70*s,height()), Qt::AlignVCenter | Qt::AlignLeft, text());
    }
};

QScrollArea *makeScrollArea(const char *name, QWidget *parent) {
    auto *area = new QScrollArea(parent);
    area->setObjectName(name);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setFrameShape(QFrame::NoFrame);
    area->setWidgetResizable(false);
    area->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    area->setWidget(new QWidget);
    area->widget()->setAutoFillBackground(false);
    area->viewport()->setAutoFillBackground(false);
    area->setStyleSheet("QScrollArea{background:transparent;border:none;padding:0;}"
                        "QScrollBar:vertical{background:transparent;width:8px;}"
                        "QScrollBar::handle:vertical{background:#5146ad;border-radius:4px;min-height:20px;}"
                        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical{height:0;}"
                        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical{background:transparent;}");
    return area;
}
}

ChatPage::ChatPage(QWidget *parent) : QWidget(parent) {
    setObjectName("chatPage");
    outer_ = new QVBoxLayout(this);
    outer_->setSizeConstraint(QLayout::SetNoConstraint);
    outer_->setSpacing(0);
    header_ = new QHBoxLayout;
    back_ = theme::backButton(this);
    profile_ = new StatusIndicator(StatusIndicator::Style::Header, this);
    profile_->setObjectName("roomDetails");
    active_ = new StatusIndicator(StatusIndicator::Style::Pill, this);
    active_->setObjectName("activePill");
    disconnect_ = new DisconnectButton(this);
    header_->addWidget(back_);
    header_->addWidget(profile_, 1);
    header_->addWidget(active_);
    header_->addWidget(disconnect_);
    outer_->addLayout(header_);

    columns_ = new QHBoxLayout;
    auto *people = new QVBoxLayout;
    people->setSpacing(0);
    usersTitle_ = new QLabel(this);
    usersTitle_->setObjectName("usersTitle");
    usersTitle_->setTextFormat(Qt::PlainText);
    usersTitle_->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);
    usersTitle_->setStyleSheet("color:#fbfbff; background:transparent; border:none;");
    people->addWidget(usersTitle_);
    users_ = makeScrollArea("userScroll",this);
    users_->setAccessibleName(tr("Room members"));
    people->addWidget(users_, 1);
    footer_ = new StatusIndicator(StatusIndicator::Style::Footer, this);
    footer_->setObjectName("roomFooter");
    people->addWidget(footer_);
    columns_->addLayout(people);

    conversation_ = new QVBoxLayout;
    messages_ = makeScrollArea("messageScroll",this);
    messages_->setAccessibleName(tr("Messages"));
    conversation_->addWidget(messages_, 1);
    input_ = new ChatInput(this);
    composer_ = new QHBoxLayout;
    composer_->addWidget(input_, 1);
    conversation_->addLayout(composer_);
    columns_->addLayout(conversation_, 1);
    outer_->addLayout(columns_, 1);
    setFocusProxy(input_);

    users_->viewport()->installEventFilter(this);
    messages_->viewport()->installEventFilter(this);
    connect(back_, &QPushButton::clicked, this, &ChatPage::backRequested);
    connect(disconnect_, &QPushButton::clicked, this, &ChatPage::disconnectRequested);
    for (auto *indicator : {profile_, footer_, active_})
        connect(indicator, &QPushButton::clicked, this, &ChatPage::detailsRequested);
    connect(input_, &ChatInput::messageSubmitted, this, &ChatPage::sendMessageRequested);
    applySystemTheme();
    updateRoomInfo({});
}

void ChatPage::setChatSystem(ChatSystem system) {
    currentSystem_ = system;
    applySystemTheme();
}

void ChatPage::applySystemTheme() {
    const bool local = currentSystem_ == ChatSystem::Local;
    usersTitle_->setText((local ? tr("Active Users (%1)") : tr("Online Users (%1)"))
                             .arg(userItems_.size()));
    users_->setProperty("system", local ? "local" : "network");
    updateConnectionStatus(status_);
    update();
}

void ChatPage::setCurrentUser(UserInfo user) {
    currentUser_ = std::move(user);
    profile_->setUsername(QString::fromStdString(currentUser_.username));
    for (auto *row : userItems_)
        row->setCurrentUser(currentUser_.userId);
}

void ChatPage::updateUsers(UserList users) {
    while (userItems_.size() > qsizetype(users.size()))
        delete userItems_.takeLast();
    int i = 0;
    for (const auto &user : users) {
        if (i == userItems_.size()) {
            auto *row = new UserItem(users_->widget());
            userItems_.append(row);
            row->show();
        }
        auto *row = userItems_[i++];
        row->setProperty("local",currentSystem_==ChatSystem::Local);
        row->setUser(user);
        row->setCurrentUser(currentUser_.userId);
    }
    layoutUsers();
    applySystemTheme();
}

void ChatPage::updateConnectionStatus(ConnectionStatus status) {
    const bool connected = status == ConnectionStatus::Connected;
    const bool changed = status != status_;
    status_ = status;
    for (auto *indicator : {profile_, active_, footer_}) {
        indicator->setStatus(status_, currentSystem_);
        indicator->setEnabled(connected);
    }
    active_->setVisible(connected && currentSystem_ == ChatSystem::Local);
    disconnect_->setEnabled(connected);
    setInputEnabled(connected);
    if (changed && connected)
        input_->focusEditor();
}

void ChatPage::updateRoomInfo(QString details) {
    QString tip = tr("Show and copy room details");
    if (!details.isEmpty())
        tip += "\n" + details;
    for (auto *indicator : {profile_, active_, footer_})
        indicator->setToolTip(tip);
}

void ChatPage::setInputEnabled(bool enabled) {
    input_->setInputEnabled(enabled && status_ == ConnectionStatus::Connected);
}

void ChatPage::sendFinished(bool accepted) {
    input_->sendFinished(accepted);
}

void ChatPage::clearChat() {
    updateConnectionStatus(ConnectionStatus::Disconnected);
    input_->clearMessage();
    lastMessageId_ = 0;
    qDeleteAll(bubbles_);
    bubbles_.clear();
    setCurrentUser({});
    updateUsers({});
    updateRoomInfo({});
    layoutMessages();
}

bool ChatPage::nearBottom() const {
    const auto *bar = messages_->verticalScrollBar();
    return bar->maximum()-bar->value() <= qRound(36*scale_);
}

void ChatPage::scrollToBottom() {
    auto *bar = messages_->verticalScrollBar();
    bar->setValue(bar->maximum());
}

void ChatPage::displayMessage(Message message) {
    // Each transport delivers monotonically increasing IDs. Only an echo adds an outgoing row.
    if (message.messageId != 0 && message.messageId <= lastMessageId_)
        return;
    if (message.messageId != 0)
        lastMessageId_ = message.messageId;
    const bool follow = nearBottom();
    const bool own = message.senderId != 0 && currentUser_.userId == message.senderId;
    auto *row = new MessageBubble(message, own, currentSystem_, messages_->widget());
    auto *bar = messages_->verticalScrollBar();
    const int gap = qRound(19*scale_);
    const int top = bubbles_.isEmpty() ? firstBubbleTop() :
                    bubbles_.last()->geometry().bottom()+gap+1;
    row->positionInRow(messages_->viewport()->width(), top, scale_);
    bubbles_.append(row);
    row->show();

    if (bubbles_.size() > HistoryLimit) {
        auto *oldest = bubbles_.takeFirst();
        const int offset = oldest->height()+gap;
        const int anchor = bar->value()-offset;
        delete oldest;
        for (auto *item : bubbles_)
            item->move(item->x(), item->y()-offset);
        if (!follow)
            bar->setValue(qMax(0,anchor));
    }
    resizeMessageArea();
    if (follow)
        scrollToBottom();
}

void ChatPage::addSystemMessage(QString text) {
    displayMessage({0,0,tr("System").toStdString(),text.toStdString(),QDateTime::currentSecsSinceEpoch()});
}

int ChatPage::firstBubbleTop() const {
    return qRound((currentSystem_ == ChatSystem::Local ? 45 : 27) * scale_);
}

void ChatPage::resizeMessageArea() {
    // Keep the scroll range tied to the last bubble rather than the inter-row gap.
    const int bottom = bubbles_.isEmpty() ? 0 : bubbles_.last()->geometry().bottom()+1;
    messages_->widget()->resize(messages_->viewport()->width(), bottom+qRound(2*scale_));
}

void ChatPage::layoutMessages() {
    const bool follow = nearBottom();
    const int w = messages_->viewport()->width();
    int y = firstBubbleTop();
    for (auto *row : bubbles_) {
        row->positionInRow(w,y,scale_);
        y += row->height()+qRound(19*scale_);
    }
    resizeMessageArea();
    if (follow)
        scrollToBottom();
}

void ChatPage::layoutUsers() {
    const int h = qRound(67*scale_);
    const int w = users_->viewport()->width();
    int y = 0;
    for (auto *row : userItems_) {
        row->setGeometry(0,y,w,h);
        y += h;
    }
    users_->widget()->resize(w,y);
}

bool ChatPage::eventFilter(QObject *object, QEvent *event) {
    if (event->type() == QEvent::Resize) {
        if (object == messages_->viewport())
            layoutMessages();
        if (object == users_->viewport())
            layoutUsers();
    }
    return QWidget::eventFilter(object,event);
}

void ChatPage::showEvent(QShowEvent *) {
    layoutMessages();
    layoutUsers();
    input_->focusEditor();
}

void ChatPage::resizeEvent(QResizeEvent *) {
    scale_ = qMax(.55, qMin(width()/1190., height()/750.));
    auto px = [this](int n) { return qRound(n*scale_); };
    outer_->setContentsMargins(px(9),0,px(4),px(17));
    header_->setContentsMargins(px(11),px(20),px(16),px(20));
    header_->setSpacing(px(24));
    back_->setFixedSize(px(61),px(61));
    disconnect_->setFixedSize(px(214),px(63));
    profile_->setFixedHeight(px(64));
    active_->setFixedSize(px(149),px(63));
    for (auto *indicator : {profile_, active_, footer_})
        indicator->setScale(scale_);
    columns_->setSpacing(px(21));
    usersTitle_->setFixedSize(px(334),px(84));
    usersTitle_->setContentsMargins(px(31),px(20),0,0);
    usersTitle_->setFont(theme::font(26*scale_,700));
    footer_->setFixedHeight(px(61));
    conversation_->setContentsMargins(0,px(4),0,0);
    conversation_->setSpacing(px(12));
    composer_->setContentsMargins(px(17),0,0,px(8));
    input_->setFixedHeight(px(121));
    input_->setScale(scale_);
    layoutUsers();
    layoutMessages();
}

void ChatPage::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal s = scale_;
    QLinearGradient background(0,0,width(),height());
    background.setColorAt(0, QColor("#070624"));
    background.setColorAt(.48, QColor("#050b2b"));
    background.setColorAt(.92, QColor("#040826"));
    background.setColorAt(1, QColor("#101562"));
    p.fillRect(rect(), background);
    QLinearGradient divider(0,0,width(),0);
    divider.setColorAt(0, QColor(25,29,85,35));
    divider.setColorAt(.75, QColor(56,73,162,88));
    divider.setColorAt(1, Qt::transparent);
    p.setPen(QPen(divider,1.2*s));
    p.drawLine(QPointF(0,103*s),QPointF(width(),103*s));

    const QRectF members = QRectF(usersTitle_->geometry().united(footer_->geometry()))
                              .adjusted(0,7*s,0,0);
    const QRectF list = members.adjusted(0,0,0,-footer_->height());
    QLinearGradient roster(list.topLeft(), list.bottomLeft());
    roster.setColorAt(0, QColor("#14164e"));
    roster.setColorAt(.15, QColor("#0b1339"));
    roster.setColorAt(.48, QColor("#091334"));
    roster.setColorAt(.75, QColor("#0a1548"));
    roster.setColorAt(.94, QColor("#0b1b66"));
    roster.setColorAt(1, QColor("#102087"));
    QLinearGradient border(list.topLeft(),list.bottomRight());
    border.setColorAt(0, QColor("#4d2a9f"));
    border.setColorAt(.55, QColor("#121e52"));
    border.setColorAt(.9, QColor("#1d2d84"));
    border.setColorAt(1, QColor("#4039bf"));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#030e31"));
    p.drawRoundedRect(members, 20*s,20*s);
    p.setBrush(roster);
    p.setPen(QPen(border, 1.7*s));
    p.drawRoundedRect(list, 21*s,21*s);
    theme::glow(p,list,21*s,QColor(49,46,165,72),16*s);
    QLinearGradient glint(list.bottomLeft(), list.bottomRight());
    glint.setColorAt(0, QColor("#2f34a7"));
    glint.setColorAt(.35, QColor("#0868de"));
    glint.setColorAt(.8, QColor("#2529bd"));
    glint.setColorAt(1, QColor("#4830c8"));
    p.setPen(QPen(glint,1.9*s));
    p.drawLine(list.bottomLeft(), list.bottomRight());

    const QRectF room = QRectF(messages_->geometry()).adjusted(-s,-3*s,0,2*s);
    QLinearGradient chat(room.topLeft(),room.topRight());
    chat.setColorAt(0, QColor("#070726"));
    chat.setColorAt(.55, QColor("#030925"));
    chat.setColorAt(1, QColor("#030e2c"));
    QLinearGradient edge(room.topLeft(),room.bottomRight());
    edge.setColorAt(0, QColor("#34206d"));
    edge.setColorAt(.35, QColor("#24347b"));
    edge.setColorAt(.64, QColor("#292156"));
    edge.setColorAt(1, QColor("#142559"));
    p.setBrush(chat);
    p.setPen(QPen(edge, 1.6*s));
    p.drawRoundedRect(room, 24*s,24*s);
    theme::glow(p,room,24*s,QColor(40,40,140,48),11*s);
}
}
