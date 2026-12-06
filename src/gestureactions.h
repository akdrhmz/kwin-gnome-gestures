/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

namespace KWin
{

enum class GestureAction : int {
    None = 0,
    NativeOverview1to1 = 1,
    NativeGrid1to1 = 2,
    AppLauncher = 3,
    WindowExpose = 4,
    ShowDesktop = 5,
    MaximizeWindow = 6,
    RestoreOrMinimize = 7,
    FullscreenWindow = 8,
    QuickTileLeft = 9,
    QuickTileRight = 10,
    WindowToPrevDesktop = 11,
    WindowToNextDesktop = 12,
    NextWindow = 13,
    PrevWindow = 14,
    CloseWindow = 15,
    KRunner = 16,
    LiveTaskSwitcher = 17,
    LiveVolumeSlider = 18,
    LiveBrightnessSlider = 19,
    SwitchTabNext = 20,
    SwitchTabPrev = 21,
    NavigateBack = 22,
    NavigateForward = 23,
    CenterWindow = 24,
    QuickTileTop = 25,
    QuickTileBottom = 26,
    MediaPlayPause = 27,
    MediaNext = 28,
    MediaPrev = 29,
};

enum class AppRuleMode : int {
    Disabled = 0,
    SwitchTabs = 1,
    BackForward = 2,
};

} // namespace KWin
