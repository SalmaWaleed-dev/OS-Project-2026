#include "SetupPage.h"
#include "gui/components/ChoiceCard.h"
#include "gui/dialogs/SessionDetailsDialog.h"
#include <QLineEdit>
#include <QSettings>
namespace nexora {
SetupPage::SetupPage(QWidget* parent): Canvas(parent) {
    setObjectName("setupPage");
    back_=theme::backButton(this);
    connect(back_, &QPushButton::clicked,this,&SetupPage::backRequested);
    title_=label(tr("Choose Your Username"));
    subtitle_=label(tr("Enter a username to continue"));
    subtitle_->setStyleSheet("color:#e5d7ff");
    input_=new QLineEdit(this);
    input_->setObjectName("usernameInput");
    input_->setAccessibleName(tr("Username"));
    input_->setPlaceholderText(tr("Enter your username..."));
    input_->setStyleSheet("color:#faf7ff; background:transparent; border:0; padding:0; selection-background-color:#6043ca;");
    auto palette=input_->palette();
    palette.setColor(QPalette::PlaceholderText,QColor("#b9bbe0"));
    input_->setPalette(palette);
    role_=label(tr("Choose Your Role"));
    counter_=label("");error_=label("");
    error_->setStyleSheet("color:#ff92b8");
    host_=new ChoiceCard(ChoiceCard::Host,this);
    join_=new ChoiceCard(ChoiceCard::Join,this);
    connect(host_,&QPushButton::clicked,this,[this]{ chooseRole(UserRole::Host); });
    connect(join_,&QPushButton::clicked,this,[this]{ chooseRole(UserRole::Join); });
    connect(input_, &QLineEdit::textChanged,this,[this](const QString &text) {
        error_->clear();
        const auto n=text.trimmed().toUtf8().size();
        counter_->setText(n>=35?QString("%1 / 49").arg(n):"");
        counter_->setStyleSheet(n>MaxUsernameBytes?"color:#ff85a4":"color:#d9ccff");
    });
    resetForm();
}
void SetupPage::arrange() {
    place(back_,{26,17,36,36});
    place(title_,{43,31,590,38},27.2,800);
    place(subtitle_,{50,70,576,26},17.7);
    place(input_,{203,120,320,43},16.3);
    place(counter_,{468,168,80,18},11.5);
    place(error_,{52,167,412,21},12.3,700);
    place(role_,{231,190,214,30},19.2,700);
    place(host_,{74,222,270,195});
    place(join_,{345,222,270,195});
}
void SetupPage::decorate(QPainter& p) {
    rules(p,205,92,false);
    theme::glow(p,QRectF(137,117,402,49),18,QColor(56,28,188,64),6);
    QRectF field(137,117,402,49);
    theme::roundFill(p,field,18,QColor(11,16,48,190),theme::gradient(field,"#a264ff","#5d58c9"),1.2);
    QRectF tile(155,127,33,29);
    theme::roundFill(p,tile,10,theme::gradient(tile,"#251e76","#130f44"),QColor("#412b8a"),.6);
    theme::icon(p,"profile",{158,128,27,27},"#eee3ff");
    p.setPen(Qt::NoPen);p.setBrush(QColor("#32276b"));p.drawEllipse(QPointF(171.5,135),2.7,3.7);
    p.drawRoundedRect(QRectF(165.5,145,12,6),3,3);
}
void SetupPage::resetForm() {
    QSettings s;
    config_.port=s.value("port",DefaultPort).toInt();
    input_->setText(s.value("username").toString());
    error_->clear();
}
void SetupPage::setChatSystem(ChatSystem value) { config_.system=value; error_->clear(); }
void SetupPage::clearPreviewName() { input_->clear(); }
void SetupPage::focusUsername() { input_->setFocus(); }
void SetupPage::setLoading(bool value) {
    loading_=value;
    input_->setEnabled(!value);
    host_->setEnabled(!value);join_->setEnabled(!value);
    host_->setBusy(value && config_.role==UserRole::Host);
    join_->setBusy(value && config_.role==UserRole::Join);
}
void SetupPage::showValidationError(const QString& message) {
    error_->setText(message); focusUsername();
}
bool SetupPage::validateInputs() {
    auto check = validateUsername(input_->text().toStdString());
    if(!check) showValidationError(QString::fromStdString(check.message));
    return bool(check);
}
SessionConfig SetupPage::buildSessionConfig(UserRole role) const {
    auto c=config_; c.role=role; c.username=input_->text().trimmed(); return c;
}
void SetupPage::chooseRole(UserRole role) {
    if (loading_ || !validateInputs()) return;
    config_=buildSessionConfig(role);
    error_->clear();
    if(config_.system==ChatSystem::Local && role==UserRole::Host) {
        emit startSessionRequested(config_); return;
    }
    auto *details=new SessionDetailsDialog(config_,this);
    details->setAttribute(Qt::WA_DeleteOnClose);
    connect(details,&QDialog::accepted,this,[this,details]{
        config_=details->config();
        emit startSessionRequested(config_);
    });
    details->open();
}
}
