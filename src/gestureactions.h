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
};

} // namespace KWin
