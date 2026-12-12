#include "SettingsPage.h"
#include "common/Constants.h"
#include <QLineEdit>
#include <QSettings>
namespace nexora {
SettingsPage::SettingsPage(QWidget *p):Canvas(p) {
    setObjectName("settingsPage");
    back_=theme::backButton(this);
    connect(back_,&QPushButton::clicked,this,&SettingsPage::backRequested);
    title_=label(tr("Settings"));
    userLabel_=label(tr("Last username")); portLabel_=label(tr("Default port"));notice_=label("");
    username_=new QLineEdit(this); port_=new QLineEdit(this);
    username_->setObjectName("lastUsername");port_->setObjectName("defaultPort");
    username_->setAccessibleName(userLabel_->text());port_->setAccessibleName(portLabel_->text());
    username_->setPlaceholderText(tr("Optional"));
    save_=new QPushButton(tr("Save"),this); reset_=new QPushButton(tr("Reset"),this);
    for(auto *b: {save_,reset_}) { b->setProperty("action",true); b->setCursor(Qt::PointingHandCursor); }
    reset_->setProperty("secondary",true);
    connect(save_,&QPushButton::clicked,this,&SettingsPage::save);
    connect(reset_,&QPushButton::clicked,this,&SettingsPage::reset);
    load();
}
void SettingsPage::arrange() {
    place(back_,{26,17,36,36}); place(title_,{115,36,446,47},27.8,800);
    place(userLabel_,{120,94,436,26},16,700);place(username_,{176,125,324,41},16);
    place(portLabel_,{120,180,436,26},16,700);place(port_,{176,211,324,41},16);
    place(save_,{343,278,126,39},15,700);place(reset_,{207,278,126,39},15);
    place(notice_,{75,335,526,30},14);
}
void SettingsPage::load() {
    QSettings s;username_->setText(s.value("username").toString());
    port_->setText(s.value("port",DefaultPort).toString());notice_->clear();
}
void SettingsPage::reset() {
    username_->clear();port_->setText(QString::number(DefaultPort));save();
}
void SettingsPage::save() {
    auto name=username_->text().trimmed(); int port=port_->text().toInt();
    if (auto r=validateUsername(name.toStdString()); !name.isEmpty() && !r) {
        notice_->setText(QString::fromStdString(r.message));return;
    }
    if(auto r=validatePort(port); !r) {notice_->setText(QString::fromStdString(r.message));return;}
    QSettings s; s.setValue("username",name);s.setValue("port",port);s.sync();
    if(s.status()!=QSettings::NoError) {notice_->setText(tr("Unable to save settings."));return;}
    notice_->setText(tr("Settings saved."));emit saved();
}
}
