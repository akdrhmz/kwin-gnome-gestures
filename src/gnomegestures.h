/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <kwin/effect/effect.h>

#include <memory>

namespace KWin
{

class GnomeGesturesFilter;

class GnomeGesturesEffect final : public Effect
{
    Q_OBJECT

public:
    GnomeGesturesEffect();
    ~GnomeGesturesEffect() override;

    void reconfigure(ReconfigureFlags flags) override;
    bool isActive() const override;
    int requestedEffectChainPosition() const override;

    static bool supported();

private:
    void loadSettings();

    std::unique_ptr<GnomeGesturesFilter> m_filter;
};

} // namespace KWin
