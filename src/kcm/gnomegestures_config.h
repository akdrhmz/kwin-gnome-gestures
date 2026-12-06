/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KCModule>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;

namespace KWin
{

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
    void buildUi();
    void updateEnabledStates();
    void markChanged();
    static void populateActionCombo(QComboBox *combo, bool includeNative1to1);
    static void setComboValue(QComboBox *combo, int value);
    static int comboValue(const QComboBox *combo);

    // 3-finger GNOME flow
    QCheckBox *m_enableThreeFinger = nullptr;
    QComboBox *m_overviewSecondUp = nullptr;
    QComboBox *m_threeFingerDown = nullptr;
    QComboBox *m_singleDesktopHorizontal = nullptr;

    // 4-finger window management
    QCheckBox *m_enableFourFinger = nullptr;
    QComboBox *m_fourFingerUp = nullptr;
    QComboBox *m_fourFingerDown = nullptr;
    QComboBox *m_fourFingerLeft = nullptr;
    QComboBox *m_fourFingerRight = nullptr;

    // Pinch gestures
    QCheckBox *m_enablePinch = nullptr;
    QComboBox *m_pinchIn = nullptr;
    QComboBox *m_pinchOut = nullptr;

    // Physics & feel
    QCheckBox *m_axisLock = nullptr;
    QDoubleSpinBox *m_axisLockThreshold = nullptr;
    QDoubleSpinBox *m_verticalSensitivity = nullptr;
    QDoubleSpinBox *m_horizontalSensitivity = nullptr;
    QDoubleSpinBox *m_customSwipeThreshold = nullptr;
    QDoubleSpinBox *m_pinchThreshold = nullptr;
    QCheckBox *m_invertVertical = nullptr;
    QCheckBox *m_invertHorizontal = nullptr;

    bool m_loading = false;
};

} // namespace KWin
