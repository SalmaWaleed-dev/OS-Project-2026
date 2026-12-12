#include "UserItem.h"
#include "gui/Theme.h"
#include <QPainter>
#include <QTextBoundaryFinder>

namespace nexora {
UserItem::UserItem(QWidget *parent) : QWidget(parent) {
    setObjectName("userItem");
}

void UserItem::setUser(const UserInfo &user) {
    user_ = user;
    refresh();
}

void UserItem::setCurrentUser(uint32_t currentUserId) {
    currentUserId_ = currentUserId;
    refresh();
}

void UserItem::updateOnlineStatus(bool online) {
    user_.isOnline = online;
    refresh();
}

QString UserItem::generateInitials() const {
    const auto text = QString::fromStdString(user_.username);
    QTextBoundaryFinder graphemes(QTextBoundaryFinder::Grapheme, text);
    return text.left(graphemes.toNextBoundary()).toUpper();
}

void UserItem::refresh() {
    const bool self = user_.userId != 0 && currentUserId_ == user_.userId;
    const bool host = user_.role == UserRole::Host;
    name_ = QString::fromStdString(user_.username) + (self ? tr(" (You)") : "");
    setProperty("host", host);
    setProperty("self", self);
    setAccessibleName(name_ + (host ? tr(", host") : "") + (user_.isOnline ? "" : tr(", offline")));
    setToolTip(accessibleName().toHtmlEscaped());
    update();
}

void UserItem::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal s = height()/67.0, cy = height()/2.0;
    if (!user_.isOnline)
        p.setOpacity(.6);
    static const QColor colors[] = {
        QColor("#00766c"), QColor("#08a28a"), QColor("#00bfc0"), QColor("#c420ec"),
        QColor("#6f4de3"), QColor("#028ad2"), QColor("#104bc7"), QColor("#9b29e7"),
        QColor("#00c846"), QColor("#4466be")
    };
    const auto id = user_.userId;
    const QColor shade = property("local").toBool() && id==3 ? QColor("#00c846")
        : colors[(id - 1) % std::size(colors)];
    QLinearGradient fill(0, 10*s, 0, 56*s);
    fill.setColorAt(0, shade.darker(148));
    fill.setColorAt(1, shade.lighter(120));
    const QPointF center(53*s, cy);
    p.setPen(QPen(shade.lighter(112), s));
    p.setBrush(fill);
    p.drawEllipse(center, 22*s, 22*s);
    theme::icon(p, "profile", QRectF(39*s, cy-14*s, 28*s, 28*s), Qt::white);

    const bool host = user_.role == UserRole::Host;
    const qreal right = width() - (host ? 79 : 18)*s;
    if (host)
        theme::icon(p, "crown", QRectF(width()-69*s, cy-15*s, 32*s, 30*s), QColor("#ffcc18"));
    p.setPen(QColor("#fafaff"));
    p.setFont(theme::font(25*s));
    const QRectF label(91*s, 0, qMax(0., right-91*s), height());
    const auto text = p.fontMetrics().elidedText(name_, Qt::ElideMiddle, qRound(label.width()));
    p.drawText(label, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, text);
}
}
