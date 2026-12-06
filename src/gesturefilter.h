/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "gestureactions.h"

#include <kwin/input.h>
#include <kwin/input_event.h>

#include <QPointF>
#include <chrono>

namespace KWin
{

struct GestureSettings
{
    bool enableThreeFingerFlow = true;
    GestureAction overviewSecondUpAction = GestureAction::NativeGrid1to1;
    GestureAction threeFingerDownAction = GestureAction::ShowDesktop;
    int singleDesktopHorizontalMode = 0;

    bool enableFourFingerGestures = true;
    GestureAction fourFingerUpAction = GestureAction::MaximizeWindow;
    GestureAction fourFingerDownAction = GestureAction::RestoreOrMinimize;
    GestureAction fourFingerLeftAction = GestureAction::QuickTileLeft;
    GestureAction fourFingerRightAction = GestureAction::QuickTileRight;

    bool enablePinchGestures = true;
    GestureAction threeFingerPinchInAction = GestureAction::NativeOverview1to1;
    GestureAction threeFingerPinchOutAction = GestureAction::ShowDesktop;

    bool axisLockEnabled = true;
    qreal axisLockThreshold = 6.0;
    qreal verticalSensitivity = 1.20;
    qreal horizontalSensitivity = 1.15;
    qreal customSwipeThreshold = 65.0;
    qreal pinchThreshold = 0.22;
    bool invertVertical = false;
    bool invertHorizontal = false;
};

class GnomeGesturesFilter final : public InputEventFilter
{
public:
    GnomeGesturesFilter();
    ~GnomeGesturesFilter() override;

    void setSettings(const GestureSettings &settings);

    bool swipeGestureBegin(PointerSwipeGestureBeginEvent *event) override;
    bool swipeGestureUpdate(PointerSwipeGestureUpdateEvent *event) override;
    bool swipeGestureEnd(PointerSwipeGestureEndEvent *event) override;
    bool swipeGestureCancelled(PointerSwipeGestureCancelEvent *event) override;

    bool pinchGestureBegin(PointerPinchGestureBeginEvent *event) override;
    bool pinchGestureUpdate(PointerPinchGestureUpdateEvent *event) override;
    bool pinchGestureEnd(PointerPinchGestureEndEvent *event) override;
    bool pinchGestureCancelled(PointerPinchGestureCancelEvent *event) override;

private:
    enum class SwipeState {
        Idle,
        Passthrough,
        Buffering,
        ForwardNative,
        CustomAction,
    };

    enum class PinchState {
        Idle,
        Passthrough,
        Buffering,
        ForwardNative,
        CustomAction,
    };

    enum class Axis {
        None,
        Horizontal,
        Vertical,
    };

    void resolveBufferedSwipe(std::chrono::microseconds time);
    void resolveBufferedPinch(qreal scale, qreal angleDelta, const QPointF &delta, std::chrono::microseconds time);

    void beginNativeSwipeForward(int targetFingers, Axis lockedAxis, bool invertDir, qreal sensitivity, std::chrono::microseconds updateTime);
    QPointF transformSwipeDelta(const QPointF &delta) const;

    void forwardSwipeBegin(int fingerCount, std::chrono::microseconds time);
    void forwardSwipeUpdate(const QPointF &delta, std::chrono::microseconds time);
    void forwardSwipeEnd(std::chrono::microseconds time);
    void forwardSwipeCancel(std::chrono::microseconds time);

    void forwardPinchBegin(int fingerCount, std::chrono::microseconds time);
    void forwardPinchUpdate(qreal scale, qreal angleDelta, const QPointF &delta, std::chrono::microseconds time);
    void forwardPinchEnd(std::chrono::microseconds time);
    void forwardPinchCancel(std::chrono::microseconds time);

    bool isOverviewActive() const;
    bool isShowingDesktop() const;
    uint virtualDesktopCount() const;

    void executeAction(GestureAction action);
    void invokeKWinShortcut(const QString &actionName);
    void invokeAppLauncher();
    void invokeKRunner();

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
    std::chrono::microseconds m_swipeBeginTime{0};
    GestureAction m_pendingSwipeAction = GestureAction::None;
    bool m_customSwipeTriggered = false;

    // Pinch tracking
    PinchState m_pinchState = PinchState::Idle;
    int m_origPinchFingers = 0;
    qreal m_lastPinchScale = 1.0;
    std::chrono::microseconds m_pinchBeginTime{0};
    GestureAction m_pendingPinchAction = GestureAction::None;
    bool m_customPinchTriggered = false;
};

} // namespace KWin
