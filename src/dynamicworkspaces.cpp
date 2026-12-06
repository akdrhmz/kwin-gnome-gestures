/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "dynamicworkspaces.h"

#include <kwin/virtualdesktops.h>
#include <kwin/window.h>
#include <kwin/workspace.h>

#include <QSet>
#include <algorithm>

namespace KWin
{

DynamicWorkspaces::DynamicWorkspaces(QObject *parent)
    : QObject(parent)
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(350);
    connect(&m_timer, &QTimer::timeout, this, &DynamicWorkspaces::reconcile);
}

void DynamicWorkspaces::configure(bool enabled, int minDesktops, int maxDesktops)
{
    m_minDesktops = std::clamp(minDesktops, 1, 6);
    m_maxDesktops = std::clamp(maxDesktops, std::max(2, m_minDesktops), 16);

    if (enabled == m_enabled) {
        if (m_enabled) {
            scheduleReconcile();
        }
        return;
    }

    m_enabled = enabled;
    if (m_enabled) {
        connectSignals();
        scheduleReconcile();
    } else {
        m_timer.stop();
        disconnectSignals();
    }
}

void DynamicWorkspaces::connectSignals()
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
        scheduleReconcile();
    });
    connect(ws, &Workspace::windowRemoved, this, [this](Window *) {
        scheduleReconcile();
    });
    connect(vdm, &VirtualDesktopManager::currentChanged, this, [this]() {
        scheduleReconcile();
    });

    for (Window *w : ws->windows()) {
        attachWindow(w);
    }
}

void DynamicWorkspaces::disconnectSignals()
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

void DynamicWorkspaces::attachWindow(Window *window)
{
    if (!window || !m_connected) {
        return;
    }
    connect(window, &Window::desktopsChanged, this, &DynamicWorkspaces::scheduleReconcile, Qt::UniqueConnection);
}

void DynamicWorkspaces::scheduleReconcile()
{
    if (!m_enabled) {
        return;
    }
    m_timer.start();
}

bool DynamicWorkspaces::isManagedWindow(const Window *window) const
{
    if (!window) {
        return false;
    }
    if (window->isDesktop() || window->isDock() || window->isPopupWindow() || window->isSplash() || window->isUtility()) {
        return false;
    }
    if (window->isOnAllDesktops()) {
        return false;
    }
    return window->isNormalWindow() || window->isDialog();
}

void DynamicWorkspaces::reconcile()
{
    if (!m_enabled) {
        return;
    }
    auto *ws = workspace();
    auto *vdm = VirtualDesktopManager::self();
    if (!ws || !vdm) {
        return;
    }

    QList<VirtualDesktop *> desktops = vdm->desktops();
    if (desktops.isEmpty()) {
        return;
    }

    // Track which desktops have at least one managed window
    QSet<VirtualDesktop *> occupied;
    for (Window *w : ws->windows()) {
        if (!isManagedWindow(w)) {
            continue;
        }
        const auto wDesktops = w->desktops();
        for (VirtualDesktop *vd : wDesktops) {
            if (vd) {
                occupied.insert(vd);
            }
        }
    }

    // 1. Ensure minimum desktop count
    while (static_cast<int>(vdm->count()) < m_minDesktops) {
        vdm->createVirtualDesktop(vdm->count());
    }

    desktops = vdm->desktops();
    if (desktops.isEmpty()) {
        return;
    }

    // 2. GNOME rule: if the last desktop is occupied and count < max, append 1 empty desktop
    VirtualDesktop *last = desktops.last();
    if (occupied.contains(last) && static_cast<int>(desktops.size()) < m_maxDesktops) {
        vdm->createVirtualDesktop(desktops.size());
        return;
    }

    // 3. Remove trailing empty desktops beyond (last occupied + 1 empty), never removing the current desktop
    VirtualDesktop *current = vdm->currentDesktop();
    while (static_cast<int>(desktops.size()) > m_minDesktops && desktops.size() >= 2) {
        VirtualDesktop *tail = desktops.last();
        VirtualDesktop *beforeTail = desktops.at(desktops.size() - 2);
        if (tail == current || occupied.contains(tail) || occupied.contains(beforeTail)) {
            break;
        }
        vdm->removeVirtualDesktop(tail);
        desktops = vdm->desktops();
    }
}

} // namespace KWin
