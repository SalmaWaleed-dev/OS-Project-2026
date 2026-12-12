#pragma once

#include <QDialog>

namespace nexora {

class DisconnectDialog final : public QDialog {
    Q_OBJECT
public:
    explicit DisconnectDialog(bool host, QWidget *parent = nullptr);
};

} // namespace nexora
