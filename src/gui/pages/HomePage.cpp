#include "HomePage.h"
#include "gui/components/ChoiceCard.h"

namespace nexora {
namespace {
class Wordmark final : public QLabel {
public:
    explicit Wordmark(QWidget *parent): QLabel("Nexora",parent) {
        setAccessibleName(text());
    }
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        QLinearGradient ink(0,height()*.18,0,height()*.86);
        ink.setColorAt(0,QColor("#fff4ff"));
        ink.setColorAt(.62,QColor("#ebcbf5"));
        ink.setColorAt(1,QColor("#e0a6ef"));
        painter.setPen(QPen(ink,1));
        auto f=font();
        f.setStretch(106);
        painter.setFont(f);
        painter.drawText(rect(),Qt::AlignCenter,text());
    }
};
}
HomePage::HomePage(QWidget *parent) : Canvas(parent,"home") {
    setObjectName("homePage");
    heading_=new Wordmark(this);
    subtitle_=label(tr("Multi-Threaded Chat Application"));
    subtitle_->setStyleSheet("color:#e4d9ff");
    slogan_=label(tr("Connect . Chat . Communicate."));
    mode_=label(tr("Choose Chat Mode"));
    network_=new ChoiceCard(ChoiceCard::Network,this);
    local_=new ChoiceCard(ChoiceCard::Local,this);
    connect(network_,&QPushButton::clicked,this,&HomePage::networkSelected);
    connect(local_,&QPushButton::clicked,this,&HomePage::localSelected);
}
void HomePage::arrange() {
    place(heading_,{115,77,446,56},46,800);
    place(subtitle_,{70,128,536,27},18.2);
    place(slogan_,{70,161,536,24},14.5);
    place(mode_,{230,196,216,30},19,700);
    place(network_,{63,227,281,189});
    place(local_,{344,227,271,189});
}
void HomePage::decorate(QPainter &p) {
    p.drawPixmap(QRectF(265,12,134,79),logo_,logo_.rect());
    rules(p,212,109,true);
}
}
