/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "gnomegestures.h"
#include "autotiler.h"
#include "dynamicworkspaces.h"
#include "gesturefilter.h"
#include "gnomegesturesconfig.h"
#include "springanimator.h"

#include <kwin/effect/effecthandler.h>
#include <kwin/input.h>

#include <QSet>
#include <QStringList>

namespace KWin
{

namespace
{

QSet<QString> parseClassList(const QString &csv)
{
    QSet<QString> result;
    const QStringList parts = csv.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        const QString trimmed = part.trimmed().toLower();
        if (!trimmed.isEmpty()) {
            result.insert(trimmed);
        }
    }
    return result;
}

} // namespace

GnomeGesturesEffect::GnomeGesturesEffect()
    : Effect()
    , m_filter(std::make_unique<GnomeGesturesFilter>())
    , m_dynamicWorkspaces(std::make_unique<DynamicWorkspaces>(this))
    , m_springAnimator(std::make_unique<SpringAnimator>(this))
    , m_autoTiler(std::make_unique<AutoTiler>(this))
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
    s.fourFingerVerticalMode = GnomeGesturesConfig::fourFingerVerticalMode();
    s.fourFingerHorizontalMode = GnomeGesturesConfig::fourFingerHorizontalMode();

    s.enableHoldGesture = GnomeGesturesConfig::enableHoldGesture();
    s.holdFingers = GnomeGesturesConfig::holdFingers();
    s.holdDurationMs = GnomeGesturesConfig::holdDurationMs();
    s.holdAction = static_cast<GestureAction>(GnomeGesturesConfig::holdAction());

    s.enablePinchGestures = GnomeGesturesConfig::enablePinchGestures();
    s.threeFingerPinchInAction = static_cast<GestureAction>(GnomeGesturesConfig::threeFingerPinchInAction());
    s.threeFingerPinchOutAction = static_cast<GestureAction>(GnomeGesturesConfig::threeFingerPinchOutAction());

    s.enableAppRules = GnomeGesturesConfig::enableAppRules();
    s.appRuleFingers = GnomeGesturesConfig::appRuleFingers();
    s.appRuleHorizontalMode = static_cast<AppRuleMode>(GnomeGesturesConfig::appRuleHorizontalMode());
    s.appRuleClasses = parseClassList(GnomeGesturesConfig::appRuleClasses());

    s.axisLockEnabled = GnomeGesturesConfig::axisLockEnabled();
    s.axisLockThreshold = GnomeGesturesConfig::axisLockThreshold();
    s.verticalSensitivity = GnomeGesturesConfig::verticalSensitivity();
    s.horizontalSensitivity = GnomeGesturesConfig::horizontalSensitivity();
    s.customSwipeThreshold = GnomeGesturesConfig::customSwipeThreshold();
    s.pinchThreshold = GnomeGesturesConfig::pinchThreshold();
    s.sliderStepDistance = GnomeGesturesConfig::sliderStepDistance();
    s.invertVertical = GnomeGesturesConfig::invertVertical();
    s.invertHorizontal = GnomeGesturesConfig::invertHorizontal();

    if (m_filter) {
        m_filter->setSettings(s);
    }

    if (m_dynamicWorkspaces) {
        m_dynamicWorkspaces->configure(
            GnomeGesturesConfig::enableDynamicWorkspaces(),
            GnomeGesturesConfig::dynamicMinDesktops(),
            GnomeGesturesConfig::dynamicMaxDesktops());
    }

    if (m_springAnimator) {
        m_springAnimator->configure(
            GnomeGesturesConfig::enableSpringAnimations(),
            GnomeGesturesConfig::springDurationMs(),
            GnomeGesturesConfig::springOvershoot());
    }

    if (m_autoTiler) {
        m_autoTiler->configure(
            GnomeGesturesConfig::enableAutoTiling(),
            static_cast<TilingLayoutMode>(GnomeGesturesConfig::tilingLayout()),
            GnomeGesturesConfig::tilingGap(),
            GnomeGesturesConfig::tilingMasterRatio(),
            parseClassList(GnomeGesturesConfig::tilingExcludedClasses()));
    }
}

bool GnomeGesturesEffect::isActive() const
{
    return m_springAnimator && m_springAnimator->isActive();
}

int GnomeGesturesEffect::requestedEffectChainPosition() const
{
    return 1;
}

void GnomeGesturesEffect::prePaintScreen(ScreenPrePaintData &data)
{
    if (m_springAnimator) {
        m_springAnimator->prePaintScreen(data);
    }
    effects->prePaintScreen(data);
}

void GnomeGesturesEffect::prePaintWindow(RenderView *view, EffectWindow *w, WindowPrePaintData &data)
{
    if (m_springAnimator) {
        m_springAnimator->prePaintWindow(w, data);
    }
    effects->prePaintWindow(view, w, data);
}

bool GnomeGesturesEffect::paintWindow(const RenderTarget &renderTarget, const RenderViewport &viewport, EffectWindow *w, int mask, const Region &deviceRegion, WindowPaintData &data)
{
    if (m_springAnimator) {
        m_springAnimator->paintWindow(w, data);
    }
    return effects->paintWindow(renderTarget, viewport, w, mask, deviceRegion, data);
}

void GnomeGesturesEffect::postPaintScreen()
{
    effects->postPaintScreen();
    if (m_springAnimator) {
        m_springAnimator->postPaintScreen();
    }
}

KWIN_EFFECT_FACTORY_SUPPORTED(GnomeGesturesEffect, "metadata.json", return GnomeGesturesEffect::supported();)

} // namespace KWin

#include "gnomegestures.moc"
