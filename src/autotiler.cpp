/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "autotiler.h"

#include <kwin/virtualdesktops.h>
#include <kwin/window.h>
#include <kwin/workspace.h>

#include <algorithm>
#include <cmath>

namespace KWin
{

AutoTiler::AutoTiler(QObject *parent)
    : QObject(parent)
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(120);
    connect(&m_timer, &QTimer::timeout, this, &AutoTiler::tileCurrentDesktop);
}

void AutoTiler::configure(bool enabled, TilingLayoutMode layout, int gapPx, qreal masterRatio, const QSet<QString> &excludedClasses)
{
    m_layout = layout;
    m_gapPx = std::clamp(gapPx, 0, 40);
    m_masterRatio = std::clamp(masterRatio, 0.35, 0.75);
    m_excludedClasses = excludedClasses;

    if (enabled == m_enabled) {
        if (m_enabled) {
            scheduleTile();
        }
        return;
    }

    m_enabled = enabled;
    if (m_enabled) {
        connectSignals();
        scheduleTile();
    } else {
        m_timer.stop();
        disconnectSignals();
    }
}

void AutoTiler::connectSignals()
{
    if (m_connected) {
        return;
    }
    auto *ws = workspace();
    auto *vdm = VirtualDesktopManager::self();
    if (!ws || !vdm) {
        return;
    }

    m_connected = true;
    connect(ws, &Workspace::windowAdded, this, [this](Window *w) {
        attachWindow(w);
        scheduleTile();
    });
    connect(ws, &Workspace::windowRemoved, this, [this](Window *) {
        scheduleTile();
    });
    connect(vdm, &VirtualDesktopManager::currentChanged, this, [this]() {
        scheduleTile();
    });

    for (Window *w : ws->windows()) {
        attachWindow(w);
    }
}

void AutoTiler::disconnectSignals()
{
    if (!m_connected) {
        return;
    }
    m_connected = false;
    if (auto *ws = workspace()) {
        disconnect(ws, nullptr, this, nullptr);
        for (Window *w : ws->windows()) {
            disconnect(w, nullptr, this, nullptr);
        }
    }
    if (auto *vdm = VirtualDesktopManager::self()) {
        disconnect(vdm, nullptr, this, nullptr);
    }
}

void AutoTiler::attachWindow(Window *window)
{
    if (!window || !m_connected) {
        return;
    }
    connect(window, &Window::minimizedChanged, this, &AutoTiler::scheduleTile, Qt::UniqueConnection);
    connect(window, &Window::desktopsChanged, this, &AutoTiler::scheduleTile, Qt::UniqueConnection);
    connect(window, &Window::fullScreenChanged, this, &AutoTiler::scheduleTile, Qt::UniqueConnection);
}

void AutoTiler::scheduleTile()
{
    if (!m_enabled) {
        return;
    }
    m_timer.start();
}

bool AutoTiler::isTileable(const Window *window) const
{
    if (!window || !window->isNormalWindow()) {
        return false;
    }
    if (window->isDesktop() || window->isDock() || window->isDialog()
        || window->isPopupWindow() || window->isSplash() || window->isUtility()
        || window->isMinimized() || window->isFullScreen()) {
        return false;
    }
    const QString cls = window->resourceClass().trimmed().toLower();
    if (!cls.isEmpty()) {
        if (m_excludedClasses.contains(cls)) {
            return false;
        }
        for (const QString &ex : m_excludedClasses) {
            if (!ex.isEmpty() && cls.contains(ex)) {
                return false;
            }
        }
    }
    return true;
}

void AutoTiler::tileCurrentDesktop()
{
    if (!m_enabled) {
        return;
    }
    auto *ws = workspace();
    auto *vdm = VirtualDesktopManager::self();
    if (!ws || !vdm) {
        return;
    }

    VirtualDesktop *currentDesktop = vdm->currentDesktop();
    if (!currentDesktop) {
        return;
    }

    QList<Window *> targets;
    for (Window *w : ws->windows()) {
        if (!isTileable(w)) {
            continue;
        }
        if (w->isOnAllDesktops() || w->desktops().contains(currentDesktop)) {
            targets.append(w);
        }
    }

    if (targets.isEmpty()) {
        return;
    }

    const RectF area = ws->clientArea(PlacementArea, targets.first());
    if (area.width() < 200 || area.height() < 200) {
        return;
    }

    const qreal gap = static_cast<qreal>(m_gapPx);
    const int n = targets.size();

    if (n == 1) {
        RectF r(area.x() + gap, area.y() + gap, area.width() - 2.0 * gap, area.height() - 2.0 * gap);
        targets[0]->moveResize(r);
        return;
    }

    if (m_layout == TilingLayoutMode::HorizontalStrip) {
        const qreal totalGaps = gap * static_cast<qreal>(n + 1);
        const qreal colW = (area.width() - totalGaps) / static_cast<qreal>(n);
        const qreal colH = area.height() - 2.0 * gap;
        for (int i = 0; i < n; ++i) {
            const qreal x = area.x() + gap + static_cast<qreal>(i) * (colW + gap);
            const qreal y = area.y() + gap;
            targets[i]->moveResize(RectF(std::round(x), std::round(y), std::round(colW), std::round(colH)));
        }
        return;
    }

    // Master + Stack layout
    const qreal masterW = std::round((area.width() - 3.0 * gap) * m_masterRatio);
    const qreal stackW = std::round(area.width() - 3.0 * gap - masterW);
    const qreal fullH = area.height() - 2.0 * gap;

    targets[0]->moveResize(RectF(
        std::round(area.x() + gap),
        std::round(area.y() + gap),
        masterW,
        std::round(fullH)));

    const int stackCount = n - 1;
    const qreal stackTotalGaps = gap * static_cast<qreal>(stackCount + 1);
    const qreal stackH = (area.height() - stackTotalGaps) / static_cast<qreal>(stackCount);
    const qreal stackX = std::round(area.x() + 2.0 * gap + masterW);

    for (int i = 0; i < stackCount; ++i) {
        const qreal y = area.y() + gap + static_cast<qreal>(i) * (stackH + gap);
        targets[i + 1]->moveResize(RectF(stackX, std::round(y), stackW, std::round(stackH)));
    }
}

} // namespace KWin
