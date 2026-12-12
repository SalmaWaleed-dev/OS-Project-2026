#include "StatusIndicator.h"
#include "gui/Theme.h"
#include <QPainter>

namespace nexora {
StatusIndicator::StatusIndicator(Style style, QWidget *parent)
    : QPushButton(parent), style_(style) {
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    updateAppearance();
}

void StatusIndicator::setStatus(ConnectionStatus status, ChatSystem system) {
    system_ = system;
    status_ = status;
    updateAppearance();
}

void StatusIndicator::setUsername(const QString &name) {
    username_ = name;
    updateAppearance();
}

void StatusIndicator::setScale(qreal scale) {
    scale_ = scale;
    update();
}

QString StatusIndicator::getStatusText() const {
    switch (status_) {
    case ConnectionStatus::Connecting: return tr("Connecting…");
    case ConnectionStatus::Disconnecting: return tr("Disconnecting…");
    case ConnectionStatus::Error: return tr("Connection error");
    case ConnectionStatus::Connected:
        if (style_ == Style::Footer)
            return system_ == ChatSystem::Network ? tr("Connected to Server") : tr("Local Chat Active");
        return system_ == ChatSystem::Network ? tr("Online") : tr("Active");
    case ConnectionStatus::Disconnected: return tr("Disconnected");
    }
    return {};
}

QColor StatusIndicator::getStatusColor() const {
    switch (status_) {
    case ConnectionStatus::Connected:
        return style_ == Style::Pill ? QColor("#00dca5") : QColor("#00e753");
    case ConnectionStatus::Connecting:
    case ConnectionStatus::Disconnecting: return QColor("#ffc64c");
    case ConnectionStatus::Error: return QColor("#ff517c");
    case ConnectionStatus::Disconnected: return QColor("#9696b9");
    }
    return {};
}

void StatusIndicator::updateAppearance() {
    const QString prefix = style_ == Style::Header ? username_ + ", " : QString();
    setAccessibleName(prefix + getStatusText() + tr(", show room details"));
    update();
}

void StatusIndicator::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal s = scale_, w = width(), h = height();
    const bool pill = style_ == Style::Pill;
    const bool focus = hasFocus();
    const QRectF bounds = QRectF(rect()).adjusted(2*s, 2*s, -2*s, -2*s);
    if (pill) {
        QLinearGradient fill(0, 0, 0, h);
        fill.setColorAt(0, QColor("#064648"));
        fill.setColorAt(0.6, QColor("#002830"));
        fill.setColorAt(1, QColor("#024445"));
        p.setBrush(fill);
        p.setPen(QPen(QColor("#07716c"), 1.7*s));
        p.drawRoundedRect(bounds, h/2, h/2);
    }
    if (underMouse() || focus) {
        p.setBrush(QColor(129, 126, 255, 24));
        p.setPen(QPen(focus ? QColor("#af87ff") : QColor(Qt::transparent), 2*s));
        const qreal radius = pill ? h/2 : 14*s;
        p.drawRoundedRect(bounds, radius, radius);
    }
    auto dot = [&](qreal x, qreal y, qreal r, QColor color) {
        QColor halo = color;
        halo.setAlpha(54);
        QRadialGradient glow(x, y, r*1.65);
        glow.setColorAt(0.5, halo);
        glow.setColorAt(1, Qt::transparent);
        p.setBrush(glow);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(x,y), r*1.65, r*1.65);
        p.setBrush(color);
        p.setPen(QPen(color.lighter(120), s));
        p.drawEllipse(QPointF(x,y), r, r);
    };
    auto line = [&](const QString &value, qreal x, qreal y, qreal size, int weight, QColor color) {
        p.setFont(theme::font(size*s, weight));
        p.setPen(color);
        const QRectF textBox(x, y-18*s, w-x-6*s, 36*s);
        const auto text = p.fontMetrics().elidedText(value, Qt::ElideRight, qRound(textBox.width()));
        p.drawText(textBox, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, text);
    };
    const QColor white("#fafaff");
    if (style_ == Style::Header) {
        dot(19*s, h/2-18*s, 9*s, QColor("#dd9114"));
        line(username_, 35*s, h/2-18*s, 25, 700, white);
        dot(19*s, h/2+19*s, 9*s, getStatusColor());
        line(getStatusText(), 40*s, h/2+19*s, 22, 400, white);
    } else if (style_ == Style::Footer) {
        dot(31*s, h/2, 11*s, getStatusColor());
        line(getStatusText(), 55*s, h/2, 21, 400, white);
    } else {
        dot(34*s, h/2, 10*s, getStatusColor());
        line(getStatusText(), 60*s, h/2, 24, 700, QColor("#21ee9d"));
    }
}
}
