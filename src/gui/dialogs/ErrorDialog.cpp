#include "ErrorDialog.h"
#include "DialogUi.h"

#include <QScrollArea>

namespace nexora {

ErrorDialog::ErrorDialog(QString message, QWidget *parent) : QDialog(parent) {
    auto *layout = dialogUi::setup(this, "errorDialog", tr("Nexora"));
    if (message.trimmed().isEmpty()) message = tr("The operation failed. Please try again.");
    auto *body = dialogUi::label(layout, message, "errorMessage");
    body->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    setAccessibleDescription(message);
    // Keep the acknowledgement reachable even for long server descriptions.
    if (body->heightForWidth(380) > 180 || message.size() > 300) {
        layout->removeWidget(body);
        auto *viewport = new QScrollArea(this);
        viewport->setFrameShape(QFrame::NoFrame);
        viewport->setFixedHeight(180);
        body->setMinimumSize(376, body->heightForWidth(376));
        viewport->setWidgetResizable(true);
        viewport->setWidget(body);
        layout->addWidget(viewport);
    }
    auto *ok = dialogUi::action(dialogUi::actions(layout), tr("OK"), "okButton");
    ok->setDefault(true);
    ok->setFocus();
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
}

} // namespace nexora
