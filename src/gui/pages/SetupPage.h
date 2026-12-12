#pragma once
#include "gui/Theme.h"
#include "integration/QtTypes.h"
class QLineEdit;
namespace nexora {
class ChoiceCard;
class SetupPage final : public theme::Canvas {
    Q_OBJECT
public:
    explicit SetupPage(QWidget* parent=nullptr);
    void setChatSystem(ChatSystem);
    void setLoading(bool value);
    void resetForm();
    void focusUsername();
    void clearPreviewName();
    void showValidationError(const QString& message);
    bool validateInputs();
    SessionConfig buildSessionConfig(UserRole role) const;
signals:
    void startSessionRequested(SessionConfig config);
    void backRequested();
private:
    void arrange() override;
    void decorate(QPainter&) override;
    void chooseRole(UserRole);
    QPushButton *back_;
    QLabel *title_, *subtitle_, *role_, *counter_, *error_;
    QLineEdit *input_;
    ChoiceCard *host_, *join_;
    SessionConfig config_;
    bool loading_=false;
};
}
