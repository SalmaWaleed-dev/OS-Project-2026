#include "NavigationController.h"
#include <QStackedWidget>
#include <utility>

namespace nexora {

NavigationController::NavigationController(QStackedWidget *stack, QObject *parent)
    : QObject(parent), stack_(stack)
{
    Q_ASSERT(stack_);
    if (stack_->count()) stack_->setCurrentIndex(static_cast<int>(Page::Home));
}

void NavigationController::navigateTo(Page target)
{
    if (target != Page::Chat) request({target, system_});
}

void NavigationController::openNetworkSetup()
{
    request({Page::Setup, ChatSystem::Network});
}

void NavigationController::openLocalSetup()
{
    request({Page::Setup, ChatSystem::Local});
}

void NavigationController::goHome()
{
    request({Page::Home, system_});
}

void NavigationController::request(Destination target)
{
    if (pending_ || (target.page == page_ && target.system == system_)) return;
    if (active_ || connecting_) {
        // Preserve the old selection through confirmation, cancellation and
        // native teardown. Only sessionEnded commits the pending destination.
        pending_ = target;
        if (active_) emit disconnectConfirmationRequired();
        else emit cancellationRequired();
        return;
    }
    display(target);
}

void NavigationController::goBack()
{
    if (pending_) return;
    if (page_ == Page::Chat) navigateTo(Page::Setup);
    else if (page_ == Page::Setup || history_.isEmpty()) goHome();
    else display(history_.takeLast(), false);
}

void NavigationController::setConnecting(bool connecting)
{
    if (!active_) connecting_ = connecting;
}

void NavigationController::openChat()
{
    if (pending_) return;
    connecting_ = false;
    active_ = true;
    display({Page::Chat, system_});
}

void NavigationController::cancelNavigation()
{
    pending_.reset();
}

void NavigationController::sessionEnded()
{
    connecting_ = active_ = false;
    const auto target = std::exchange(pending_, std::nullopt);
    if (target) display(*target);
    else if (page_ == Page::Chat) display({Page::Setup, system_});
}

void NavigationController::display(Destination target, bool remember)
{
    if (target.page == Page::Home || target.page == Page::Setup ||
        target.page == Page::Chat) {
        history_.clear();
    } else if (remember) {
        // Never return to an ended chat from an auxiliary page.
        history_.append({page_ == Page::Chat ? Page::Setup : page_, system_});
        if (history_.size() > 16) history_.removeFirst();
    }
    if (target.system != system_) {
        system_ = target.system;
        emit selectedSystemChanged(system_);
    }
    page_ = target.page;
    stack_->setCurrentIndex(static_cast<int>(page_));
    emit pageChanged(page_);
}

} // namespace nexora
