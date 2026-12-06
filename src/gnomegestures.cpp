/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "gnomegestures.h"
#include "gesturefilter.h"
#include "gnomegesturesconfig.h"

#include <kwin/input.h>

namespace KWin
{

GnomeGesturesEffect::GnomeGesturesEffect()
    : Effect()
    , m_filter(std::make_unique<GnomeGesturesFilter>())
{
    loadSettings();

    if (auto *in = input()) {
        in->installInputEventFilter(m_filter.get());
    }
}

GnomeGesturesEffect::~GnomeGesturesEffect()
{
    if (auto *in = input()) {
        if (m_filter) {
            in->uninstallInputEventFilter(m_filter.get());
        }
    }
}

bool GnomeGesturesEffect::supported()
{
    return input() != nullptr;
}

void GnomeGesturesEffect::reconfigure(ReconfigureFlags flags)
{
    Q_UNUSED(flags)
    loadSettings();
}

void GnomeGesturesEffect::loadSettings()
{
    GnomeGesturesConfig::self()->read();

    GestureSettings s;
    s.enableThreeFingerFlow = GnomeGesturesConfig::enableThreeFingerFlow();
    s.overviewSecondUpAction = static_cast<GestureAction>(GnomeGesturesConfig::overviewSecondUpAction());
    s.threeFingerDownAction = static_cast<GestureAction>(GnomeGesturesConfig::threeFingerDownAction());
    s.singleDesktopHorizontalMode = GnomeGesturesConfig::singleDesktopHorizontalMode();

    s.enableFourFingerGestures = GnomeGesturesConfig::enableFourFingerGestures();
    s.fourFingerUpAction = static_cast<GestureAction>(GnomeGesturesConfig::fourFingerUpAction());
    s.fourFingerDownAction = static_cast<GestureAction>(GnomeGesturesConfig::fourFingerDownAction());
    s.fourFingerLeftAction = static_cast<GestureAction>(GnomeGesturesConfig::fourFingerLeftAction());
    s.fourFingerRightAction = static_cast<GestureAction>(GnomeGesturesConfig::fourFingerRightAction());

    s.enablePinchGestures = GnomeGesturesConfig::enablePinchGestures();
    s.threeFingerPinchInAction = static_cast<GestureAction>(GnomeGesturesConfig::threeFingerPinchInAction());
    s.threeFingerPinchOutAction = static_cast<GestureAction>(GnomeGesturesConfig::threeFingerPinchOutAction());

    s.axisLockEnabled = GnomeGesturesConfig::axisLockEnabled();
    s.axisLockThreshold = GnomeGesturesConfig::axisLockThreshold();
    s.verticalSensitivity = GnomeGesturesConfig::verticalSensitivity();
    s.horizontalSensitivity = GnomeGesturesConfig::horizontalSensitivity();
    s.customSwipeThreshold = GnomeGesturesConfig::customSwipeThreshold();
    s.pinchThreshold = GnomeGesturesConfig::pinchThreshold();
    s.invertVertical = GnomeGesturesConfig::invertVertical();
    s.invertHorizontal = GnomeGesturesConfig::invertHorizontal();

    if (m_filter) {
        m_filter->setSettings(s);
    }
}

bool GnomeGesturesEffect::isActive() const
{
    return false;
}

int GnomeGesturesEffect::requestedEffectChainPosition() const
{
    return 1;
}

KWIN_EFFECT_FACTORY_SUPPORTED(GnomeGesturesEffect, "metadata.json", return GnomeGesturesEffect::supported();)

} // namespace KWin

#include "gnomegestures.moc"
