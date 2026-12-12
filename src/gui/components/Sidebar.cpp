#include "Sidebar.h"
#include "gui/Theme.h"
#include <QTextBoundaryFinder>
#include <QPainterPath>

namespace nexora {
class NavButton final : public QPushButton {
public:
    NavButton(QString label,QString symbol,QWidget *parent):QPushButton(label,parent),symbol_(symbol) {
        setObjectName(symbol+"Nav");setCheckable(true);setAutoExclusive(true);
        setCursor(Qt::PointingHandCursor);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        p.scale(width()/140.,height()/44.);
        QRectF r(8,1,123,41);
        if (isChecked()) {
            QLinearGradient fill(8,0,131,23);
            fill.setColorAt(0,"#a939ff");fill.setColorAt(.25,"#5303ba");
            fill.setColorAt(.78,"#3210ae");fill.setColorAt(1,"#4220d4");
            theme::roundFill(p,r,9,fill,theme::gradient(r,"#f795ff","#4d30d8"));
            p.save();QPainterPath outline;outline.addRoundedRect(r,9,9);p.setClipPath(outline);theme::glow(p,r,9,QColor(170,98,255,126),14);p.restore();
        } else if (underMouse() || isDown()) {
            theme::roundFill(p,r,9,QColor(89,55,192,92),QColor("#643cc7"));
        }
        if(hasFocus()) theme::roundFill(p,r,9,Qt::NoBrush,QColor("#e5dfff"),1.3);
        theme::icon(p,symbol_,{19,12,20,20},isChecked()?"#fffaff":"#bfa4fa");
        p.setPen(isChecked()?Qt::white:QColor("#e1def8"));
        p.setFont(theme::font(123,isChecked()?700:400));
        p.scale(.1,.1);p.drawText(QRectF(495,0,835,440),Qt::AlignVCenter|Qt::AlignLeft,text());
    }
private:
    QString symbol_;
};
Sidebar::Sidebar(QWidget *parent) : QWidget(parent) {
    setObjectName("sidebar");
    buttons_={new NavButton(tr("Home"),"home",this),new NavButton(tr("Network Chat"),"network",this),
              new NavButton(tr("Local Chat"),"local",this),new NavButton(tr("About"),"about",this),
              new NavButton(tr("Settings"),"settings",this)};
    connect(buttons_[0],&QPushButton::clicked,this,&Sidebar::homeRequested);
    connect(buttons_[1],&QPushButton::clicked,this,&Sidebar::networkRequested);
    connect(buttons_[2],&QPushButton::clicked,this,&Sidebar::localRequested);
    connect(buttons_[3],&QPushButton::clicked,this,&Sidebar::aboutRequested);
    connect(buttons_[4],&QPushButton::clicked,this,&Sidebar::settingsRequested);
    for (auto *b:buttons_) connect(b,&QPushButton::clicked,this,[this]{setActivePage(page_);});
    clearCurrentUser(); setActivePage(Page::Home);
}
void Sidebar::setActivePage(Page page) {
    page_=page;
    int focus=page==Page::Chat?(system_==ChatSystem::Network?1:2):page==Page::About?3:page==Page::Settings?4:0;
    buttons_[focus]->setChecked(true);
    arrange();update();
}
void Sidebar::setActiveSystem(ChatSystem system) {system_=system;setActivePage(page_);}
void Sidebar::updateStatus(ConnectionStatus status){status_=status;update();}
void Sidebar::setCurrentUser(UserInfo u) {
    name_=QString::fromStdString(u.username);setAccessibleName(name_);update();
}
void Sidebar::clearCurrentUser() {
    name_=tr("Guest");setAccessibleName(name_);updateStatus(ConnectionStatus::Disconnected);
}
void Sidebar::resizeEvent(QResizeEvent*) { arrange(); }
void Sidebar::arrange() {
    qreal s=qMin(width()/141.,height()/419.);
    int centers[]={168,212,254,322,359};
    if(page_==Page::Chat) for(auto &center:centers) center-=10;
    for(int i=0;i<5;i++)
        buttons_[i]->setGeometry(qRound(width()/2.-70*s),qRound((centers[i]-22)*s),qRound(140*s),qRound(44*s));
}
void Sidebar::paintEvent(QPaintEvent*) {
    QPainter p(this);p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
    p.drawPixmap(rect(),bg_);
    double s=qMin(width()/141.,height()/419.);
    p.translate(width()/2.-70*s,0);p.scale(s,s);
    if(page_==Page::Chat) p.translate(0,-2);
    QRectF avatar(46,21,50,50);
    theme::glow(p,avatar,25,QColor(123,29,253,126),12);
    QRadialGradient fill(60,52,40);fill.setColorAt(0,"#21105e");fill.setColorAt(.73,"#3115a5");fill.setColorAt(1,"#873cff");
    theme::roundFill(p,avatar,25,fill,theme::gradient(avatar,"#7139ee","#29117d"));
    QLinearGradient sheen(91,22,69,51);
    sheen.setColorAt(.05,"#d788ff");sheen.setColorAt(.55,Qt::transparent);
    theme::roundFill(p,avatar,25,Qt::NoBrush,sheen,1.45);
    int divider=page_==Page::Chat ? 280:289;
    p.setPen(QColor("#262956"));p.drawLine(16,divider,124,divider);
    p.setPen(QColor("#0c1e4e"));p.drawLine(140,0,140,423);
    p.setPen(Qt::white);p.scale(.1,.1);
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme,name_);
    p.setFont(theme::font(263,700));p.drawText(QRectF{455,202,510,510},Qt::AlignCenter,name_.left(finder.toNextBoundary()).toUpper());
    p.setFont(theme::font(153,700));
    p.drawText(QRectF(50,795,1300,230),Qt::AlignCenter,p.fontMetrics().elidedText(name_,Qt::ElideRight,1270));
    bool live=status_==ConnectionStatus::Connected;
    QString label=live?tr("Online"):status_==ConnectionStatus::Connecting?tr("Connecting"):status_==ConnectionStatus::Disconnecting?tr("Leaving"):tr("Offline");
    p.setFont(theme::font(111));int x=(1400-p.fontMetrics().horizontalAdvance(label)-147)/2;
    p.drawText(QRectF(x+146,1040,1050,208),Qt::AlignVCenter|Qt::AlignLeft,label);
    p.setPen(Qt::NoPen);p.setBrush(live?QColor("#00e950"):QColor("#8985ad"));
    p.drawEllipse(QPointF(x+50,1145),48,48);
    if (buttons_[0]->isChecked() || page_==Page::Chat) {
        int y=buttons_[0]->isChecked()?168:system_==ChatSystem::Network?204:246;
        theme::glow(p,QRectF(80,y*10-190,1230,395),85,QColor(131,37,255,167),117);
    }
}
}
