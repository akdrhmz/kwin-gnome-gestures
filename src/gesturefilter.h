/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "gestureactions.h"

#include <kwin/input.h>
#include <kwin/input_event.h>

#include <QPointF>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <chrono>

namespace KWin
{

struct GestureSettings
{
    bool enableThreeFingerFlow = true;
    GestureAction overviewSecondUpAction = GestureAction::NativeGrid1to1;
    GestureAction threeFingerDownAction = GestureAction::ShowDesktop;
    int singleDesktopHorizontalMode = 1; // 0=Native, 1=Next/Prev Window, 2=Live Alt+Tab

    bool enableFourFingerGestures = true;
    GestureAction fourFingerUpAction = GestureAction::MaximizeWindow;
    GestureAction fourFingerDownAction = GestureAction::RestoreOrMinimize;
    GestureAction fourFingerLeftAction = GestureAction::QuickTileLeft;
    GestureAction fourFingerRightAction = GestureAction::QuickTileRight;
    int fourFingerVerticalMode = 0;   // 0=Custom, 1=Live Volume, 2=Live Brightness
    int fourFingerHorizontalMode = 0; // 0=Custom, 1=Live Alt+Tab, 2=Switch Tabs, 3=Live Brightness, 4=Live Volume

    bool enableHoldGesture = true;
    int holdFingers = 3;
    int holdDurationMs = 350;
    GestureAction holdAction = GestureAction::KRunner;

    bool enablePinchGestures = true;
    GestureAction threeFingerPinchInAction = GestureAction::NativeOverview1to1;
    GestureAction threeFingerPinchOutAction = GestureAction::ShowDesktop;

    bool enableAppRules = false;
    int appRuleFingers = 4;
    AppRuleMode appRuleHorizontalMode = AppRuleMode::SwitchTabs;
    QSet<QString> appRuleClasses;

    bool axisLockEnabled = true;
    qreal axisLockThreshold = 6.0;
    qreal verticalSensitivity = 1.20;
    qreal horizontalSensitivity = 1.15;
    qreal customSwipeThreshold = 65.0;
    qreal pinchThreshold = 0.22;
    qreal sliderStepDistance = 24.0;
    bool invertVertical = false;
    bool invertHorizontal = false;
};

class GnomeGesturesFilter final : public InputEventFilter
{
public:
    GnomeGesturesFilter();
    ~GnomeGesturesFilter() override;

    void setSettings(const GestureSettings &settings);
    QString debugStatus() const;

    bool swipeGestureBegin(PointerSwipeGestureBeginEvent *event) override;
    bool swipeGestureUpdate(PointerSwipeGestureUpdateEvent *event) override;
    bool swipeGestureEnd(PointerSwipeGestureEndEvent *event) override;
    bool swipeGestureCancelled(PointerSwipeGestureCancelEvent *event) override;

    bool pinchGestureBegin(PointerPinchGestureBeginEvent *event) override;
    bool pinchGestureUpdate(PointerPinchGestureUpdateEvent *event) override;
    bool pinchGestureEnd(PointerPinchGestureEndEvent *event) override;
    bool pinchGestureCancelled(PointerPinchGestureCancelEvent *event) override;

    bool holdGestureBegin(PointerHoldGestureBeginEvent *event) override;
    bool holdGestureEnd(PointerHoldGestureEndEvent *event) override;
    bool holdGestureCancelled(PointerHoldGestureCancelEvent *event) override;

private:
    enum class SwipeState {
        Idle,
        Passthrough,
        Buffering,
        Consumed,
        ForwardNative,
        CustomAction,
        LiveAltTab,
        LiveVolume,
        LiveBrightness,
        LiveTabSwitch,
    };

    enum class PinchState {
        Idle,
        Passthrough,
        Buffering,
        Consumed,
        TranslatedToSwipe,
        ForwardNativeSwipe,
        CustomAction,
    };

    enum class Axis {
        None,
        Horizontal,
        Vertical,
    };

    bool shouldBypassAllGestures() const;
    bool isOverviewActive() const;
    bool isGridViewActive() const;
    bool isWindowViewActive() const;
    bool hasAnyFullscreenView() const;
    bool isShowingDesktop() const;
    uint virtualDesktopCount() const;
    bool activeWindowMatchesAppRule() const;

    void resolveBufferedSwipe(std::chrono::microseconds time);
    void resolveFullscreenVerticalSwipe(bool isUp, std::chrono::microseconds time);
    bool handleSwipeUpdateCommon(const QPointF &delta, std::chrono::microseconds time);
    void handleSwipeEndCommon(std::chrono::microseconds time);
    void handleSwipeCancelCommon(std::chrono::microseconds time);

    void resolveBufferedPinch(qreal scale, qreal angleDelta, const QPointF &delta, std::chrono::microseconds time);

    void beginNativeSwipeForward(int targetFingers, Axis lockedAxis, bool invertDir, qreal sensitivity, std::chrono::microseconds updateTime);
    QPointF transformSwipeDelta(const QPointF &delta) const;
    void updateSwipeVelocity(const QPointF &rawDelta, std::chrono::microseconds time);

    void forwardSwipeBegin(int fingerCount, std::chrono::microseconds time);
    void forwardSwipeUpdate(const QPointF &delta, std::chrono::microseconds time);
    void forwardSwipeEnd(std::chrono::microseconds time);
    void forwardSwipeCancel(std::chrono::microseconds time);

    void executeAction(GestureAction action);
    void closeFullscreenViewsThen(const std::function<void()> &afterClose = {});
    void invokeKWinShortcut(const QString &actionName);
    void invokeComponentShortcut(const QString &component, const QString &actionName);
    void invokeAppLauncher();
    void invokeKRunner();

    // Keyboard & Live Gesture helpers
    InputDevice *findKeyboardDevice() const;
    void sendKey(uint32_t linuxKeyCode, bool pressed);
    void sendKeyCombo(uint32_t modifier1, uint32_t modifier2, uint32_t key);
    void beginLiveAltTab(bool forward);
    void stepLiveAltTab(bool forward);
    void endLiveAltTab(bool cancel);

    void adjustVolumeStep(int deltaPercent);
    void flushPendingVolume();
    void showVolumeOsd(int percent) const;

    void adjustBrightnessStep(int deltaPercent);
    void flushPendingBrightness();
    void showBrightnessOsd(int percent) const;

    void recordEvent(const QString &msg);

    void startHoldTimerFromHardware(int fingerCount);
    void cancelHoldTimer();
    void resetSwipeState();
    void resetPinchState();

    GestureSettings m_settings;
    bool m_forwarding = false;

    // Swipe tracking
    SwipeState m_swipeState = SwipeState::Idle;
    int m_origSwipeFingers = 0;
    int m_forwardedSwipeFingers = 0;
    Axis m_lockedAxis = Axis::None;
    bool m_forwardInvert = false;
    qreal m_forwardSensitivity = 1.0;
    QPointF m_accumDelta;
    qreal m_forwardedNetDelta = 0.0;
    qreal m_sliderAccum = 0.0;
    qreal m_velocityPxPerMs = 0.0;
    std::chrono::microseconds m_swipeBeginTime{0};
    std::chrono::microseconds m_lastSwipeEventTime{0};
    GestureAction m_pendingSwipeAction = GestureAction::None;
    bool m_customSwipeTriggered = false;
    bool m_closeViewsOnTrigger = false;

    // Live Alt+Tab state + safety watchdog
    bool m_liveAltTabActive = false;
    QTimer m_altTabWatchdogTimer;

    // Pinch tracking
    PinchState m_pinchState = PinchState::Idle;
    int m_origPinchFingers = 0;
    bool m_pinchInitialIn = true;
    qreal m_pinchTargetSign = -1.0;
    qreal m_lastPinchScale = 1.0;
    qreal m_pinchSentDy = 0.0;
    QPointF m_pinchAccumDelta;
    std::chrono::microseconds m_pinchBeginTime{0};
    GestureAction m_pendingPinchAction = GestureAction::None;
    bool m_customPinchTriggered = false;

    // Hold gesture tracking (hardware-anchored, zero deadzone penalty on swipes)
    QTimer m_holdTimer;
    QTimer m_holdCancelGraceTimer;
    bool m_holdTracking = false;
    bool m_holdOriginatedFromHardware = false;
    bool m_holdTriggered = false;

    // Non-blocking, race-free volume & brightness queues
    QTimer m_volumeFlushTimer;
    int m_pendingVolumeDelta = 0;
    bool m_volumeCallInFlight = false;
    QString m_wpctlPath;
    QString m_pactlPath;

    QTimer m_brightnessFlushTimer;
    int m_pendingBrightnessDelta = 0;
    bool m_brightnessCallInFlight = false;
    int m_cachedBrightnessMax = 0;
    QString m_brightnessctlPath;

    // Diagnostics ring buffer
    QStringList m_recentEvents;
    quint64 m_swipeCount = 0;
    quint64 m_pinchCount = 0;
    quint64 m_holdCount = 0;
};

} // namespace KWin
