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
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QScopedValueRollback>
#include <QStandardPaths>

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
    , m_wpctlPath(QStandardPaths::findExecutable(QStringLiteral("wpctl")))
    , m_pactlPath(QStandardPaths::findExecutable(QStringLiteral("pactl")))
    , m_brightnessctlPath(QStandardPaths::findExecutable(QStringLiteral("brightnessctl")))
{
    m_holdTimer.setSingleShot(true);
    QObject::connect(&m_holdTimer, &QTimer::timeout, [this]() {
        if (!m_holdTracking || m_holdTriggered) {
            return;
        }
        if (shouldBypassAllGestures() || hasAnyFullscreenView() || m_liveAltTabActive) {
            cancelHoldTimer();
            return;
        }
        m_holdTriggered = true;
        if (m_swipeState == SwipeState::Buffering) {
            m_swipeState = SwipeState::Consumed;
        }
        if (m_pinchState == PinchState::Buffering) {
            m_pinchState = PinchState::Consumed;
        }
        recordEvent(QStringLiteral("holdTriggered action=%1").arg(static_cast<int>(m_settings.holdAction)));
        if (m_settings.holdAction != GestureAction::None) {
            executeAction(m_settings.holdAction);
        }
    });

    // Narrow 35ms transition window only for libinput's holdCancel -> swipeBegin/pinchBegin handoff on resting fingers
    m_holdCancelGraceTimer.setSingleShot(true);
    m_holdCancelGraceTimer.setInterval(35);
    QObject::connect(&m_holdCancelGraceTimer, &QTimer::timeout, [this]() {
        if (m_swipeState != SwipeState::Buffering && m_pinchState != PinchState::Buffering) {
            cancelHoldTimer();
        }
    });

    m_altTabWatchdogTimer.setSingleShot(true);
    m_altTabWatchdogTimer.setInterval(4000);
    QObject::connect(&m_altTabWatchdogTimer, &QTimer::timeout, [this]() {
        if (m_liveAltTabActive) {
            recordEvent(QStringLiteral("altTabWatchdogReleased"));
            endLiveAltTab(false);
        }
    });

    m_volumeFlushTimer.setSingleShot(true);
    m_volumeFlushTimer.setInterval(35);
    QObject::connect(&m_volumeFlushTimer, &QTimer::timeout, [this]() {
        flushPendingVolume();
    });

    m_brightnessFlushTimer.setSingleShot(true);
    m_brightnessFlushTimer.setInterval(35);
    QObject::connect(&m_brightnessFlushTimer, &QTimer::timeout, [this]() {
        flushPendingBrightness();
    });
}

GnomeGesturesFilter::~GnomeGesturesFilter()
{
    cancelHoldTimer();
    m_volumeFlushTimer.stop();
    m_brightnessFlushTimer.stop();
    m_altTabWatchdogTimer.stop();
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
    while (m_recentEvents.size() > 18) {
        m_recentEvents.removeFirst();
    }
}

QString GnomeGesturesFilter::debugStatus() const
{
    QStringList lines;
    lines << QStringLiteral("=== gnome_gestures v2.4 runtime state ===");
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
    lines << QStringLiteral("views: overview=%1 grid=%2 windowview=%3 desktops=%4")
                 .arg(isOverviewActive())
                 .arg(isGridViewActive())
                 .arg(isWindowViewActive())
                 .arg(virtualDesktopCount());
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

bool GnomeGesturesFilter::shouldBypassAllGestures() const
{
    if (effects && (effects->isScreenLocked() || effects->isColorPickerActive())) {
        return true;
    }
    if (auto *in = input(); in && in->isSelectingWindow()) {
        return true;
    }
    if (auto *ws = workspace(); ws && ws->moveResizeWindow() != nullptr) {
        return true;
    }
    return false;
}

bool GnomeGesturesFilter::isOverviewActive() const
{
    if (!effects || !effects->hasActiveFullScreenEffect()) {
        return false;
    }
    return effects->activeEffects().contains(QStringLiteral("overview"));
}

bool GnomeGesturesFilter::isGridViewActive() const
{
    if (!effects || !effects->hasActiveFullScreenEffect()) {
        return false;
    }
    return effects->activeEffects().contains(QStringLiteral("gridview"));
}

bool GnomeGesturesFilter::isWindowViewActive() const
{
    if (!effects || !effects->hasActiveFullScreenEffect()) {
        return false;
    }
    const QStringList active = effects->activeEffects();
    return active.contains(QStringLiteral("windowview"))
        || active.contains(QStringLiteral("presentwindows"));
}

bool GnomeGesturesFilter::hasAnyFullscreenView() const
{
    return isOverviewActive() || isGridViewActive() || isWindowViewActive();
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
    if (hasAnyFullscreenView()) {
        return false;
    }
    auto *ws = workspace();
    if (!ws) {
        return false;
    }
    Window *w = ws->activeWindow();
    if (!w || w->isDesktop() || w->isDock() || w->isFullScreen()) {
        return false;
    }
    const QString cls = w->resourceClass().trimmed().toLower();
    const QString resName = w->resourceName().trimmed().toLower();
    if (cls.isEmpty() && resName.isEmpty()) {
        return false;
    }
    if (m_settings.appRuleClasses.contains(cls) || m_settings.appRuleClasses.contains(resName)) {
        return true;
    }
    for (const QString &pattern : m_settings.appRuleClasses) {
        if (pattern.isEmpty()) {
            continue;
        }
        // Match reverse-DNS suffix cleanly (e.g. "firefox" matches "org.mozilla.firefox", without matching arbitrary substrings)
        if (cls.endsWith(QLatin1Char('.') + pattern) || resName.endsWith(QLatin1Char('.') + pattern)) {
            return true;
        }
    }
    return false;
}

void GnomeGesturesFilter::startHoldTimerFromHardware(int fingerCount)
{
    m_holdCancelGraceTimer.stop();
    if (!m_settings.enableHoldGesture || m_settings.holdAction == GestureAction::None) {
        return;
    }
    if (fingerCount != m_settings.holdFingers) {
        return;
    }
    if (shouldBypassAllGestures() || hasAnyFullscreenView() || m_liveAltTabActive) {
        return;
    }
    m_holdTracking = true;
    m_holdOriginatedFromHardware = true;
    m_holdTriggered = false;
    m_holdTimer.start(std::clamp(m_settings.holdDurationMs, 200, 1200));
}

void GnomeGesturesFilter::cancelHoldTimer()
{
    m_holdCancelGraceTimer.stop();
    m_holdTimer.stop();
    m_holdTracking = false;
    m_holdOriginatedFromHardware = false;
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
    m_forwardedNetDelta = 0.0;
    m_sliderAccum = 0.0;
    m_velocityPxPerMs = 0.0;
    m_swipeBeginTime = std::chrono::microseconds{0};
    m_lastSwipeEventTime = std::chrono::microseconds{0};
    m_pendingSwipeAction = GestureAction::None;
    m_customSwipeTriggered = false;
    m_closeViewsOnTrigger = false;
}

void GnomeGesturesFilter::resetPinchState()
{
    m_pinchState = PinchState::Idle;
    m_origPinchFingers = 0;
    m_pinchInitialIn = true;
    m_pinchTargetSign = -1.0;
    m_lastPinchScale = 1.0;
    m_pinchSentDy = 0.0;
    m_pinchAccumDelta = QPointF(0.0, 0.0);
    m_pinchBeginTime = std::chrono::microseconds{0};
    m_pendingPinchAction = GestureAction::None;
    m_customPinchTriggered = false;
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

void GnomeGesturesFilter::updateSwipeVelocity(const QPointF &rawDelta, std::chrono::microseconds time)
{
    if (m_lastSwipeEventTime.count() > 0 && time > m_lastSwipeEventTime) {
        const qreal dtMs = std::clamp(
            static_cast<qreal>((time - m_lastSwipeEventTime).count()) / 1000.0,
            1.0,
            100.0);
        const qreal axisDelta = (m_lockedAxis == Axis::Horizontal) ? rawDelta.x() : rawDelta.y();
        const qreal instantVel = axisDelta / dtMs;
        m_velocityPxPerMs = (m_velocityPxPerMs * 0.45) + (instantVel * 0.55);
    }
    m_lastSwipeEventTime = time;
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
    if (m_liveAltTabActive || hasAnyFullscreenView()) {
        return;
    }
    m_liveAltTabActive = true;
    m_altTabWatchdogTimer.start();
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
    m_altTabWatchdogTimer.start();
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
    m_altTabWatchdogTimer.stop();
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

void GnomeGesturesFilter::showVolumeOsd(int percent) const
{
    QDBusMessage osd = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.plasmashell"),
        QStringLiteral("/org/kde/osdService"),
        QStringLiteral("org.kde.osdService"),
        QStringLiteral("volumeChanged"));
    osd << std::clamp(percent, 0, 150) << 100;
    QDBusConnection::sessionBus().asyncCall(osd);
}

void GnomeGesturesFilter::showBrightnessOsd(int percent) const
{
    QDBusMessage osd = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.plasmashell"),
        QStringLiteral("/org/kde/osdService"),
        QStringLiteral("org.kde.osdService"),
        QStringLiteral("brightnessChanged"));
    osd << std::clamp(percent, 0, 100);
    QDBusConnection::sessionBus().asyncCall(osd);
}

void GnomeGesturesFilter::adjustVolumeStep(int deltaPercent)
{
    m_pendingVolumeDelta += deltaPercent;
    if (!m_volumeCallInFlight && !m_volumeFlushTimer.isActive()) {
        flushPendingVolume();
    } else if (!m_volumeFlushTimer.isActive()) {
        m_volumeFlushTimer.start();
    }
}

void GnomeGesturesFilter::flushPendingVolume()
{
    if (m_volumeCallInFlight || m_pendingVolumeDelta == 0) {
        return;
    }

    const int deltaPercent = std::clamp(m_pendingVolumeDelta, -25, 25);
    m_pendingVolumeDelta -= deltaPercent;

    const int mag = std::abs(deltaPercent);
    const QChar sign = (deltaPercent >= 0) ? QLatin1Char('+') : QLatin1Char('-');

    QProcessEnvironment cEnv = QProcessEnvironment::systemEnvironment();
    cEnv.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));

    if (!m_wpctlPath.isEmpty()) {
        m_volumeCallInFlight = true;
        // Exact WirePlumber syntax: e.g. "5%+" or "5%-" (single '%')
        const QString stepArg = QString::number(mag) + QLatin1Char('%') + sign;
        auto *setProc = new QProcess();
        setProc->setProcessEnvironment(cEnv);
        QObject::connect(setProc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                         [this, setProc, cEnv](int, QProcess::ExitStatus) {
            setProc->deleteLater();

            auto *getProc = new QProcess();
            getProc->setProcessEnvironment(cEnv);
            QObject::connect(getProc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                             [this, getProc](int exitCode, QProcess::ExitStatus) {
                if (exitCode == 0) {
                    const QString out = QString::fromUtf8(getProc->readAllStandardOutput());
                    // Format: "Volume: 0.65" or "Volume: 0.65 [MUTED]"
                    static const QRegularExpression re(QStringLiteral(R"(Volume:\s*([0-9]+(?:\.[0-9]+)?))"));
                    const QRegularExpressionMatch m = re.match(out);
                    if (m.hasMatch()) {
                        const double v = m.captured(1).toDouble();
                        showVolumeOsd(static_cast<int>(std::lround(v * 100.0)));
                    }
                }
                getProc->deleteLater();
                m_volumeCallInFlight = false;
                if (m_pendingVolumeDelta != 0) {
                    m_volumeFlushTimer.start();
                }
            });
            getProc->start(m_wpctlPath, {QStringLiteral("get-volume"), QStringLiteral("@DEFAULT_AUDIO_SINK@")});
        });
        setProc->start(m_wpctlPath, {
            QStringLiteral("set-volume"),
            QStringLiteral("-l"),
            QStringLiteral("1.5"),
            QStringLiteral("@DEFAULT_AUDIO_SINK@"),
            stepArg
        });
        return;
    }

    if (!m_pactlPath.isEmpty()) {
        m_volumeCallInFlight = true;
        // Exact PulseAudio syntax: e.g. "+5%" or "-5%"
        const QString stepArg = QString(sign) + QString::number(mag) + QLatin1Char('%');
        auto *setProc = new QProcess();
        setProc->setProcessEnvironment(cEnv);
        QObject::connect(setProc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                         [this, setProc, cEnv](int, QProcess::ExitStatus) {
            setProc->deleteLater();

            auto *getProc = new QProcess();
            getProc->setProcessEnvironment(cEnv);
            QObject::connect(getProc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                             [this, getProc](int exitCode, QProcess::ExitStatus) {
                if (exitCode == 0) {
                    const QString out = QString::fromUtf8(getProc->readAllStandardOutput());
                    static const QRegularExpression re(QStringLiteral(R"(([0-9]+)%)"));
                    const QRegularExpressionMatch m = re.match(out);
                    if (m.hasMatch()) {
                        showVolumeOsd(m.captured(1).toInt());
                    }
                }
                getProc->deleteLater();
                m_volumeCallInFlight = false;
                if (m_pendingVolumeDelta != 0) {
                    m_volumeFlushTimer.start();
                }
            });
            getProc->start(m_pactlPath, {QStringLiteral("get-sink-volume"), QStringLiteral("@DEFAULT_SINK@")});
        });
        setProc->start(m_pactlPath, {QStringLiteral("set-sink-volume"), QStringLiteral("@DEFAULT_SINK@"), stepArg});
    }
}

void GnomeGesturesFilter::adjustBrightnessStep(int deltaPercent)
{
    m_pendingBrightnessDelta += deltaPercent;
    if (!m_brightnessCallInFlight && !m_brightnessFlushTimer.isActive()) {
        flushPendingBrightness();
    } else if (!m_brightnessFlushTimer.isActive()) {
        m_brightnessFlushTimer.start();
    }
}

void GnomeGesturesFilter::flushPendingBrightness()
{
    if (m_brightnessCallInFlight || m_pendingBrightnessDelta == 0) {
        return;
    }

    const int deltaPercent = std::clamp(m_pendingBrightnessDelta, -25, 25);
    m_pendingBrightnessDelta -= deltaPercent;
    m_brightnessCallInFlight = true;

    auto finishStep = [this]() {
        m_brightnessCallInFlight = false;
        if (m_pendingBrightnessDelta != 0) {
            m_brightnessFlushTimer.start();
        }
    };

    auto applyWithMax = [this, deltaPercent, finishStep](int maxVal) {
        QDBusMessage getCur = QDBusMessage::createMethodCall(
            QStringLiteral("org.kde.Solid.PowerManagement"),
            QStringLiteral("/org/kde/Solid/PowerManagement/Actions/BrightnessControl"),
            QStringLiteral("org.kde.Solid.PowerManagement.Actions.BrightnessControl"),
            QStringLiteral("brightness"));
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(getCur));
        QObject::connect(watcher, &QDBusPendingCallWatcher::finished, [this, watcher, maxVal, deltaPercent, finishStep]() {
            QDBusPendingReply<int> reply = *watcher;
            watcher->deleteLater();
            if (reply.isValid() && maxVal > 0) {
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

                const int pct = static_cast<int>(std::lround((static_cast<double>(nextVal) * 100.0) / static_cast<double>(maxVal)));
                showBrightnessOsd(pct);
            }
            finishStep();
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
    QObject::connect(maxWatcher, &QDBusPendingCallWatcher::finished, [this, maxWatcher, applyWithMax, deltaPercent, finishStep]() {
        QDBusPendingReply<int> reply = *maxWatcher;
        maxWatcher->deleteLater();
        if (reply.isValid() && reply.value() > 0) {
            m_cachedBrightnessMax = reply.value();
            applyWithMax(m_cachedBrightnessMax);
            return;
        }

        if (!m_brightnessctlPath.isEmpty()) {
            const QChar op = (deltaPercent >= 0) ? QLatin1Char('+') : QLatin1Char('-');
            const QString stepArg = QString::number(std::abs(deltaPercent)) + QLatin1Char('%') + op;
            auto *proc = new QProcess();
            QObject::connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                             [this, proc, finishStep](int, QProcess::ExitStatus) {
                proc->deleteLater();
                auto *getProc = new QProcess();
                QObject::connect(getProc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                                 [this, getProc, finishStep](int code, QProcess::ExitStatus) {
                    if (code == 0) {
                        const QString out = QString::fromUtf8(getProc->readAllStandardOutput());
                        const QStringList parts = out.split(QLatin1Char(','));
                        if (parts.size() >= 4) {
                            QString pctStr = parts.at(3);
                            pctStr.remove(QLatin1Char('%'));
                            showBrightnessOsd(pctStr.trimmed().toInt());
                        }
                    }
                    getProc->deleteLater();
                    finishStep();
                });
                getProc->start(m_brightnessctlPath, {QStringLiteral("-m")});
            });
            proc->start(m_brightnessctlPath, {QStringLiteral("-q"), QStringLiteral("set"), stepArg});
            return;
        }

        finishStep();
    });
}

void GnomeGesturesFilter::beginNativeSwipeForward(int targetFingers, Axis lockedAxis, bool invertDir, qreal sensitivity, std::chrono::microseconds updateTime)
{
    m_swipeState = SwipeState::ForwardNative;
    m_forwardedSwipeFingers = targetFingers;
    m_lockedAxis = lockedAxis;
    m_forwardInvert = invertDir;
    m_forwardSensitivity = sensitivity;

    const QPointF initialDelta = transformSwipeDelta(m_accumDelta);
    m_forwardedNetDelta = (lockedAxis == Axis::Horizontal) ? initialDelta.x() : initialDelta.y();

    forwardSwipeBegin(targetFingers, m_swipeBeginTime);
    forwardSwipeUpdate(initialDelta, updateTime);
}

bool GnomeGesturesFilter::swipeGestureBegin(PointerSwipeGestureBeginEvent *event)
{
    if (m_forwarding || !event) {
        return false;
    }

    if (shouldBypassAllGestures()) {
        cancelHoldTimer();
        resetSwipeState();
        m_swipeState = SwipeState::Passthrough;
        return false;
    }

    resetSwipeState();
    ++m_swipeCount;
    recordEvent(QStringLiteral("swipeBegin %1f").arg(event->fingerCount));

    const int fingers = event->fingerCount;
    const bool interceptThree = (fingers == 3 && (m_settings.enableThreeFingerFlow || (m_settings.enableAppRules && m_settings.appRuleFingers == 3)));
    const bool interceptFour = (fingers == 4 && (m_settings.enableFourFingerGestures || (m_settings.enableAppRules && m_settings.appRuleFingers == 4)));

    // Keep hardware-originated hold timer alive only if libinput just transitioned from holdBegin on the same finger count
    if (m_holdTracking && m_holdOriginatedFromHardware && fingers == m_settings.holdFingers) {
        m_holdCancelGraceTimer.stop();
    } else {
        cancelHoldTimer();
    }

    if (!interceptThree && !interceptFour && !m_holdTracking) {
        m_swipeState = SwipeState::Passthrough;
        return false;
    }

    m_swipeState = SwipeState::Buffering;
    m_origSwipeFingers = fingers;
    m_swipeBeginTime = event->time;
    m_lastSwipeEventTime = event->time;
    return true;
}

void GnomeGesturesFilter::resolveFullscreenVerticalSwipe(bool isUp, std::chrono::microseconds time)
{
    // 1. WindowView (Present Windows / Expose / ExposeAll): swipe in either vertical direction closes it cleanly
    if (isWindowViewActive()) {
        m_swipeState = SwipeState::CustomAction;
        m_lockedAxis = Axis::Vertical;
        m_closeViewsOnTrigger = true;
        m_pendingSwipeAction = GestureAction::None;
        return;
    }

    // 2. Desktop Grid (gridview):
    //    - Swipe down: 1:1 native transition back to Overview
    //    - Swipe up  : open AppLauncher if configured, otherwise swallow so we never trigger conflicting actions
    if (isGridViewActive()) {
        if (!isUp) {
            beginNativeSwipeForward(4, Axis::Vertical, m_settings.invertVertical, m_settings.verticalSensitivity, time);
            return;
        }
        if (m_settings.overviewSecondUpAction == GestureAction::AppLauncher) {
            m_swipeState = SwipeState::CustomAction;
            m_lockedAxis = Axis::Vertical;
            m_pendingSwipeAction = GestureAction::AppLauncher;
            return;
        }
        m_swipeState = SwipeState::Consumed;
        return;
    }

    // 3. Overview (overview):
    //    - Swipe down: 1:1 native close back to Desktop
    //    - Swipe up  : 1:1 GridView (if NativeGrid1to1), close Overview (if NativeOverview1to1), swallow (if None), or custom action
    if (isOverviewActive()) {
        if (!isUp) {
            beginNativeSwipeForward(4, Axis::Vertical, m_settings.invertVertical, m_settings.verticalSensitivity, time);
            return;
        }
        if (m_settings.overviewSecondUpAction == GestureAction::NativeGrid1to1) {
            beginNativeSwipeForward(4, Axis::Vertical, m_settings.invertVertical, m_settings.verticalSensitivity, time);
            return;
        }
        if (m_settings.overviewSecondUpAction == GestureAction::None) {
            m_swipeState = SwipeState::Consumed;
            return;
        }
        m_swipeState = SwipeState::CustomAction;
        m_lockedAxis = Axis::Vertical;
        m_pendingSwipeAction = m_settings.overviewSecondUpAction;
        return;
    }
}

void GnomeGesturesFilter::resolveBufferedSwipe(std::chrono::microseconds time)
{
    cancelHoldTimer();

    const qreal absX = std::abs(m_accumDelta.x());
    const qreal absY = std::abs(m_accumDelta.y());
    const bool isHorizontal = (absX >= absY);
    const bool isRight = m_settings.invertHorizontal ? (m_accumDelta.x() < 0.0) : (m_accumDelta.x() > 0.0);
    const bool isUp = m_settings.invertVertical ? (m_accumDelta.y() > 0.0) : (m_accumDelta.y() < 0.0);

    // Unified conflict-free handling whenever Overview / Grid View / Present Windows is currently open
    if (hasAnyFullscreenView()) {
        if (isHorizontal) {
            // Both 3-finger and 4-finger horizontal swipes switch virtual desktops inside Overview/Grid
            if (isWindowViewActive()) {
                m_swipeState = SwipeState::Consumed;
                return;
            }
            beginNativeSwipeForward(3, Axis::Horizontal, m_settings.invertHorizontal, m_settings.horizontalSensitivity, time);
            return;
        }
        resolveFullscreenVerticalSwipe(isUp, time);
        return;
    }

    // Per-application horizontal override (only on normal desktop, never shadowing dedicated 4f live modes)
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

        // 3-finger vertical on normal desktop
        if (isUp) {
            if (isShowingDesktop()) {
                m_swipeState = SwipeState::CustomAction;
                m_lockedAxis = Axis::Vertical;
                m_pendingSwipeAction = GestureAction::ShowDesktop;
                return;
            }
            beginNativeSwipeForward(4, Axis::Vertical, m_settings.invertVertical, m_settings.verticalSensitivity, time);
            return;
        }

        // 3-finger swipe down on normal desktop
        if (m_settings.threeFingerDownAction == GestureAction::NativeGrid1to1) {
            // KWin's 4-finger swipe down from desktop natively opens Grid View 1:1
            beginNativeSwipeForward(4, Axis::Vertical, m_settings.invertVertical, m_settings.verticalSensitivity, time);
            return;
        }
        if (m_settings.threeFingerDownAction == GestureAction::NativeOverview1to1) {
            // Invert vertical direction so swipe down opens Overview 1:1 instead of Grid View
            beginNativeSwipeForward(4, Axis::Vertical, !m_settings.invertVertical, m_settings.verticalSensitivity, time);
            return;
        }
        m_swipeState = SwipeState::CustomAction;
        m_lockedAxis = Axis::Vertical;
        m_pendingSwipeAction = m_settings.threeFingerDownAction;
        return;
    }

    // 4-finger swipe handling on normal desktop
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
            if (!isHorizontal) {
                // Ensure Overview always maps to KWin's upward 4f swipe and Grid View maps to KWin's downward 4f swipe
                const bool wantOverview = (action == GestureAction::NativeOverview1to1);
                const bool needInvert = (wantOverview != isUp) ? !m_settings.invertVertical : m_settings.invertVertical;
                beginNativeSwipeForward(4, Axis::Vertical, needInvert, m_settings.verticalSensitivity, time);
                return;
            }
            beginNativeSwipeForward(4, Axis::Horizontal, m_settings.invertHorizontal, m_settings.horizontalSensitivity, time);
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
            m_lockedAxis = axis;
            m_sliderAccum = isHorizontal
                ? (m_settings.invertHorizontal ? -m_accumDelta.x() : m_accumDelta.x())
                : (m_settings.invertVertical ? m_accumDelta.y() : -m_accumDelta.y());
            return;
        }
        if (action == GestureAction::LiveBrightnessSlider) {
            m_swipeState = SwipeState::LiveBrightness;
            m_lockedAxis = axis;
            m_sliderAccum = isHorizontal
                ? (m_settings.invertHorizontal ? -m_accumDelta.x() : m_accumDelta.x())
                : (m_settings.invertVertical ? m_accumDelta.y() : -m_accumDelta.y());
            return;
        }

        m_swipeState = SwipeState::CustomAction;
        m_lockedAxis = axis;
        m_pendingSwipeAction = action;
    }
}

bool GnomeGesturesFilter::handleSwipeUpdateCommon(const QPointF &delta, std::chrono::microseconds time)
{
    switch (m_swipeState) {
    case SwipeState::Idle:
    case SwipeState::Passthrough:
        return false;

    case SwipeState::Buffering: {
        m_accumDelta += delta;
        const qreal absX = std::abs(m_accumDelta.x());
        const qreal absY = std::abs(m_accumDelta.y());
        const qreal dist = std::hypot(absX, absY);

        // Cancel hardware hold immediately once fingers move past micro-jitter (>4.5px)
        if (m_holdTracking && dist > 4.5) {
            cancelHoldTimer();
        }

        if (dist >= m_settings.axisLockThreshold) {
            // Diagonal dominance guard: if movement is nearly 45 degrees, wait up to 1.8x threshold for clear axis intent
            const qreal major = std::max(absX, absY);
            const qreal minor = std::min(absX, absY);
            if (m_settings.axisLockEnabled && minor > 0.0 && major < minor * 1.25
                && dist < m_settings.axisLockThreshold * 1.8) {
                m_lastSwipeEventTime = time;
                return true;
            }
            updateSwipeVelocity(delta, time);
            resolveBufferedSwipe(time);
        } else {
            m_lastSwipeEventTime = time;
        }
        return true;
    }

    case SwipeState::Consumed:
        return true;

    case SwipeState::ForwardNative: {
        const QPointF transformed = transformSwipeDelta(delta);
        updateSwipeVelocity(transformed, time);
        m_forwardedNetDelta += (m_lockedAxis == Axis::Horizontal) ? transformed.x() : transformed.y();
        forwardSwipeUpdate(transformed, time);
        return true;
    }

    case SwipeState::LiveAltTab: {
        const qreal dx = m_settings.invertHorizontal ? -delta.x() : delta.x();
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
            ? (m_settings.invertHorizontal ? -delta.x() : delta.x())
            : (m_settings.invertVertical ? delta.y() : -delta.y());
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
            ? (m_settings.invertHorizontal ? -delta.x() : delta.x())
            : (m_settings.invertVertical ? delta.y() : -delta.y());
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
        const qreal dx = m_settings.invertHorizontal ? -delta.x() : delta.x();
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
        m_accumDelta += delta;
        updateSwipeVelocity(delta, time);
        if (!m_customSwipeTriggered && (m_pendingSwipeAction != GestureAction::None || m_closeViewsOnTrigger)) {
            const qreal progress = (m_lockedAxis == Axis::Horizontal)
                ? std::abs(m_accumDelta.x())
                : std::abs(m_accumDelta.y());
            if (progress >= m_settings.customSwipeThreshold) {
                m_customSwipeTriggered = true;
                if (m_closeViewsOnTrigger) {
                    closeFullscreenViewsThen();
                } else {
                    executeAction(m_pendingSwipeAction);
                }
            }
        }
        return true;
    }
    }

    return false;
}

void GnomeGesturesFilter::handleSwipeEndCommon(std::chrono::microseconds time)
{
    const SwipeState state = m_swipeState;
    cancelHoldTimer();

    if (state == SwipeState::ForwardNative) {
        // GNOME/macOS quick-flick completion: if user flicked rapidly in the same direction (>0.55 px/ms and >=35px),
        // complete KWin's 200px gesture threshold so fast flicks don't bounce back halfway.
        const qreal absNet = std::abs(m_forwardedNetDelta);
        const bool sameDir = (m_forwardedNetDelta * m_velocityPxPerMs) > 0.0;
        if (sameDir && absNet >= 35.0 && absNet < 208.0 && std::abs(m_velocityPxPerMs) >= 0.55) {
            const qreal sign = (m_forwardedNetDelta >= 0.0) ? 1.0 : -1.0;
            const qreal boost = (212.0 - absNet) * sign;
            const QPointF boostVec = (m_lockedAxis == Axis::Horizontal) ? QPointF(boost, 0.0) : QPointF(0.0, boost);
            forwardSwipeUpdate(boostVec, time);
        }
        forwardSwipeEnd(time);
    } else if (state == SwipeState::CustomAction && !m_customSwipeTriggered) {
        // Fast flick support for custom actions (60% distance with fast flick velocity >= 0.65 px/ms)
        const qreal progress = (m_lockedAxis == Axis::Horizontal)
            ? std::abs(m_accumDelta.x())
            : std::abs(m_accumDelta.y());
        if (progress >= m_settings.customSwipeThreshold * 0.60 && std::abs(m_velocityPxPerMs) >= 0.65) {
            m_customSwipeTriggered = true;
            if (m_closeViewsOnTrigger) {
                closeFullscreenViewsThen();
            } else if (m_pendingSwipeAction != GestureAction::None) {
                executeAction(m_pendingSwipeAction);
            }
        }
    } else if (state == SwipeState::LiveAltTab) {
        endLiveAltTab(false);
    }

    resetSwipeState();
}

void GnomeGesturesFilter::handleSwipeCancelCommon(std::chrono::microseconds time)
{
    const SwipeState state = m_swipeState;
    cancelHoldTimer();

    if (state == SwipeState::ForwardNative) {
        forwardSwipeCancel(time);
    } else if (state == SwipeState::LiveAltTab) {
        endLiveAltTab(true);
    }

    resetSwipeState();
}

bool GnomeGesturesFilter::swipeGestureUpdate(PointerSwipeGestureUpdateEvent *event)
{
    if (m_forwarding || !event) {
        return false;
    }
    return handleSwipeUpdateCommon(event->delta, event->time);
}

bool GnomeGesturesFilter::swipeGestureEnd(PointerSwipeGestureEndEvent *event)
{
    if (m_forwarding || !event) {
        return false;
    }
    if (m_swipeState == SwipeState::Idle || m_swipeState == SwipeState::Passthrough) {
        cancelHoldTimer();
        resetSwipeState();
        return false;
    }
    handleSwipeEndCommon(event->time);
    return true;
}

bool GnomeGesturesFilter::swipeGestureCancelled(PointerSwipeGestureCancelEvent *event)
{
    if (m_forwarding || !event) {
        return false;
    }
    if (m_swipeState == SwipeState::Idle || m_swipeState == SwipeState::Passthrough) {
        cancelHoldTimer();
        resetSwipeState();
        return false;
    }
    handleSwipeCancelCommon(event->time);
    return true;
}

bool GnomeGesturesFilter::pinchGestureBegin(PointerPinchGestureBeginEvent *event)
{
    if (m_forwarding || !event) {
        return false;
    }

    if (shouldBypassAllGestures()) {
        cancelHoldTimer();
        resetPinchState();
        m_pinchState = PinchState::Passthrough;
        return false;
    }

    resetPinchState();
    ++m_pinchCount;
    recordEvent(QStringLiteral("pinchBegin %1f").arg(event->fingerCount));

    // Never touch 2-finger pinch (browser/map/image zoom)
    if (event->fingerCount != 3 && event->fingerCount != 4) {
        cancelHoldTimer();
        m_pinchState = PinchState::Passthrough;
        return false;
    }

    if (m_holdTracking && m_holdOriginatedFromHardware && event->fingerCount == m_settings.holdFingers) {
        m_holdCancelGraceTimer.stop();
    } else {
        cancelHoldTimer();
    }

    const bool canTranslateSwipe = (event->fingerCount == 3 && m_settings.enableThreeFingerFlow)
        || (event->fingerCount == 4 && m_settings.enableFourFingerGestures);
    if (!m_settings.enablePinchGestures && !canTranslateSwipe && !m_holdTracking) {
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
    Q_UNUSED(angleDelta)
    Q_UNUSED(delta)
    cancelHoldTimer();

    if (!m_settings.enablePinchGestures) {
        m_pinchState = PinchState::Consumed;
        return;
    }

    const bool isPinchIn = (scale < 1.0);
    m_pinchInitialIn = isPinchIn;
    constexpr qreal kPinchToSwipeGain = 820.0;

    auto startPinchNativeSwipe = [&](qreal targetSign) {
        m_pinchState = PinchState::ForwardNativeSwipe;
        m_pinchTargetSign = targetSign;
        forwardSwipeBegin(4, m_pinchBeginTime);
        const qreal dy = targetSign * std::abs(scale - 1.0) * kPinchToSwipeGain;
        m_pinchSentDy = dy;
        forwardSwipeUpdate(QPointF(0.0, dy), time);
        m_lastPinchScale = scale;
    };

    // Conflict-free behavior when a fullscreen view is already open
    if (isWindowViewActive()) {
        m_pinchState = PinchState::CustomAction;
        m_pendingPinchAction = GestureAction::WindowExpose;
        m_lastPinchScale = scale;
        return;
    }

    if (isGridViewActive()) {
        if (!isPinchIn) {
            // Spread out in Grid View -> 1:1 back to Overview (positive dy)
            startPinchNativeSwipe(1.0);
        } else {
            m_pinchState = PinchState::Consumed;
            m_lastPinchScale = scale;
        }
        return;
    }

    if (isOverviewActive()) {
        if (!isPinchIn) {
            // Spread out in Overview -> 1:1 close Overview (positive dy)
            startPinchNativeSwipe(1.0);
        } else if (m_settings.overviewSecondUpAction == GestureAction::NativeGrid1to1) {
            // Pinch in further while in Overview -> 1:1 into Grid View (negative dy)
            startPinchNativeSwipe(-1.0);
        } else if (m_settings.overviewSecondUpAction == GestureAction::AppLauncher) {
            m_pinchState = PinchState::CustomAction;
            m_pendingPinchAction = GestureAction::AppLauncher;
            m_lastPinchScale = scale;
        } else {
            m_pinchState = PinchState::Consumed;
            m_lastPinchScale = scale;
        }
        return;
    }

    // Normal desktop pinch
    const GestureAction action = isPinchIn
        ? m_settings.threeFingerPinchInAction
        : m_settings.threeFingerPinchOutAction;

    if (action == GestureAction::NativeOverview1to1 || action == GestureAction::NativeGrid1to1) {
        // KWin 4f vertical from desktop: negative dy = Overview, positive dy = Grid View
        const qreal dirSign = (action == GestureAction::NativeOverview1to1) ? -1.0 : 1.0;
        startPinchNativeSwipe(dirSign);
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

    case PinchState::Consumed:
        return true;

    case PinchState::TranslatedToSwipe:
        return handleSwipeUpdateCommon(event->delta, event->time);

    case PinchState::Buffering: {
        m_pinchAccumDelta += event->delta;
        const qreal centerDist = std::hypot(m_pinchAccumDelta.x(), m_pinchAccumDelta.y());
        const qreal scaleDelta = std::abs(event->scale - 1.0);

        if (m_holdTracking && (centerDist > 4.5 || scaleDelta > 0.02)) {
            cancelHoldTimer();
        }

        // If all 3/4 fingers are translating together with minimal scale change, libinput misclassified a swipe as pinch:
        // seamlessly rescue it into our swipe state machine so horizontal desktop switching / vertical Overview still works!
        if (centerDist >= 20.0 && scaleDelta < 0.06) {
            recordEvent(QStringLiteral("pinchRescuedToSwipe %1f").arg(m_origPinchFingers));
            m_pinchState = PinchState::TranslatedToSwipe;
            resetSwipeState();
            m_origSwipeFingers = m_origPinchFingers;
            m_swipeBeginTime = m_pinchBeginTime;
            m_lastSwipeEventTime = event->time;
            m_accumDelta = m_pinchAccumDelta;
            resolveBufferedSwipe(event->time);
            return true;
        }

        // Require a deliberate 5.5% scale change (up from 2.5%) before locking into Pinch
        if (scaleDelta >= 0.055) {
            resolveBufferedPinch(event->scale, event->angleDelta, event->delta, event->time);
        } else {
            m_lastPinchScale = event->scale;
        }
        return true;
    }

    case PinchState::ForwardNativeSwipe: {
        constexpr qreal kPinchToSwipeGain = 820.0;
        const qreal deltaScale = event->scale - m_lastPinchScale;
        m_lastPinchScale = event->scale;
        const qreal progressDelta = m_pinchInitialIn ? -deltaScale : deltaScale;
        const qreal dy = m_pinchTargetSign * progressDelta * kPinchToSwipeGain;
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

    if (state == PinchState::TranslatedToSwipe) {
        handleSwipeEndCommon(event->time);
        resetPinchState();
        return true;
    }

    if (state == PinchState::ForwardNativeSwipe) {
        const qreal netProgress = m_pinchInitialIn ? (1.0 - m_lastPinchScale) : (m_lastPinchScale - 1.0);
        if (netProgress >= 0.15 && (m_pinchSentDy * m_pinchTargetSign) > 0.0 && std::abs(m_pinchSentDy) < 210.0) {
            forwardSwipeUpdate(QPointF(0.0, m_pinchTargetSign * (212.0 - std::abs(m_pinchSentDy))), event->time);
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

    if (state == PinchState::TranslatedToSwipe) {
        handleSwipeCancelCommon(event->time);
        resetPinchState();
        return true;
    }

    if (state == PinchState::ForwardNativeSwipe) {
        forwardSwipeCancel(event->time);
    }

    resetPinchState();
    return true;
}

bool GnomeGesturesFilter::holdGestureBegin(PointerHoldGestureBeginEvent *event)
{
    if (m_forwarding || !event || event->fingerCount < 3) {
        return false;
    }

    ++m_holdCount;
    recordEvent(QStringLiteral("holdBegin %1f").arg(event->fingerCount));
    startHoldTimerFromHardware(event->fingerCount);
    return false;
}

bool GnomeGesturesFilter::holdGestureEnd(PointerHoldGestureEndEvent *event)
{
    Q_UNUSED(event)
    if (!m_holdTracking && !m_holdTriggered) {
        return false;
    }
    const bool consumed = m_holdTriggered;
    recordEvent(QStringLiteral("holdEnd triggered=%1").arg(consumed));
    cancelHoldTimer();
    return consumed;
}

bool GnomeGesturesFilter::holdGestureCancelled(PointerHoldGestureCancelEvent *event)
{
    Q_UNUSED(event)
    if (!m_holdTracking && !m_holdTriggered) {
        return false;
    }
    recordEvent(QStringLiteral("holdCancel"));
    if (m_holdTracking && !m_holdTriggered) {
        m_holdCancelGraceTimer.start();
    } else {
        cancelHoldTimer();
    }
    return false;
}

void GnomeGesturesFilter::invokeComponentShortcut(const QString &component, const QString &actionName)
{
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.kglobalaccel"),
        QStringLiteral("/component/") + component,
        QStringLiteral("org.kde.kglobalaccel.Component"),
        QStringLiteral("invokeShortcut"));
    msg << actionName;
    QDBusConnection::sessionBus().asyncCall(msg);
}

void GnomeGesturesFilter::invokeKWinShortcut(const QString &actionName)
{
    invokeComponentShortcut(QStringLiteral("kwin"), actionName);
}

void GnomeGesturesFilter::closeFullscreenViewsThen(const std::function<void()> &afterClose)
{
    if (!hasAnyFullscreenView()) {
        if (afterClose) {
            afterClose();
        }
        return;
    }

    // Sending Escape while a KWin fullscreen QML effect holds the keyboard grab cleanly dismisses
    // Overview, Grid View, or WindowView (Expose / ExposeAll / ExposeClass) without toggling the wrong mode.
    if (effects && effects->hasKeyboardGrab()) {
        sendKeyCombo(0, 0, KEY_ESC);
    } else if (isOverviewActive()) {
        invokeKWinShortcut(QStringLiteral("Overview"));
    } else if (isGridViewActive()) {
        invokeKWinShortcut(QStringLiteral("Grid View"));
    } else if (isWindowViewActive()) {
        invokeKWinShortcut(QStringLiteral("ExposeAll"));
    }

    if (afterClose) {
        QTimer::singleShot(200, afterClose);
    }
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

    if (hasAnyFullscreenView()) {
        closeFullscreenViewsThen(sendLauncher);
        return;
    }
    sendLauncher();
}

void GnomeGesturesFilter::invokeKRunner()
{
    auto launchRunner = [this]() {
        invokeComponentShortcut(QStringLiteral("org_kde_krunner_desktop"), QStringLiteral("_launch"));
    };

    if (hasAnyFullscreenView()) {
        closeFullscreenViewsThen(launchRunner);
        return;
    }
    launchRunner();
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
        if (isWindowViewActive()) {
            closeFullscreenViewsThen();
        } else {
            invokeKWinShortcut(QStringLiteral("ExposeAll"));
        }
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

    case GestureAction::QuickTileTop:
        if (ws) {
            Window *w = ws->activeWindow();
            if (w && !w->isDesktop() && !w->isDock()) {
                ws->quickTileWindow(QuickTileFlag::Top);
            }
        }
        break;

    case GestureAction::QuickTileBottom:
        if (ws) {
            Window *w = ws->activeWindow();
            if (w && !w->isDesktop() && !w->isDock()) {
                ws->quickTileWindow(QuickTileFlag::Bottom);
            }
        }
        break;

    case GestureAction::CenterWindow:
        if (ws) {
            Window *w = ws->activeWindow();
            if (w && !w->isDesktop() && !w->isDock()) {
                if (w->maximizeMode() != MaximizeRestore) {
                    ws->slotWindowRestore();
                }
                ws->slotWindowCenter();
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

    case GestureAction::MediaPlayPause:
        invokeComponentShortcut(QStringLiteral("mediacontrol"), QStringLiteral("playpausemedia"));
        break;

    case GestureAction::MediaNext:
        invokeComponentShortcut(QStringLiteral("mediacontrol"), QStringLiteral("nextmedia"));
        break;

    case GestureAction::MediaPrev:
        invokeComponentShortcut(QStringLiteral("mediacontrol"), QStringLiteral("previousmedia"));
        break;
    }
}

} // namespace KWin
