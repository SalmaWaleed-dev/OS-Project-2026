#pragma once

#include <QDialog>

namespace nexora {

class ErrorDialog final : public QDialog {
    Q_OBJECT
public:
    explicit ErrorDialog(QString message, QWidget *parent = nullptr);
};

} // namespace nexora
