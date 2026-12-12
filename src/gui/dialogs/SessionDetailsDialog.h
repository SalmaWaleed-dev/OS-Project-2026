#pragma once

#include "integration/QtTypes.h"

#include <QDialog>
#include <QStringList>

class QLineEdit;
class QLabel;

namespace nexora {

class SessionDetailsDialog final : public QDialog {
    Q_OBJECT
public:
    explicit SessionDetailsDialog(SessionConfig config, QWidget *parent = nullptr);
    SessionDetailsDialog(ChatSystem system, QStringList endpointsOrRoomIds,
                         bool localOnly, QWidget *parent = nullptr);
    SessionConfig config() const { return config_; }

public slots:
    void accept() override;

private:
    void showError(QLineEdit *field, const Result &result);

    SessionConfig config_;
    QLineEdit *ip_ = nullptr;
    QLineEdit *port_ = nullptr;
    QLineEdit *room_ = nullptr;
    QLabel *error_ = nullptr;
};

} // namespace nexora
