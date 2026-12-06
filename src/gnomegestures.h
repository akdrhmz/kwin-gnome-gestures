/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <kwin/effect/effect.h>

#include <memory>

namespace KWin
{

class AutoTiler;
class DynamicWorkspaces;
class GnomeGesturesFilter;
class SpringAnimator;

class GnomeGesturesEffect final : public Effect
{
    Q_OBJECT

public:
    GnomeGesturesEffect();
    ~GnomeGesturesEffect() override;

    void reconfigure(ReconfigureFlags flags) override;
    bool isActive() const override;
    int requestedEffectChainPosition() const override;

    void prePaintScreen(ScreenPrePaintData &data) override;
    void prePaintWindow(RenderView *view, EffectWindow *w, WindowPrePaintData &data) override;
    [[nodiscard]] bool paintWindow(const RenderTarget &renderTarget, const RenderViewport &viewport, EffectWindow *w, int mask, const Region &deviceRegion, WindowPaintData &data) override;
    void postPaintScreen() override;

    static bool supported();

private:
    void loadSettings();

    std::unique_ptr<GnomeGesturesFilter> m_filter;
    std::unique_ptr<DynamicWorkspaces> m_dynamicWorkspaces;
    std::unique_ptr<SpringAnimator> m_springAnimator;
    std::unique_ptr<AutoTiler> m_autoTiler;
};

} // namespace KWin
