#include "DisconnectDialog.h"
#include "DialogUi.h"

namespace nexora {

DisconnectDialog::DisconnectDialog(bool host, QWidget *parent) : QDialog(parent) {
    auto *layout = dialogUi::setup(this, "disconnectDialog",
                                   host ? tr("Close this room?") : tr("Leave this room?"));
    auto *message = dialogUi::label(layout, host
        ? tr("You’re the host. Closing the room will disconnect everyone and clear the conversation.")
        : tr("Disconnecting clears this conversation on your device. Other participants can keep chatting."),
        "disconnectMessage");
    setAccessibleDescription(message->text());
    auto *row = dialogUi::actions(layout);
    auto *cancel = dialogUi::action(row, tr("Cancel"), "cancelButton", "secondary");
    auto *disconnect = dialogUi::action(row, tr("Disconnect"), "confirmDisconnect", "danger");
    // An extra Enter while the window opens must never close a live room.
    cancel->setDefault(true);
    cancel->setFocus();
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(disconnect, &QPushButton::clicked, this, &QDialog::accept);
}

} // namespace nexora
