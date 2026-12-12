#pragma once
#include "gui/Theme.h"
class QLineEdit;
namespace nexora {
class SettingsPage final: public theme::Canvas {
    Q_OBJECT
public:
    explicit SettingsPage(QWidget* parent=nullptr);
    void load();
signals:
    void backRequested();
    void saved();
private:
    void arrange() override;
    void save();
    void reset();
    QPushButton *back_, *save_, *reset_;
    QLineEdit *username_, *port_;
    QLabel *title_, *userLabel_, *portLabel_, *notice_;
};
}
