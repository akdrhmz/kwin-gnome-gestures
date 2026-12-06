/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "gesturefilter.h"

#include <kwin/effect/effecthandler.h>
#include <kwin/keyboard_input.h>
#include <kwin/virtualdesktops.h>
#include <kwin/window.h>
#include <kwin/workspace.h>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QProcess>
#include <QScopedValueRollback>

#include <linux/input-event-codes.h>

#include <algorithm>
#include <chrono>
#include <cmath>

namespace KWin
{

namespace
{

std::chrono::microseconds nowMicros()
{
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch());
}

} // namespace

GnomeGesturesFilter::GnomeGesturesFilter()
    : InputEventFilter(InputFilterOrder::TabBox)
{
    m_holdTimer.setSingleShot(true);
    QObject::connect(&m_holdTimer, &QTimer::timeout, [this]() {
        if (!m_holdTracking || m_holdTriggered) {
            return;
        }
        m_holdTriggered = true;
        if (m_swipeState == SwipeState::Buffering) {
            m_swipeState = SwipeState::ConsumedByHold;
        }
        recordEvent(QStringLiteral("holdTriggered action=%1").arg(static_cast<int>(m_settings.holdAction)));
        if (m_settings.holdAction != GestureAction::None) {
            executeAction(m_settings.holdAction);
        }
    });

    m_holdCancelGraceTimer.setSingleShot(true);
    m_holdCancelGraceTimer.setInterval(45);
    QObject::connect(&m_holdCancelGraceTimer, &QTimer::timeout, [this]() {
        if (m_swipeState != SwipeState::Buffering && m_pinchState != PinchState::Buffering) {
            cancelHoldTimer();
        }
    });

    m_volumeFlushTimer.setSingleShot(true);
    m_volumeFlushTimer.setInterval(45);
    QObject::connect(&m_volumeFlushTimer, &QTimer::timeout, [this]() {
        flushPendingVolume();
    });
}

GnomeGesturesFilter::~GnomeGesturesFilter()
{
    cancelHoldTimer();
    m_volumeFlushTimer.stop();
    if (m_liveAltTabActive) {
        endLiveAltTab(true);
    }
}

void GnomeGesturesFilter::setSettings(const GestureSettings &settings)
{
    m_settings = settings;
    recordEvent(QStringLiteral("reconfigured 3f=%1 4f=%2 4fV=%3 4fH=%4 hold=%5(%6f,%7ms->%8) pinch=%9(%10/%11) appRules=%12")
                    .arg(m_settings.enableThreeFingerFlow)
                    .arg(m_settings.enableFourFingerGestures)
                    .arg(m_settings.fourFingerVerticalMode)
                    .arg(m_settings.fourFingerHorizontalMode)
                    .arg(m_settings.enableHoldGesture)
                    .arg(m_settings.holdFingers)
                    .arg(m_settings.holdDurationMs)
                    .arg(static_cast<int>(m_settings.holdAction))
                    .arg(m_settings.enablePinchGestures)
                    .arg(static_cast<int>(m_settings.threeFingerPinchInAction))
                    .arg(static_cast<int>(m_settings.threeFingerPinchOutAction))
                    .arg(m_settings.enableAppRules));
}

void GnomeGesturesFilter::recordEvent(const QString &msg)
{
    m_recentEvents.append(msg);
    while (m_recentEvents.size() > 15) {
        m_recentEvents.removeFirst();
    }
}

QString GnomeGesturesFilter::debugStatus() const
{
    QStringList lines;
    lines << QStringLiteral("=== gnome_gestures runtime state ===");
    lines << QStringLiteral("3fFlow=%1 overview2ndUp=%2 3fDown=%3 singleDesktopH=%4")
                 .arg(m_settings.enableThreeFingerFlow)
                 .arg(static_cast<int>(m_settings.overviewSecondUpAction))
                 .arg(static_cast<int>(m_settings.threeFingerDownAction))
                 .arg(m_settings.singleDesktopHorizontalMode);
    lines << QStringLiteral("4fEnabled=%1 4fVertMode=%2 4fHorizMode=%3")
                 .arg(m_settings.enableFourFingerGestures)
                 .arg(m_settings.fourFingerVerticalMode)
                 .arg(m_settings.fourFingerHorizontalMode);
    lines << QStringLiteral("holdEnabled=%1 fingers=%2 durationMs=%3 action=%4")
                 .arg(m_settings.enableHoldGesture)
                 .arg(m_settings.holdFingers)
                 .arg(m_settings.holdDurationMs)
                 .arg(static_cast<int>(m_settings.holdAction));
    lines << QStringLiteral("pinchEnabled=%1 pinchIn=%2 pinchOut=%3")
                 .arg(m_settings.enablePinchGestures)
                 .arg(static_cast<int>(m_settings.threeFingerPinchInAction))
                 .arg(static_cast<int>(m_settings.threeFingerPinchOutAction));
    lines << QStringLiteral("appRulesEnabled=%1 fingers=%2 mode=%3")
                 .arg(m_settings.enableAppRules)
                 .arg(m_settings.appRuleFingers)
                 .arg(static_cast<int>(m_settings.appRuleHorizontalMode));
    lines << QStringLiteral("counts: swipes=%1 pinches=%2 holds=%3")
                 .arg(m_swipeCount)
                 .arg(m_pinchCount)
                 .arg(m_holdCount);
    lines << QStringLiteral("recent events:");
    for (const QString &ev : m_recentEvents) {
        lines << QStringLiteral("  - ") + ev;
    }
    return lines.join(QLatin1Char('\n'));
}

void GnomeGesturesFilter::startHoldTimerIfEligible(int fingerCount)
{
    m_holdCancelGraceTimer.stop();
    if (!m_settings.enableHoldGesture || m_settings.holdAction == GestureAction::None) {
        return;
    }
    if (fingerCount != m_settings.holdFingers) {
        return;
    }
    if (m_holdTracking || m_holdTriggered) {
        return;
    }
    m_holdTracking = true;
    m_holdTriggered = false;
    m_holdTimer.start(std::clamp(m_settings.holdDurationMs, 200, 1200));
}

void GnomeGesturesFilter::cancelHoldTimer()
{
    m_holdCancelGraceTimer.stop();
    m_holdTimer.stop();
    m_holdTracking = false;
    m_holdTriggered = false;
}

void GnomeGesturesFilter::resetSwipeState()
{
    if (m_liveAltTabActive) {
        endLiveAltTab(true);
    }
    m_swipeState = SwipeState::Idle;
    m_origSwipeFingers = 0;
    m_forwardedSwipeFingers = 0;
    m_lockedAxis = Axis::None;
    m_forwardInvert = false;
    m_forwardSensitivity = 1.0;
    m_accumDelta = QPointF(0.0, 0.0);
    m_sliderAccum = 0.0;
    m_swipeBeginTime = std::chrono::microseconds{0};
    m_pendingSwipeAction = GestureAction::None;
    m_customSwipeTriggered = false;
}

void GnomeGesturesFilter::resetPinchState()
{
    m_pinchState = PinchState::Idle;
    m_origPinchFingers = 0;
    m_lastPinchScale = 1.0;
    m_pinchSentDy = 0.0;
    m_pinchBeginTime = std::chrono::microseconds{0};
    m_pendingPinchAction = GestureAction::None;
    m_customPinchTriggered = false;
}

bool GnomeGesturesFilter::isOverviewActive() const
{
    if (!effects || !effects->hasActiveFullScreenEffect()) {
        return false;
    }
    return effects->activeEffects().contains(QStringLiteral("overview"));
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

bool GnomeGesturesFilter::activeWindowMatchesAppRule() const
{
    if (!m_settings.enableAppRules || m_settings.appRuleHorizontalMode == AppRuleMode::Disabled) {
        return false;
    }
    if (isOverviewActive()) {
        return false;
    }
    auto *ws = workspace();
    if (!ws) {
        return false;
    }
    Window *w = ws->activeWindow();
    if (!w || w->isDesktop() || w->isDock()) {
        return false;
    }
    const QString cls = w->resourceClass().trimmed().toLower();
    if (cls.isEmpty()) {
        return false;
    }
    if (m_settings.appRuleClasses.contains(cls)) {
        return true;
    }
    for (const QString &pattern : m_settings.appRuleClasses) {
        if (!pattern.isEmpty() && cls.contains(pattern)) {
            return true;
        }
    }
    return false;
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

InputDevice *GnomeGesturesFilter::findKeyboardDevice() const
{
    auto *in = input();
    if (!in) {
        return nullptr;
    }
    const auto devs = in->devices();
    for (InputDevice *dev : devs) {
        if (dev && dev->isKeyboard()) {
            return dev;
        }
    }
    return nullptr;
}

void GnomeGesturesFilter::sendKey(uint32_t linuxKeyCode, bool pressed)
{
    auto *in = input();
    if (!in || !in->keyboard()) {
        return;
    }
    in->keyboard()->processKey(
        linuxKeyCode,
        pressed ? KeyboardKeyState::Pressed : KeyboardKeyState::Released,
        nowMicros(),
        findKeyboardDevice());
}

void GnomeGesturesFilter::sendKeyCombo(uint32_t modifier1, uint32_t modifier2, uint32_t key)
{
    if (modifier1 != 0) {
        sendKey(modifier1, true);
    }
    if (modifier2 != 0) {
        sendKey(modifier2, true);
    }
    sendKey(key, true);
    sendKey(key, false);
    if (modifier2 != 0) {
        sendKey(modifier2, false);
    }
    if (modifier1 != 0) {
        sendKey(modifier1, false);
    }
}

void GnomeGesturesFilter::beginLiveAltTab(bool forward)
{
    if (m_liveAltTabActive) {
        return;
    }
    m_liveAltTabActive = true;
    sendKey(KEY_LEFTALT, true);
    if (!forward) {
        sendKey(KEY_LEFTSHIFT, true);
    }
    sendKey(KEY_TAB, true);
    sendKey(KEY_TAB, false);
    if (!forward) {
        sendKey(KEY_LEFTSHIFT, false);
    }
}

void GnomeGesturesFilter::stepLiveAltTab(bool forward)
{
    if (!m_liveAltTabActive) {
        beginLiveAltTab(forward);
        return;
    }
    if (!forward) {
        sendKey(KEY_LEFTSHIFT, true);
    }
    sendKey(KEY_TAB, true);
    sendKey(KEY_TAB, false);
    if (!forward) {
        sendKey(KEY_LEFTSHIFT, false);
    }
}

void GnomeGesturesFilter::endLiveAltTab(bool cancel)
{
    if (!m_liveAltTabActive) {
        return;
    }
    if (cancel) {
        sendKey(KEY_ESC, true);
        sendKey(KEY_ESC, false);
    }
    sendKey(KEY_LEFTALT, false);
    m_liveAltTabActive = false;
}

void GnomeGesturesFilter::adjustVolumeStep(int deltaPercent)
{
    m_pendingVolumeDelta += deltaPercent;
    if (!m_volumeFlushTimer.isActive()) {
        flushPendingVolume();
        m_volumeFlushTimer.start();
    }
}

void GnomeGesturesFilter::flushPendingVolume()
{
    if (m_pendingVolumeDelta == 0) {
        return;
    }
    const int deltaPercent = std::clamp(m_pendingVolumeDelta, -25, 25);
    m_pendingVolumeDelta = 0;

    const QString sign = (deltaPercent >= 0) ? QStringLiteral("+") : QStringLiteral("-");
    const int mag = std::abs(deltaPercent);
    const QString cmd = QStringLiteral(
        "if command -v wpctl >/dev/null 2>&1; then "
        "  wpctl set-volume -l 1.5 @DEFAULT_AUDIO_SINK@ %1%%%2; "
        "  vol=$(wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null | awk '{printf \"%%d\", $2*100+0.5}'); "
        "elif command -v pactl >/dev/null 2>&1; then "
        "  pactl set-sink-volume @DEFAULT_SINK@ %2%1%%; "
        "  vol=$(pactl get-sink-volume @DEFAULT_SINK@ 2>/dev/null | grep -oE '[0-9]+%%' | head -n1 | tr -d '%%'); "
        "fi; "
        "if [ -n \"$vol\" ] && command -v busctl >/dev/null 2>&1; then "
        "  busctl --user call org.kde.plasmashell /org/kde/osdService org.kde.osdService volumeChanged ii \"$vol\" 100 >/dev/null 2>&1 || true; "
        "fi")
                            .arg(mag)
                            .arg(sign);
    QProcess::startDetached(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), cmd});
}

void GnomeGesturesFilter::adjustBrightnessStep(int deltaPercent)
{
    // Native async KDE PowerDevil D-Bus (zero subprocesses, native Plasma brightness OSD)
    auto applyWithMax = [deltaPercent](int maxVal) {
        QDBusMessage getCur = QDBusMessage::createMethodCall(
            QStringLiteral("org.kde.Solid.PowerManagement"),
            QStringLiteral("/org/kde/Solid/PowerManagement/Actions/BrightnessControl"),
            QStringLiteral("org.kde.Solid.PowerManagement.Actions.BrightnessControl"),
            QStringLiteral("brightness"));
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(getCur));
        QObject::connect(watcher, &QDBusPendingCallWatcher::finished, [watcher, maxVal, deltaPercent]() {
            QDBusPendingReply<int> reply = *watcher;
            watcher->deleteLater();
            if (!reply.isValid() || maxVal <= 0) {
                return;
            }
            const int cur = reply.value();
            int step = (maxVal * deltaPercent) / 100;
            if (step == 0) {
                step = (deltaPercent > 0) ? 1 : -1;
            }
            const int minVal = std::max(1, maxVal / 100);
            const int nextVal = std::clamp(cur + step, minVal, maxVal);
            QDBusMessage setMsg = QDBusMessage::createMethodCall(
                QStringLiteral("org.kde.Solid.PowerManagement"),
                QStringLiteral("/org/kde/Solid/PowerManagement/Actions/BrightnessControl"),
                QStringLiteral("org.kde.Solid.PowerManagement.Actions.BrightnessControl"),
                QStringLiteral("setBrightness"));
            setMsg << nextVal;
            QDBusConnection::sessionBus().asyncCall(setMsg);
        });
    };

    if (m_cachedBrightnessMax > 0) {
        applyWithMax(m_cachedBrightnessMax);
        return;
    }

    QDBusMessage getMax = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.Solid.PowerManagement"),
        QStringLiteral("/org/kde/Solid/PowerManagement/Actions/BrightnessControl"),
        QStringLiteral("org.kde.Solid.PowerManagement.Actions.BrightnessControl"),
        QStringLiteral("brightnessMax"));
    auto *maxWatcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(getMax));
    QObject::connect(maxWatcher, &QDBusPendingCallWatcher::finished, [this, maxWatcher, applyWithMax, deltaPercent]() {
        QDBusPendingReply<int> reply = *maxWatcher;
        maxWatcher->deleteLater();
        if (reply.isValid() && reply.value() > 0) {
            m_cachedBrightnessMax = reply.value();
            applyWithMax(m_cachedBrightnessMax);
        } else {
            // Fallback to brightnessctl on non-PowerDevil setups
            const QString op = (deltaPercent >= 0) ? QStringLiteral("+") : QStringLiteral("-");
            const QString cmd = QStringLiteral(
                "if command -v brightnessctl >/dev/null 2>&1; then "
                "  brightnessctl -q set %1%%%2; "
                "  pct=$(brightnessctl -m 2>/dev/null | awk -F, '{gsub(/%%/, \"\", $4); print $4}'); "
                "  [ -n \"$pct\" ] && busctl --user call org.kde.plasmashell /org/kde/osdService org.kde.osdService brightnessChanged i \"$pct\" >/dev/null 2>&1 || true; "
                "fi")
                                    .arg(std::abs(deltaPercent))
                                    .arg(op);
            QProcess::startDetached(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), cmd});
        }
    });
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
    ++m_swipeCount;
    recordEvent(QStringLiteral("swipeBegin %1f").arg(event->fingerCount));

    const int fingers = event->fingerCount;
    const bool interceptThree = (fingers == 3 && (m_settings.enableThreeFingerFlow || (m_settings.enableAppRules && m_settings.appRuleFingers == 3) || (m_settings.enableHoldGesture && m_settings.holdFingers == 3)));
    const bool interceptFour = (fingers == 4 && (m_settings.enableFourFingerGestures || (m_settings.enableAppRules && m_settings.appRuleFingers == 4) || (m_settings.enableHoldGesture && m_settings.holdFingers == 4)));

    if (!interceptThree && !interceptFour) {
        cancelHoldTimer();
        m_swipeState = SwipeState::Passthrough;
        return false;
    }

    m_swipeState = SwipeState::Buffering;
    m_origSwipeFingers = fingers;
    m_swipeBeginTime = event->time;

    // Keep/start hold timer while fingers are still within micro-movement deadzone
    startHoldTimerIfEligible(fingers);
    return true;
}

void GnomeGesturesFilter::resolveBufferedSwipe(std::chrono::microseconds time)
{
    // Real swipe motion started -> cancel hold gesture
    cancelHoldTimer();

    const qreal absX = std::abs(m_accumDelta.x());
    const qreal absY = std::abs(m_accumDelta.y());
    const bool isHorizontal = (absX >= absY);
    const bool isRight = m_settings.invertHorizontal ? (m_accumDelta.x() < 0.0) : (m_accumDelta.x() > 0.0);
    const bool isUp = m_settings.invertVertical ? (m_accumDelta.y() > 0.0) : (m_accumDelta.y() < 0.0);

    // Per-application horizontal override (never shadow dedicated 4-finger Live modes: Alt+Tab, TabSwitch, Brightness, Volume)
    const bool fourHorizIsLiveMode = (m_origSwipeFingers == 4 && m_settings.enableFourFingerGestures && m_settings.fourFingerHorizontalMode != 0);
    if (isHorizontal && !fourHorizIsLiveMode && m_origSwipeFingers == m_settings.appRuleFingers && activeWindowMatchesAppRule()) {
        if (m_settings.appRuleHorizontalMode == AppRuleMode::SwitchTabs) {
            m_swipeState = SwipeState::LiveTabSwitch;
            m_lockedAxis = Axis::Horizontal;
            m_sliderAccum = m_settings.invertHorizontal ? -m_accumDelta.x() : m_accumDelta.x();
            return;
        }
        if (m_settings.appRuleHorizontalMode == AppRuleMode::BackForward) {
            m_swipeState = SwipeState::CustomAction;
            m_lockedAxis = Axis::Horizontal;
            m_pendingSwipeAction = isRight ? GestureAction::NavigateForward : GestureAction::NavigateBack;
            return;
        }
    }

    if (m_origSwipeFingers == 3) {
        if (!m_settings.enableThreeFingerFlow) {
            beginNativeSwipeForward(3, isHorizontal ? Axis::Horizontal : Axis::Vertical, false, 1.0, time);
            return;
        }

        if (isHorizontal) {
            if (virtualDesktopCount() > 1 || m_settings.singleDesktopHorizontalMode == 0) {
                beginNativeSwipeForward(3, Axis::Horizontal, m_settings.invertHorizontal, m_settings.horizontalSensitivity, time);
                return;
            }
            if (m_settings.singleDesktopHorizontalMode == 2) {
                m_swipeState = SwipeState::LiveAltTab;
                m_lockedAxis = Axis::Horizontal;
                m_sliderAccum = 0.0;
                beginLiveAltTab(isRight);
                return;
            }
            m_swipeState = SwipeState::CustomAction;
            m_lockedAxis = Axis::Horizontal;
            m_pendingSwipeAction = isRight ? GestureAction::NextWindow : GestureAction::PrevWindow;
            return;
        }

        // 3-finger vertical: GNOME 1:1 Overview / Grid / AppLauncher / ShowDesktop flow
        const bool overviewOpen = isOverviewActive();

        if (isUp && !overviewOpen && isShowingDesktop()) {
            m_swipeState = SwipeState::CustomAction;
            m_lockedAxis = Axis::Vertical;
            m_pendingSwipeAction = GestureAction::ShowDesktop;
            return;
        }

        if (isUp && !overviewOpen) {
            beginNativeSwipeForward(4, Axis::Vertical, m_settings.invertVertical, m_settings.verticalSensitivity, time);
            return;
        }

        if (!isUp && overviewOpen) {
            beginNativeSwipeForward(4, Axis::Vertical, m_settings.invertVertical, m_settings.verticalSensitivity, time);
            return;
        }

        if (isUp && overviewOpen) {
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
        if (!m_settings.enableFourFingerGestures) {
            beginNativeSwipeForward(4, isHorizontal ? Axis::Horizontal : Axis::Vertical, false, 1.0, time);
            return;
        }

        if (!isHorizontal) {
            if (m_settings.fourFingerVerticalMode == 1) {
                m_swipeState = SwipeState::LiveVolume;
                m_lockedAxis = Axis::Vertical;
                m_sliderAccum = m_settings.invertVertical ? m_accumDelta.y() : -m_accumDelta.y();
                return;
            }
            if (m_settings.fourFingerVerticalMode == 2) {
                m_swipeState = SwipeState::LiveBrightness;
                m_lockedAxis = Axis::Vertical;
                m_sliderAccum = m_settings.invertVertical ? m_accumDelta.y() : -m_accumDelta.y();
                return;
            }
        } else {
            if (m_settings.fourFingerHorizontalMode == 1) {
                m_swipeState = SwipeState::LiveAltTab;
                m_lockedAxis = Axis::Horizontal;
                m_sliderAccum = 0.0;
                beginLiveAltTab(isRight);
                return;
            }
            if (m_settings.fourFingerHorizontalMode == 2) {
                m_swipeState = SwipeState::LiveTabSwitch;
                m_lockedAxis = Axis::Horizontal;
                m_sliderAccum = m_settings.invertHorizontal ? -m_accumDelta.x() : m_accumDelta.x();
                return;
            }
            if (m_settings.fourFingerHorizontalMode == 3) {
                m_swipeState = SwipeState::LiveBrightness;
                m_lockedAxis = Axis::Horizontal;
                m_sliderAccum = m_settings.invertHorizontal ? -m_accumDelta.x() : m_accumDelta.x();
                return;
            }
            if (m_settings.fourFingerHorizontalMode == 4) {
                m_swipeState = SwipeState::LiveVolume;
                m_lockedAxis = Axis::Horizontal;
                m_sliderAccum = m_settings.invertHorizontal ? -m_accumDelta.x() : m_accumDelta.x();
                return;
            }
        }

        const GestureAction action = isHorizontal
            ? (isRight ? m_settings.fourFingerRightAction : m_settings.fourFingerLeftAction)
            : (isUp ? m_settings.fourFingerUpAction : m_settings.fourFingerDownAction);
        const Axis axis = isHorizontal ? Axis::Horizontal : Axis::Vertical;

        if (action == GestureAction::NativeOverview1to1 || action == GestureAction::NativeGrid1to1) {
            const bool inv = isHorizontal ? m_settings.invertHorizontal : m_settings.invertVertical;
            const qreal sens = isHorizontal ? m_settings.horizontalSensitivity : m_settings.verticalSensitivity;
            beginNativeSwipeForward(4, axis, inv, sens, time);
            return;
        }
        if (action == GestureAction::LiveTaskSwitcher) {
            m_swipeState = SwipeState::LiveAltTab;
            m_lockedAxis = Axis::Horizontal;
            m_sliderAccum = 0.0;
            beginLiveAltTab(isRight);
            return;
        }
        if (action == GestureAction::LiveVolumeSlider) {
            m_swipeState = SwipeState::LiveVolume;
            m_lockedAxis = Axis::Vertical;
            m_sliderAccum = m_settings.invertVertical ? m_accumDelta.y() : -m_accumDelta.y();
            return;
        }
        if (action == GestureAction::LiveBrightnessSlider) {
            m_swipeState = SwipeState::LiveBrightness;
            m_lockedAxis = Axis::Vertical;
            m_sliderAccum = m_settings.invertVertical ? m_accumDelta.y() : -m_accumDelta.y();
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
        const qreal deadzone = (m_holdTracking && m_origSwipeFingers == m_settings.holdFingers)
            ? std::max<qreal>(m_settings.axisLockThreshold, 14.0)
            : m_settings.axisLockThreshold;
        if (dist >= deadzone) {
            resolveBufferedSwipe(event->time);
        }
        return true;
    }

    case SwipeState::ConsumedByHold:
        return true;

    case SwipeState::ForwardNative:
        forwardSwipeUpdate(transformSwipeDelta(event->delta), event->time);
        return true;

    case SwipeState::LiveAltTab: {
        const qreal dx = m_settings.invertHorizontal ? -event->delta.x() : event->delta.x();
        m_sliderAccum += dx;
        const qreal step = std::max<qreal>(24.0, m_settings.sliderStepDistance * 1.6);
        while (m_sliderAccum >= step) {
            m_sliderAccum -= step;
            stepLiveAltTab(true);
        }
        while (m_sliderAccum <= -step) {
            m_sliderAccum += step;
            stepLiveAltTab(false);
        }
        return true;
    }

    case SwipeState::LiveVolume: {
        const qreal d = (m_lockedAxis == Axis::Horizontal)
            ? (m_settings.invertHorizontal ? -event->delta.x() : event->delta.x())
            : (m_settings.invertVertical ? event->delta.y() : -event->delta.y());
        m_sliderAccum += d;
        const qreal step = std::max<qreal>(10.0, m_settings.sliderStepDistance);
        while (m_sliderAccum >= step) {
            m_sliderAccum -= step;
            adjustVolumeStep(5);
        }
        while (m_sliderAccum <= -step) {
            m_sliderAccum += step;
            adjustVolumeStep(-5);
        }
        return true;
    }

    case SwipeState::LiveBrightness: {
        const qreal d = (m_lockedAxis == Axis::Horizontal)
            ? (m_settings.invertHorizontal ? -event->delta.x() : event->delta.x())
            : (m_settings.invertVertical ? event->delta.y() : -event->delta.y());
        m_sliderAccum += d;
        const qreal step = std::max<qreal>(10.0, m_settings.sliderStepDistance);
        while (m_sliderAccum >= step) {
            m_sliderAccum -= step;
            adjustBrightnessStep(5);
        }
        while (m_sliderAccum <= -step) {
            m_sliderAccum += step;
            adjustBrightnessStep(-5);
        }
        return true;
    }

    case SwipeState::LiveTabSwitch: {
        const qreal dx = m_settings.invertHorizontal ? -event->delta.x() : event->delta.x();
        m_sliderAccum += dx;
        const qreal step = std::max<qreal>(28.0, m_settings.sliderStepDistance * 1.8);
        while (m_sliderAccum >= step) {
            m_sliderAccum -= step;
            executeAction(GestureAction::SwitchTabNext);
        }
        while (m_sliderAccum <= -step) {
            m_sliderAccum += step;
            executeAction(GestureAction::SwitchTabPrev);
        }
        return true;
    }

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
    cancelHoldTimer();
    if (state == SwipeState::Idle || state == SwipeState::Passthrough) {
        resetSwipeState();
        return false;
    }

    if (state == SwipeState::ForwardNative) {
        forwardSwipeEnd(event->time);
    } else if (state == SwipeState::LiveAltTab) {
        endLiveAltTab(false);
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
    cancelHoldTimer();
    if (state == SwipeState::Idle || state == SwipeState::Passthrough) {
        resetSwipeState();
        return false;
    }

    if (state == SwipeState::ForwardNative) {
        forwardSwipeCancel(event->time);
    } else if (state == SwipeState::LiveAltTab) {
        endLiveAltTab(true);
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
    ++m_pinchCount;
    recordEvent(QStringLiteral("pinchBegin %1f").arg(event->fingerCount));

    if (!m_settings.enablePinchGestures || (event->fingerCount != 3 && event->fingerCount != 4)) {
        cancelHoldTimer();
        m_pinchState = PinchState::Passthrough;
        return false;
    }

    m_pinchState = PinchState::Buffering;
    m_origPinchFingers = event->fingerCount;
    m_lastPinchScale = 1.0;
    m_pinchBeginTime = event->time;
    // Keep/start hold timer if fingers rest before pinching
    startHoldTimerIfEligible(event->fingerCount);
    return true;
}

void GnomeGesturesFilter::resolveBufferedPinch(qreal scale, qreal angleDelta, const QPointF &delta, std::chrono::microseconds time)
{
    Q_UNUSED(angleDelta)
    Q_UNUSED(delta)
    cancelHoldTimer();

    const bool isPinchIn = (scale < 1.0);
    const bool overviewOpen = isOverviewActive();
    constexpr qreal kPinchToSwipeGain = 950.0;

    // If Overview is currently open, pinching out smoothly closes Overview 1:1
    if (!isPinchIn && overviewOpen) {
        m_pinchState = PinchState::ForwardNativeSwipe;
        forwardSwipeBegin(4, m_pinchBeginTime);
        const qreal dy = (scale - 1.0) * kPinchToSwipeGain;
        m_pinchSentDy = dy;
        forwardSwipeUpdate(QPointF(0.0, dy), time);
        m_lastPinchScale = scale;
        return;
    }

    const GestureAction action = isPinchIn
        ? m_settings.threeFingerPinchInAction
        : m_settings.threeFingerPinchOutAction;

    if (action == GestureAction::NativeOverview1to1 || action == GestureAction::NativeGrid1to1) {
        // Map pinch scale directly into KWin's reliable 1:1 4-finger vertical Overview swipe:
        // scale < 1.0 (pinch in) => negative dy (swipe up => open Overview 1:1; threshold is 200px)
        m_pinchState = PinchState::ForwardNativeSwipe;
        forwardSwipeBegin(4, m_pinchBeginTime);
        const qreal dy = (scale - 1.0) * kPinchToSwipeGain;
        m_pinchSentDy = dy;
        forwardSwipeUpdate(QPointF(0.0, dy), time);
        m_lastPinchScale = scale;
        return;
    }

    m_pinchState = PinchState::CustomAction;
    m_pendingPinchAction = action;
    m_lastPinchScale = scale;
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
        if (std::abs(event->scale - 1.0) >= 0.025) {
            resolveBufferedPinch(event->scale, event->angleDelta, event->delta, event->time);
        } else {
            m_lastPinchScale = event->scale;
        }
        return true;
    }

    case PinchState::ForwardNativeSwipe: {
        constexpr qreal kPinchToSwipeGain = 950.0;
        const qreal deltaScale = event->scale - m_lastPinchScale;
        m_lastPinchScale = event->scale;
        const qreal dy = deltaScale * kPinchToSwipeGain;
        m_pinchSentDy += dy;
        forwardSwipeUpdate(QPointF(0.0, dy), event->time);
        return true;
    }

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
    cancelHoldTimer();
    if (state == PinchState::Idle || state == PinchState::Passthrough) {
        resetPinchState();
        return false;
    }

    if (state == PinchState::ForwardNativeSwipe) {
        // Ensure a deliberate pinch (>14% scale change) crosses KWin's 200px commit threshold
        if (std::abs(m_lastPinchScale - 1.0) >= 0.14 && std::abs(m_pinchSentDy) < 220.0) {
            const qreal sign = (m_lastPinchScale < 1.0) ? -1.0 : 1.0;
            forwardSwipeUpdate(QPointF(0.0, sign * (220.0 - std::abs(m_pinchSentDy))), event->time);
        }
        forwardSwipeEnd(event->time);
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
    cancelHoldTimer();
    if (state == PinchState::Idle || state == PinchState::Passthrough) {
        resetPinchState();
        return false;
    }

    if (state == PinchState::ForwardNativeSwipe) {
        forwardSwipeCancel(event->time);
    }

    resetPinchState();
    return true;
}

bool GnomeGesturesFilter::holdGestureBegin(PointerHoldGestureBeginEvent *event)
{
    if (m_forwarding || !event) {
        return false;
    }

    ++m_holdCount;
    recordEvent(QStringLiteral("holdBegin %1f").arg(event->fingerCount));
    startHoldTimerIfEligible(event->fingerCount);
    return false;
}

bool GnomeGesturesFilter::holdGestureEnd(PointerHoldGestureEndEvent *event)
{
    Q_UNUSED(event)
    const bool consumed = m_holdTriggered;
    recordEvent(QStringLiteral("holdEnd triggered=%1").arg(consumed));
    cancelHoldTimer();
    return consumed;
}

bool GnomeGesturesFilter::holdGestureCancelled(PointerHoldGestureCancelEvent *event)
{
    Q_UNUSED(event)
    // libinput emits holdGestureCancelled right BEFORE swipeGestureBegin/pinchGestureBegin when fingers settle.
    // Use a 45ms grace window so the hold timer survives that transition if fingers remain within deadzone.
    recordEvent(QStringLiteral("holdCancel"));
    if (m_holdTracking && !m_holdTriggered) {
        m_holdCancelGraceTimer.start();
    }
    return false;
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
    auto sendLauncher = []() {
        QDBusMessage msg = QDBusMessage::createMethodCall(
            QStringLiteral("org.kde.plasmashell"),
            QStringLiteral("/PlasmaShell"),
            QStringLiteral("org.kde.PlasmaShell"),
            QStringLiteral("activateLauncherMenu"));
        QDBusConnection::sessionBus().asyncCall(msg);
    };

    if (isOverviewActive()) {
        invokeKWinShortcut(QStringLiteral("Overview"));
        // Wait briefly for Overview to release its fullscreen input grab before opening AppGrid/Launcher
        QTimer::singleShot(220, sendLauncher);
        return;
    }
    sendLauncher();
}

void GnomeGesturesFilter::invokeKRunner()
{
    // Use KGlobalAccel's org_kde_krunner_desktop/_launch so KRunner always starts even if not yet running
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.kglobalaccel"),
        QStringLiteral("/component/org_kde_krunner_desktop"),
        QStringLiteral("org.kde.kglobalaccel.Component"),
        QStringLiteral("invokeShortcut"));
    msg << QStringLiteral("_launch");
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
            if (w && !w->isDesktop() && !w->isDock() && w->maximizeMode() != MaximizeFull) {
                ws->slotWindowMaximize();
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

    case GestureAction::LiveTaskSwitcher:
        invokeKWinShortcut(QStringLiteral("Walk Through Windows"));
        break;

    case GestureAction::LiveVolumeSlider:
        adjustVolumeStep(5);
        break;

    case GestureAction::LiveBrightnessSlider:
        adjustBrightnessStep(5);
        break;

    case GestureAction::SwitchTabNext:
        sendKeyCombo(KEY_LEFTCTRL, 0, KEY_TAB);
        break;

    case GestureAction::SwitchTabPrev:
        sendKeyCombo(KEY_LEFTCTRL, KEY_LEFTSHIFT, KEY_TAB);
        break;

    case GestureAction::NavigateBack:
        sendKeyCombo(KEY_LEFTALT, 0, KEY_LEFT);
        break;

    case GestureAction::NavigateForward:
        sendKeyCombo(KEY_LEFTALT, 0, KEY_RIGHT);
        break;
    }
}

} // namespace KWin
