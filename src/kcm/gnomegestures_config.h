/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KCModule>

namespace KWin
{

class ControlCenterWidget;

class GnomeGesturesEffectConfig final : public KCModule
{
    Q_OBJECT

public:
    explicit GnomeGesturesEffectConfig(QObject *parent, const KPluginMetaData &data);
    ~GnomeGesturesEffectConfig() override = default;

    void load() override;
    void save() override;
    void defaults() override;

private:
    ControlCenterWidget *m_center = nullptr;
};

} // namespace KWin
