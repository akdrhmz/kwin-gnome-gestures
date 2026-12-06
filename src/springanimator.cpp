/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "springanimator.h"

#include <kwin/effect/effecthandler.h>
#include <kwin/effect/effectwindow.h>

#include <QVector2D>
#include <algorithm>
#include <cmath>

namespace KWin
{

SpringAnimator::SpringAnimator(Effect *ownerEffect, QObject *parent)
    : QObject(parent)
    , m_ownerEffect(ownerEffect)
{
}

void SpringAnimator::configure(bool enabled, int durationMs, qreal overshoot)
{
    m_durationMs = std::clamp(durationMs, 120, 600);
    m_overshoot = std::clamp(overshoot, 1.00, 1.12);

    if (enabled == m_enabled) {
        return;
    }

    m_enabled = enabled;
    if (!effects) {
        return;
    }

    if (m_enabled && !m_connected) {
        m_connected = true;
        connect(effects, &EffectsHandler::windowAdded, this, [this](EffectWindow *w) {
            attachWindow(w);
            startAnimation(w, WindowAddedGrabRole);
        });
        connect(effects, &EffectsHandler::windowDeleted, this, [this](EffectWindow *w) {
            m_animations.remove(w);
        });
        connect(effects, &EffectsHandler::hasActiveFullScreenEffectChanged,
                this, &SpringAnimator::onFullScreenEffectChanged, Qt::UniqueConnection);
        for (EffectWindow *w : effects->stackingOrder()) {
            attachWindow(w);
        }
    } else if (!m_enabled && m_connected) {
        m_connected = false;
        disconnect(effects, nullptr, this, nullptr);
        for (EffectWindow *w : effects->stackingOrder()) {
            if (w) {
                disconnect(w, nullptr, this, nullptr);
            }
        }
        clearAllAnimations();
    }
}

void SpringAnimator::attachWindow(EffectWindow *w)
{
    if (!w || !m_connected) {
        return;
    }
    connect(w, &EffectWindow::minimizedChanged,
            this, &SpringAnimator::onWindowMinimizedChanged, Qt::UniqueConnection);
}

void SpringAnimator::onWindowMinimizedChanged(EffectWindow *w)
{
    if (w && !w->isMinimized()) {
        startAnimation(w, WindowUnminimizedGrabRole);
    }
}

void SpringAnimator::onFullScreenEffectChanged()
{
    if (effects && effects->hasActiveFullScreenEffect()) {
        clearAllAnimations();
    }
}

void SpringAnimator::clearAllAnimations()
{
    for (auto it = m_animations.begin(); it != m_animations.end(); ++it) {
        EffectWindow *w = it.key();
        const int role = it.value().grabRole;
        if (w && m_ownerEffect && role > 0
            && w->data(role).value<void *>() == static_cast<void *>(m_ownerEffect)) {
            w->setData(role, QVariant());
            w->addRepaintFull();
        }
    }
    m_animations.clear();
}

bool SpringAnimator::isActive() const
{
    if (!m_enabled || m_animations.isEmpty()) {
        return false;
    }
    if (effects && effects->hasActiveFullScreenEffect()) {
        return false;
    }
    return true;
}

bool SpringAnimator::shouldAnimate(EffectWindow *w) const
{
    if (!w || !m_enabled) {
        return false;
    }
    if (effects && (effects->hasActiveFullScreenEffect() || effects->isScreenLocked())) {
        return false;
    }
    if (w->isUserMove() || w->isUserResize() || w->isFullScreen()) {
        return false;
    }
    if (w->isDesktop() || w->isDock() || w->isPopupWindow() || w->isTooltip()
        || w->isMenu() || w->isDropdownMenu() || w->isSplash()
        || w->isNotification() || w->isOnScreenDisplay() || w->isOutline() || w->isLockScreen()) {
        return false;
    }
    return w->isNormalWindow() || w->isDialog();
}

void SpringAnimator::startAnimation(EffectWindow *w, int grabRole)
{
    if (!shouldAnimate(w)) {
        return;
    }
    // Respect windows already grabbed by another open/unminimize animation effect
    const QVariant existingGrab = w->data(grabRole);
    if (existingGrab.isValid() && existingGrab.value<void *>() != static_cast<void *>(m_ownerEffect)) {
        return;
    }
    if (m_ownerEffect) {
        w->setData(grabRole, QVariant::fromValue(static_cast<void *>(m_ownerEffect)));
    }
    AnimState state;
    state.timer.start();
    state.progress = 0.0;
    state.grabRole = grabRole;
    m_animations.insert(w, state);
    w->addRepaintFull();
}

qreal SpringAnimator::evaluateSpringScale(qreal t) const
{
    const qreal clamped = std::clamp(t, 0.0, 1.0);
    if (clamped >= 1.0) {
        return 1.0;
    }
    const qreal overshootAmp = std::max<qreal>(0.0, m_overshoot - 1.0);
    const qreal baseEase = 1.0 - std::pow(1.0 - clamped, 3.0);
    const qreal springWave = std::sin(clamped * M_PI * 1.45) * std::exp(-3.2 * clamped) * (overshootAmp * 2.4);
    return 0.88 + 0.12 * baseEase + springWave;
}

void SpringAnimator::prePaintScreen(ScreenPrePaintData &data)
{
    Q_UNUSED(data)
    if (!m_enabled || m_animations.isEmpty()) {
        return;
    }

    if (effects && effects->hasActiveFullScreenEffect()) {
        clearAllAnimations();
        return;
    }

    const qreal duration = std::max<qreal>(
        80.0,
        static_cast<qreal>(m_durationMs) * (effects ? std::max<qreal>(0.1, effects->animationTimeFactor()) : 1.0));
    auto it = m_animations.begin();
    while (it != m_animations.end()) {
        EffectWindow *w = it.key();
        if (!w || w->isUserMove() || w->isUserResize()) {
            if (w && m_ownerEffect && it.value().grabRole > 0
                && w->data(it.value().grabRole).value<void *>() == static_cast<void *>(m_ownerEffect)) {
                w->setData(it.value().grabRole, QVariant());
            }
            it = m_animations.erase(it);
            continue;
        }

        const qreal elapsed = static_cast<qreal>(it.value().timer.elapsed());
        it.value().progress = std::clamp(elapsed / duration, 0.0, 1.0);
        if (it.value().progress >= 1.0) {
            const int role = it.value().grabRole;
            if (m_ownerEffect && role > 0
                && w->data(role).value<void *>() == static_cast<void *>(m_ownerEffect)) {
                w->setData(role, QVariant());
            }
            it = m_animations.erase(it);
        } else {
            ++it;
        }
    }
}

void SpringAnimator::prePaintWindow(EffectWindow *w, WindowPrePaintData &data)
{
    if (!m_enabled || !m_animations.contains(w)) {
        return;
    }
    data.setTransformed();
    data.setTranslucent();
}

void SpringAnimator::paintWindow(EffectWindow *w, WindowPaintData &data)
{
    if (!m_enabled) {
        return;
    }
    const auto it = m_animations.constFind(w);
    if (it == m_animations.constEnd()) {
        return;
    }

    const qreal t = it.value().progress;
    const qreal scale = evaluateSpringScale(t);
    const qreal opacity = std::clamp(t * 2.2, 0.0, 1.0);

    const RectF rect = w->frameGeometry();
    const qreal dx = rect.width() * (1.0 - scale) * 0.5;
    const qreal dy = rect.height() * (1.0 - scale) * 0.5 + (1.0 - t) * 14.0;

    data.setScale(QVector2D(static_cast<float>(scale), static_cast<float>(scale)));
    data.translate(dx, dy);
    data.multiplyOpacity(opacity);
}

void SpringAnimator::postPaintScreen()
{
    if (!m_enabled || m_animations.isEmpty()) {
        return;
    }
    for (auto it = m_animations.constBegin(); it != m_animations.constEnd(); ++it) {
        if (it.key()) {
            it.key()->addRepaintFull();
        }
    }
}

} // namespace KWin
