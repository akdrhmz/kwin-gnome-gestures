/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <kwin/effect/effect.h>

#include <QElapsedTimer>
#include <QHash>
#include <QObject>

namespace KWin
{

class EffectWindow;

class SpringAnimator final : public QObject
{
    Q_OBJECT

public:
    explicit SpringAnimator(Effect *ownerEffect, QObject *parent = nullptr);
    ~SpringAnimator() override = default;

    void configure(bool enabled, int durationMs, qreal overshoot);
    bool isActive() const;

    void prePaintScreen(ScreenPrePaintData &data);
    void prePaintWindow(EffectWindow *w, WindowPrePaintData &data);
    void paintWindow(EffectWindow *w, WindowPaintData &data);
    void postPaintScreen();

private Q_SLOTS:
    void onWindowMinimizedChanged(KWin::EffectWindow *w);
    void onFullScreenEffectChanged();

private:
    struct AnimState {
        QElapsedTimer timer;
        qreal progress = 0.0;
        int grabRole = 0;
    };

    void attachWindow(EffectWindow *w);
    void startAnimation(EffectWindow *w, int grabRole);
    void clearAllAnimations();
    bool shouldAnimate(EffectWindow *w) const;
    qreal evaluateSpringScale(qreal t) const;

    Effect *m_ownerEffect = nullptr;
    bool m_enabled = false;
    bool m_connected = false;
    int m_durationMs = 280;
    qreal m_overshoot = 1.04;
    QHash<EffectWindow *, AnimState> m_animations;
};

} // namespace KWin
