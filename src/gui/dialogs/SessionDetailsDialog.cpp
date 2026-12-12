#include "SessionDetailsDialog.h"
#include "DialogUi.h"

#include <QClipboard>
#include <QComboBox>
#include <QGuiApplication>
#include <QLineEdit>
#include <QTimer>
#include <algorithm>
#include <utility>

namespace nexora {
namespace {

QLineEdit *field(QVBoxLayout *layout, const QString &name, const QString &caption,
                 const QString &value) {
    auto *label = dialogUi::label(layout, caption, name + "Label");
    label->setFont(theme::font(16, 700));
    auto *edit = new QLineEdit(value, layout->parentWidget());
    edit->setObjectName(name);
    edit->setAccessibleName(caption);
    edit->setFont(theme::font(18));
    edit->setMinimumHeight(44);
    label->setBuddy(edit);
    layout->addWidget(edit);
    return edit;
}

} // namespace

SessionDetailsDialog::SessionDetailsDialog(SessionConfig config, QWidget *parent)
    : QDialog(parent), config_(std::move(config)) {
    const bool network = config_.system == ChatSystem::Network;
    const bool host = config_.role == UserRole::Host;
    setProperty("transport",network?"network":"local");
    auto *layout = dialogUi::setup(this, "sessionDetailsDialog",
                                   host ? tr("Create Room") : tr("Join Room"));
    if (network) {
        if (host) {
            dialogUi::label(layout, tr("Choose a TCP port for your room on a trusted network."),
                            "parameterHint");
        } else {
            ip_ = field(layout, "ipInput", tr("Host IPv4 address"), config_.serverIp);
            ip_->setPlaceholderText(tr("IPv4 address or IP:port"));
        }
        port_ = field(layout, "portInput", tr("Port"), QString::number(config_.port));
        port_->setInputMethodHints(Qt::ImhDigitsOnly);
        if (ip_) {
            // The host shares one copyable endpoint. A paste should fill both fields.
            connect(ip_, &QLineEdit::textEdited, this, [this](const QString &value) {
                if (value.count(':') != 1) return;
                const auto address = value.section(':', 0, 0).trimmed();
                const auto number = value.section(':', 1, 1).trimmed();
                if (number.isEmpty() || !validateIPv4(address.toStdString())) return;
                ip_->setText(address);
                port_->setText(number);
            });
        }
    } else {
        dialogUi::label(layout, host
            ? tr("Nexora will create a room ID for this device.")
            : tr("Ask the host for the room ID. You must both be signed in to the same desktop session."),
            "parameterHint");
        if (!host) {
            room_ = field(layout, "roomIdInput", tr("Room ID"), config_.roomId);
            room_->setPlaceholderText(tr("Enter the room ID"));
        }
    }
    error_ = dialogUi::label(layout, {}, "validationError");
    error_->setStyleSheet("color: #ff91ae;");
    error_->hide();
    auto *row = dialogUi::actions(layout);
    auto *cancel = dialogUi::action(row, tr("Cancel"), "cancelButton", "secondary");
    auto *submit = dialogUi::action(row, host ? tr("Create Room") : tr("Join Room"), "continueButton");
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(submit, &QPushButton::clicked, this, &SessionDetailsDialog::accept);
    submit->setDefault(true);
    for (QLineEdit *input : {ip_, port_, room_}) {
        if (input) connect(input, &QLineEdit::textEdited, error_, &QLabel::hide);
    }
    if (auto *first = ip_ ? ip_ : port_ ? port_ : room_) {
        first->setFocus();
        first->selectAll();
    }
}

void SessionDetailsDialog::showError(QLineEdit *field, const Result &result) {
    error_->setText(QString::fromStdString(result.message));
    error_->show();
    field->setAccessibleDescription(error_->text());
    field->setFocus();
    field->selectAll();
    adjustSize();
}

void SessionDetailsDialog::accept() {
    SessionConfig candidate = config_;
    if (ip_) {
        candidate.serverIp = ip_->text().trimmed();
        const auto result = validateIPv4(candidate.serverIp.toStdString());
        if (!result) return showError(ip_, result);
    }
    if (port_) {
        const QString text = port_->text().trimmed();
        const bool digits = std::all_of(text.cbegin(), text.cend(), [](QChar c) {
            return c >= u'0' && c <= u'9';
        });
        // Reject invalid pasted values as a whole. Do not silently truncate a port.
        candidate.port = digits ? text.toInt() : 0;
        const auto result = validatePort(candidate.port);
        if (!result) return showError(port_, result);
    }
    if (room_) {
        candidate.roomId = room_->text().trimmed();
        const auto result = validateRoomId(candidate.roomId.toStdString());
        if (!result) return showError(room_, result);
    }
    config_ = std::move(candidate);
    QDialog::accept();
}

SessionDetailsDialog::SessionDetailsDialog(ChatSystem system, QStringList values,
                                           bool localOnly, QWidget *parent)
    : QDialog(parent) {
    const bool network = system == ChatSystem::Network;
    setProperty("transport",network?"network":"local");
    auto *layout = dialogUi::setup(this, "sessionDetailsDialog",
                                  network ? tr("Network Chat") : tr("Local Chat"));
    values.removeAll(QString());
    values.removeDuplicates();
    QString hint;
    if (!network)
        hint = tr("Share this ID only with people using the same desktop session on this device.");
    else if (localOnly || (values.size() == 1 && values.first().startsWith("127.")))
        hint = tr("Local testing only. This address works on this device.");
    else if (values.size() > 1)
        hint = tr("Choose the address on the same trusted network as your guests.");
    else
        hint = tr("Use this address and port to join from the same trusted network.");
    dialogUi::label(layout, hint, "detailsHint");
    const auto caption = network ? tr("Host IPv4 address and port") : tr("Room ID");
    QComboBox *selector = nullptr;
    if (values.size() > 1) {
        auto *label = dialogUi::label(layout, caption, "endpointLabel");
        selector = new QComboBox(this);
        selector->setObjectName("endpointSelector");
        selector->setAccessibleName(caption);
        selector->setMinimumHeight(44);
        selector->addItems(values);
        label->setBuddy(selector);
        layout->addWidget(selector);
    } else {
        auto *value = field(layout, "roomValue", caption, values.value(0));
        value->setReadOnly(true);
        value->setPlaceholderText(tr("Unavailable"));
    }
    auto *row = dialogUi::actions(layout);
    auto *close = dialogUi::action(row, tr("Close"), "closeButton", "secondary");
    auto *copy = dialogUi::action(row, tr("Copy"), "copyButton");
    copy->setEnabled(!values.isEmpty());
    close->setDefault(true);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    auto *reset = new QTimer(this);
    reset->setSingleShot(true);
    connect(reset, &QTimer::timeout, copy, [copy] { copy->setText(tr("Copy")); });
    if (selector)
        connect(selector, &QComboBox::currentIndexChanged, copy, [copy] { copy->setText(tr("Copy")); });
    connect(copy, &QPushButton::clicked, this, [copy, reset, selector, value = values.value(0)] {
        QGuiApplication::clipboard()->setText(selector ? selector->currentText() : value);
        copy->setText(tr("Copied"));
        reset->start(1800);
    });
}

} // namespace nexora
