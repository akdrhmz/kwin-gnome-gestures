/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "gnomegestures_config.h"
#include "../ui/controlcenterwidget.h"

#include <KPluginFactory>
#include <QVBoxLayout>

namespace KWin
{

K_PLUGIN_CLASS(GnomeGesturesEffectConfig)

GnomeGesturesEffectConfig::GnomeGesturesEffectConfig(QObject *parent, const KPluginMetaData &data)
    : KCModule(parent, data)
{
    auto *layout = new QVBoxLayout(widget());
    layout->setContentsMargins(0, 0, 0, 0);

    m_center = new ControlCenterWidget(widget());
    layout->addWidget(m_center);

    connect(m_center, &ControlCenterWidget::changed, this, [this]() {
        setNeedsSave(true);
    });
}

void GnomeGesturesEffectConfig::load()
{
    if (m_center) {
        m_center->load();
    }
    setNeedsSave(false);
}

void GnomeGesturesEffectConfig::save()
{
    if (m_center) {
        m_center->save();
    }
    setNeedsSave(false);
}

void GnomeGesturesEffectConfig::defaults()
{
    if (m_center) {
        m_center->defaults();
    }
    setNeedsSave(true);
}

} // namespace KWin

#include "gnomegestures_config.moc"
