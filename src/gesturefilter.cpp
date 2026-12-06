/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "gesturefilter.h"

#include <kwin/effect/effecthandler.h>
#include <kwin/virtualdesktops.h>
#include <kwin/window.h>
#include <kwin/workspace.h>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QScopedValueRollback>

#include <algorithm>
#include <cmath>

namespace KWin
{

GnomeGesturesFilter::GnomeGesturesFilter()
    : InputEventFilter(InputFilterOrder::TabBox)
{
}

GnomeGesturesFilter::~GnomeGesturesFilter() = default;

void GnomeGesturesFilter::setSettings(const GestureSettings &settings)
{
    m_settings = settings;
}

void GnomeGesturesFilter::resetSwipeState()
{
    m_swipeState = SwipeState::Idle;
    m_origSwipeFingers = 0;
    m_forwardedSwipeFingers = 0;
    m_lockedAxis = Axis::None;
    m_forwardInvert = false;
    m_forwardSensitivity = 1.0;
    m_accumDelta = QPointF(0.0, 0.0);
    m_swipeBeginTime = std::chrono::microseconds{0};
    m_pendingSwipeAction = GestureAction::None;
    m_customSwipeTriggered = false;
}

void GnomeGesturesFilter::resetPinchState()
{
    m_pinchState = PinchState::Idle;
    m_origPinchFingers = 0;
    m_lastPinchScale = 1.0;
    m_pinchBeginTime = std::chrono::microseconds{0};
    m_pendingPinchAction = GestureAction::None;
    m_customPinchTriggered = false;
}

bool GnomeGesturesFilter::isOverviewActive() const
{
    if (!effects) {
        return false;
    }
    if (!effects->hasActiveFullScreenEffect()) {
        return false;
    }
    const QStringList active = effects->activeEffects();
    return active.contains(QStringLiteral("overview"));
}

bool GnomeGesturesFilter::isShowingDesktop() const
{
    if (auto *ws = workspace()) {
        return ws->showingDesktop();
    }
    return false;
}

uint GnomeGesturesFilter::virtualDesktopCount() const
{
    if (auto *vdm = VirtualDesktopManager::self()) {
        return vdm->count();
    }
    return 1;
}

QPointF GnomeGesturesFilter::transformSwipeDelta(const QPointF &delta) const
{
    qreal dx = delta.x();
    qreal dy = delta.y();

    if (m_settings.axisLockEnabled) {
        if (m_lockedAxis == Axis::Horizontal) {
            dy = 0.0;
        } else if (m_lockedAxis == Axis::Vertical) {
            dx = 0.0;
        }
    }

    const qreal sign = m_forwardInvert ? -1.0 : 1.0;
    dx *= m_forwardSensitivity * sign;
    dy *= m_forwardSensitivity * sign;
    return QPointF(dx, dy);
}

void GnomeGesturesFilter::forwardSwipeBegin(int fingerCount, std::chrono::microseconds time)
{
    auto *in = input();
    if (!in) {
        return;
    }
    QScopedValueRollback<bool> guard(m_forwarding, true);
    PointerSwipeGestureBeginEvent ev{fingerCount, time};
    in->processFilters(&InputEventFilter::swipeGestureBegin, &ev);
}

void GnomeGesturesFilter::forwardSwipeUpdate(const QPointF &delta, std::chrono::microseconds time)
{
    auto *in = input();
    if (!in) {
        return;
    }
    QScopedValueRollback<bool> guard(m_forwarding, true);
    PointerSwipeGestureUpdateEvent ev{delta, time};
    in->processFilters(&InputEventFilter::swipeGestureUpdate, &ev);
}

void GnomeGesturesFilter::forwardSwipeEnd(std::chrono::microseconds time)
{
    auto *in = input();
    if (!in) {
        return;
    }
    QScopedValueRollback<bool> guard(m_forwarding, true);
    PointerSwipeGestureEndEvent ev{time};
    in->processFilters(&InputEventFilter::swipeGestureEnd, &ev);
}

void GnomeGesturesFilter::forwardSwipeCancel(std::chrono::microseconds time)
{
    auto *in = input();
    if (!in) {
        return;
    }
    QScopedValueRollback<bool> guard(m_forwarding, true);
    PointerSwipeGestureCancelEvent ev{time};
    in->processFilters(&InputEventFilter::swipeGestureCancelled, &ev);
}

void GnomeGesturesFilter::forwardPinchBegin(int fingerCount, std::chrono::microseconds time)
{
    auto *in = input();
    if (!in) {
        return;
    }
    QScopedValueRollback<bool> guard(m_forwarding, true);
    PointerPinchGestureBeginEvent ev{fingerCount, time};
    in->processFilters(&InputEventFilter::pinchGestureBegin, &ev);
}

void GnomeGesturesFilter::forwardPinchUpdate(qreal scale, qreal angleDelta, const QPointF &delta, std::chrono::microseconds time)
{
    auto *in = input();
    if (!in) {
        return;
    }
    QScopedValueRollback<bool> guard(m_forwarding, true);
    PointerPinchGestureUpdateEvent ev{scale, angleDelta, delta, time};
    in->processFilters(&InputEventFilter::pinchGestureUpdate, &ev);
}

void GnomeGesturesFilter::forwardPinchEnd(std::chrono::microseconds time)
{
    auto *in = input();
    if (!in) {
        return;
    }
    QScopedValueRollback<bool> guard(m_forwarding, true);
    PointerPinchGestureEndEvent ev{time};
    in->processFilters(&InputEventFilter::pinchGestureEnd, &ev);
}

void GnomeGesturesFilter::forwardPinchCancel(std::chrono::microseconds time)
{
    auto *in = input();
    if (!in) {
        return;
    }
    QScopedValueRollback<bool> guard(m_forwarding, true);
    PointerPinchGestureCancelEvent ev{time};
    in->processFilters(&InputEventFilter::pinchGestureCancelled, &ev);
}

void GnomeGesturesFilter::beginNativeSwipeForward(int targetFingers, Axis lockedAxis, bool invertDir, qreal sensitivity, std::chrono::microseconds updateTime)
{
    m_swipeState = SwipeState::ForwardNative;
    m_forwardedSwipeFingers = targetFingers;
    m_lockedAxis = lockedAxis;
    m_forwardInvert = invertDir;
    m_forwardSensitivity = sensitivity;

    forwardSwipeBegin(targetFingers, m_swipeBeginTime);
    forwardSwipeUpdate(transformSwipeDelta(m_accumDelta), updateTime);
}

bool GnomeGesturesFilter::swipeGestureBegin(PointerSwipeGestureBeginEvent *event)
{
    if (m_forwarding || !event) {
        return false;
    }

    resetSwipeState();

    const int fingers = event->fingerCount;
    const bool interceptThree = (fingers == 3 && m_settings.enableThreeFingerFlow);
    const bool interceptFour = (fingers == 4 && m_settings.enableFourFingerGestures);

    if (!interceptThree && !interceptFour) {
        m_swipeState = SwipeState::Passthrough;
        return false;
    }

    m_swipeState = SwipeState::Buffering;
    m_origSwipeFingers = fingers;
    m_swipeBeginTime = event->time;
    return true;
}

void GnomeGesturesFilter::resolveBufferedSwipe(std::chrono::microseconds time)
{
    const qreal absX = std::abs(m_accumDelta.x());
    const qreal absY = std::abs(m_accumDelta.y());
    const bool isHorizontal = (absX >= absY);

    if (m_origSwipeFingers == 3) {
        if (isHorizontal) {
            if (virtualDesktopCount() > 1 || m_settings.singleDesktopHorizontalMode == 0) {
                // Native 1:1 virtual desktop switching (Slide effect)
                beginNativeSwipeForward(3, Axis::Horizontal, m_settings.invertHorizontal, m_settings.horizontalSensitivity, time);
                return;
            }
            // Single virtual desktop fallback: switch windows
            const bool isRight = m_settings.invertHorizontal ? (m_accumDelta.x() < 0.0) : (m_accumDelta.x() > 0.0);
            m_swipeState = SwipeState::CustomAction;
            m_lockedAxis = Axis::Horizontal;
            m_pendingSwipeAction = isRight ? GestureAction::NextWindow : GestureAction::PrevWindow;
            return;
        }

        // 3-finger vertical: GNOME 1:1 Overview / Grid / AppLauncher / ShowDesktop flow
        const bool isUp = m_settings.invertVertical ? (m_accumDelta.y() > 0.0) : (m_accumDelta.y() < 0.0);
        const bool overviewOpen = isOverviewActive();

        // If showing desktop is currently active, swiping up restores windows smoothly
        if (isUp && !overviewOpen && isShowingDesktop()) {
            m_swipeState = SwipeState::CustomAction;
            m_lockedAxis = Axis::Vertical;
            m_pendingSwipeAction = GestureAction::ShowDesktop;
            return;
        }

        if (isUp && !overviewOpen) {
            // Normal desktop -> 3-finger swipe up -> Native 1:1 Overview (mapped to KWin's 4-finger gesture)
            beginNativeSwipeForward(4, Axis::Vertical, m_settings.invertVertical, m_settings.verticalSensitivity, time);
            return;
        }

        if (!isUp && overviewOpen) {
            // Overview / Grid open -> 3-finger swipe down -> Native 1:1 close / step back
            beginNativeSwipeForward(4, Axis::Vertical, m_settings.invertVertical, m_settings.verticalSensitivity, time);
            return;
        }

        if (isUp && overviewOpen) {
            // Overview open -> 3-finger swipe up again -> Grid View (1:1) or App Launcher
            if (m_settings.overviewSecondUpAction == GestureAction::NativeGrid1to1
                || m_settings.overviewSecondUpAction == GestureAction::NativeOverview1to1) {
                beginNativeSwipeForward(4, Axis::Vertical, m_settings.invertVertical, m_settings.verticalSensitivity, time);
                return;
            }
            m_swipeState = SwipeState::CustomAction;
            m_lockedAxis = Axis::Vertical;
            m_pendingSwipeAction = m_settings.overviewSecondUpAction;
            return;
        }

        // Normal desktop -> 3-finger swipe down
        if (m_settings.threeFingerDownAction == GestureAction::NativeGrid1to1
            || m_settings.threeFingerDownAction == GestureAction::NativeOverview1to1) {
            beginNativeSwipeForward(4, Axis::Vertical, m_settings.invertVertical, m_settings.verticalSensitivity, time);
            return;
        }
        m_swipeState = SwipeState::CustomAction;
        m_lockedAxis = Axis::Vertical;
        m_pendingSwipeAction = m_settings.threeFingerDownAction;
        return;
    }

    // 4-finger swipe handling
    if (m_origSwipeFingers == 4) {
        GestureAction action = GestureAction::None;
        Axis axis = isHorizontal ? Axis::Horizontal : Axis::Vertical;

        if (isHorizontal) {
            const bool isRight = m_settings.invertHorizontal ? (m_accumDelta.x() < 0.0) : (m_accumDelta.x() > 0.0);
            action = isRight ? m_settings.fourFingerRightAction : m_settings.fourFingerLeftAction;
        } else {
            const bool isUp = m_settings.invertVertical ? (m_accumDelta.y() > 0.0) : (m_accumDelta.y() < 0.0);
            action = isUp ? m_settings.fourFingerUpAction : m_settings.fourFingerDownAction;
        }

        if (action == GestureAction::NativeOverview1to1 || action == GestureAction::NativeGrid1to1) {
            const bool inv = isHorizontal ? m_settings.invertHorizontal : m_settings.invertVertical;
            const qreal sens = isHorizontal ? m_settings.horizontalSensitivity : m_settings.verticalSensitivity;
            beginNativeSwipeForward(4, axis, inv, sens, time);
            return;
        }

        m_swipeState = SwipeState::CustomAction;
        m_lockedAxis = axis;
        m_pendingSwipeAction = action;
    }
}

bool GnomeGesturesFilter::swipeGestureUpdate(PointerSwipeGestureUpdateEvent *event)
{
    if (m_forwarding || !event) {
        return false;
    }

    switch (m_swipeState) {
    case SwipeState::Idle:
    case SwipeState::Passthrough:
        return false;

    case SwipeState::Buffering: {
        m_accumDelta += event->delta;
        const qreal dist = std::hypot(m_accumDelta.x(), m_accumDelta.y());
        if (dist >= m_settings.axisLockThreshold) {
            resolveBufferedSwipe(event->time);
        }
        return true;
    }

    case SwipeState::ForwardNative:
        forwardSwipeUpdate(transformSwipeDelta(event->delta), event->time);
        return true;

    case SwipeState::CustomAction: {
        m_accumDelta += event->delta;
        if (!m_customSwipeTriggered && m_pendingSwipeAction != GestureAction::None) {
            const qreal progress = (m_lockedAxis == Axis::Horizontal)
                ? std::abs(m_accumDelta.x())
                : std::abs(m_accumDelta.y());
            if (progress >= m_settings.customSwipeThreshold) {
                m_customSwipeTriggered = true;
                executeAction(m_pendingSwipeAction);
            }
        }
        return true;
    }
    }

    return false;
}

bool GnomeGesturesFilter::swipeGestureEnd(PointerSwipeGestureEndEvent *event)
{
    if (m_forwarding || !event) {
        return false;
    }

    const SwipeState state = m_swipeState;
    if (state == SwipeState::Idle || state == SwipeState::Passthrough) {
        resetSwipeState();
        return false;
    }

    if (state == SwipeState::ForwardNative) {
        forwardSwipeEnd(event->time);
    }

    resetSwipeState();
    return true;
}

bool GnomeGesturesFilter::swipeGestureCancelled(PointerSwipeGestureCancelEvent *event)
{
    if (m_forwarding || !event) {
        return false;
    }

    const SwipeState state = m_swipeState;
    if (state == SwipeState::Idle || state == SwipeState::Passthrough) {
        resetSwipeState();
        return false;
    }

    if (state == SwipeState::ForwardNative) {
        forwardSwipeCancel(event->time);
    }

    resetSwipeState();
    return true;
}

bool GnomeGesturesFilter::pinchGestureBegin(PointerPinchGestureBeginEvent *event)
{
    if (m_forwarding || !event) {
        return false;
    }

    resetPinchState();

    if (!m_settings.enablePinchGestures || event->fingerCount != 3) {
        m_pinchState = PinchState::Passthrough;
        return false;
    }

    m_pinchState = PinchState::Buffering;
    m_origPinchFingers = event->fingerCount;
    m_lastPinchScale = 1.0;
    m_pinchBeginTime = event->time;
    return true;
}

void GnomeGesturesFilter::resolveBufferedPinch(qreal scale, qreal angleDelta, const QPointF &delta, std::chrono::microseconds time)
{
    const bool isPinchIn = (scale < 1.0);
    const GestureAction action = isPinchIn
        ? m_settings.threeFingerPinchInAction
        : m_settings.threeFingerPinchOutAction;

    if (action == GestureAction::NativeOverview1to1 || action == GestureAction::NativeGrid1to1) {
        // KWin's built-in Overview 1:1 pinch uses 4 fingers
        m_pinchState = PinchState::ForwardNative;
        forwardPinchBegin(4, m_pinchBeginTime);
        forwardPinchUpdate(scale, angleDelta, delta, time);
        return;
    }

    m_pinchState = PinchState::CustomAction;
    m_pendingPinchAction = action;
}

bool GnomeGesturesFilter::pinchGestureUpdate(PointerPinchGestureUpdateEvent *event)
{
    if (m_forwarding || !event) {
        return false;
    }

    switch (m_pinchState) {
    case PinchState::Idle:
    case PinchState::Passthrough:
        return false;

    case PinchState::Buffering: {
        m_lastPinchScale = event->scale;
        if (std::abs(event->scale - 1.0) >= 0.04) {
            resolveBufferedPinch(event->scale, event->angleDelta, event->delta, event->time);
        }
        return true;
    }

    case PinchState::ForwardNative:
        forwardPinchUpdate(event->scale, event->angleDelta, event->delta, event->time);
        return true;

    case PinchState::CustomAction: {
        m_lastPinchScale = event->scale;
        if (!m_customPinchTriggered && m_pendingPinchAction != GestureAction::None) {
            if (std::abs(event->scale - 1.0) >= m_settings.pinchThreshold) {
                m_customPinchTriggered = true;
                executeAction(m_pendingPinchAction);
            }
        }
        return true;
    }
    }

    return false;
}

bool GnomeGesturesFilter::pinchGestureEnd(PointerPinchGestureEndEvent *event)
{
    if (m_forwarding || !event) {
        return false;
    }

    const PinchState state = m_pinchState;
    if (state == PinchState::Idle || state == PinchState::Passthrough) {
        resetPinchState();
        return false;
    }

    if (state == PinchState::ForwardNative) {
        forwardPinchEnd(event->time);
    }

    resetPinchState();
    return true;
}

bool GnomeGesturesFilter::pinchGestureCancelled(PointerPinchGestureCancelEvent *event)
{
    if (m_forwarding || !event) {
        return false;
    }

    const PinchState state = m_pinchState;
    if (state == PinchState::Idle || state == PinchState::Passthrough) {
        resetPinchState();
        return false;
    }

    if (state == PinchState::ForwardNative) {
        forwardPinchCancel(event->time);
    }

    resetPinchState();
    return true;
}

void GnomeGesturesFilter::invokeKWinShortcut(const QString &actionName)
{
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.kglobalaccel"),
        QStringLiteral("/component/kwin"),
        QStringLiteral("org.kde.kglobalaccel.Component"),
        QStringLiteral("invokeShortcut"));
    msg << actionName;
    QDBusConnection::sessionBus().asyncCall(msg);
}

void GnomeGesturesFilter::invokeAppLauncher()
{
    if (isOverviewActive()) {
        invokeKWinShortcut(QStringLiteral("Overview"));
    }
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.plasmashell"),
        QStringLiteral("/PlasmaShell"),
        QStringLiteral("org.kde.PlasmaShell"),
        QStringLiteral("activateLauncherMenu"));
    QDBusConnection::sessionBus().asyncCall(msg);
}

void GnomeGesturesFilter::invokeKRunner()
{
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.krunner"),
        QStringLiteral("/App"),
        QStringLiteral("org.kde.krunner.App"),
        QStringLiteral("display"));
    QDBusConnection::sessionBus().asyncCall(msg);
}

void GnomeGesturesFilter::executeAction(GestureAction action)
{
    auto *ws = workspace();

    switch (action) {
    case GestureAction::None:
        break;

    case GestureAction::NativeOverview1to1:
        invokeKWinShortcut(QStringLiteral("Overview"));
        break;

    case GestureAction::NativeGrid1to1:
        invokeKWinShortcut(QStringLiteral("Grid View"));
        break;

    case GestureAction::AppLauncher:
        invokeAppLauncher();
        break;

    case GestureAction::WindowExpose:
        invokeKWinShortcut(QStringLiteral("ExposeAll"));
        break;

    case GestureAction::ShowDesktop:
        if (ws) {
            ws->slotToggleShowDesktop();
        }
        break;

    case GestureAction::MaximizeWindow:
        if (ws) {
            Window *w = ws->activeWindow();
            if (w && !w->isDesktop() && !w->isDock()) {
                if (w->maximizeMode() != MaximizeFull) {
                    ws->slotWindowMaximize();
                }
            }
        }
        break;

    case GestureAction::RestoreOrMinimize:
        if (ws) {
            Window *w = ws->activeWindow();
            if (w && !w->isDesktop() && !w->isDock()) {
                if (w->isFullScreen()) {
                    ws->slotWindowFullScreen();
                } else if (w->maximizeMode() != MaximizeRestore) {
                    ws->slotWindowRestore();
                } else {
                    ws->slotWindowMinimize();
                }
            }
        }
        break;

    case GestureAction::FullscreenWindow:
        if (ws) {
            Window *w = ws->activeWindow();
            if (w && !w->isDesktop() && !w->isDock() && w->isFullScreenable()) {
                ws->slotWindowFullScreen();
            }
        }
        break;

    case GestureAction::QuickTileLeft:
        if (ws) {
            Window *w = ws->activeWindow();
            if (w && !w->isDesktop() && !w->isDock()) {
                ws->quickTileWindow(QuickTileFlag::Left);
            }
        }
        break;

    case GestureAction::QuickTileRight:
        if (ws) {
            Window *w = ws->activeWindow();
            if (w && !w->isDesktop() && !w->isDock()) {
                ws->quickTileWindow(QuickTileFlag::Right);
            }
        }
        break;

    case GestureAction::WindowToPrevDesktop:
        if (ws) {
            ws->slotWindowToDesktopLeft();
        }
        break;

    case GestureAction::WindowToNextDesktop:
        if (ws) {
            ws->slotWindowToDesktopRight();
        }
        break;

    case GestureAction::NextWindow:
        invokeKWinShortcut(QStringLiteral("Walk Through Windows"));
        break;

    case GestureAction::PrevWindow:
        invokeKWinShortcut(QStringLiteral("Walk Through Windows (Reverse)"));
        break;

    case GestureAction::CloseWindow:
        if (ws) {
            Window *w = ws->activeWindow();
            if (w && !w->isDesktop() && !w->isDock()) {
                ws->slotWindowClose();
            }
        }
        break;

    case GestureAction::KRunner:
        invokeKRunner();
        break;
    }
}

} // namespace KWin
