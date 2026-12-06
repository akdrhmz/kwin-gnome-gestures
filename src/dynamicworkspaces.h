/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QObject>
#include <QTimer>

namespace KWin
{

class Window;

class DynamicWorkspaces final : public QObject
{
    Q_OBJECT

public:
    explicit DynamicWorkspaces(QObject *parent = nullptr);
    ~DynamicWorkspaces() override = default;

    void configure(bool enabled, int minDesktops, int maxDesktops);

private:
    void connectSignals();
    void disconnectSignals();
    void attachWindow(Window *window);
    void scheduleReconcile();
    void reconcile();
    bool isManagedWindow(const Window *window) const;

    bool m_enabled = false;
    bool m_connected = false;
    int m_minDesktops = 2;
    int m_maxDesktops = 8;
    QTimer m_timer;
};

} // namespace KWin
