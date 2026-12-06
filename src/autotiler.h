/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "gestureactions.h"

#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>

namespace KWin
{

class Window;

class AutoTiler final : public QObject
{
    Q_OBJECT

public:
    explicit AutoTiler(QObject *parent = nullptr);
    ~AutoTiler() override = default;

    void configure(bool enabled, TilingLayoutMode layout, int gapPx, qreal masterRatio, const QSet<QString> &excludedClasses);

private:
    void connectSignals();
    void disconnectSignals();
    void attachWindow(Window *window);
    void scheduleTile();
    void tileCurrentDesktop();
    bool isTileable(const Window *window) const;

    bool m_enabled = false;
    bool m_connected = false;
    TilingLayoutMode m_layout = TilingLayoutMode::MasterStack;
    int m_gapPx = 10;
    qreal m_masterRatio = 0.55;
    QSet<QString> m_excludedClasses;
    QTimer m_timer;
};

} // namespace KWin
