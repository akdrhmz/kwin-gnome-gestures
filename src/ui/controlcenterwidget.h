/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

namespace KWin
{

class ControlCenterWidget final : public QWidget
{
    Q_OBJECT

public:
    explicit ControlCenterWidget(QWidget *parent = nullptr);
    ~ControlCenterWidget() override = default;

    void load();
    void save();
    void defaults();

Q_SIGNALS:
    void changed();

private:
    void buildUi();
    QWidget *buildProfilesTab();
    QWidget *buildTouchpadTab();
    QWidget *buildAppRulesTab();
    QWidget *buildDesktopVisualTab();
    QWidget *buildPhysicsExtrasTab();

    void applyPreset(const QString &presetId);
    void updateEnabledStates();
    void updateConflictWarnings();
    void refreshDiagnostics();
    void refreshExtrasStatus();
    void runExtraCommand(const QStringList &args, bool isQuickLook);
    void onManualControlEdited();
    void emitChanged();

    static void populateActionCombo(QComboBox *combo, bool includeNative1to1);
    static void setComboValue(QComboBox *combo, int value);
    static int comboValue(const QComboBox *combo);

    QString m_activePreset = QStringLiteral("gnome");
    QLabel *m_presetStatusLabel = nullptr;
    QLabel *m_conflictBanner = nullptr;

    // Overview tab master switches
    QCheckBox *m_enableThreeFinger = nullptr;
    QCheckBox *m_enableFourFinger = nullptr;
    QCheckBox *m_enableHold = nullptr;
    QCheckBox *m_enablePinch = nullptr;
    QCheckBox *m_enableAppRules = nullptr;
    QCheckBox *m_enableDynamicWs = nullptr;
    QCheckBox *m_enableSpring = nullptr;

    // 3-Finger
    QComboBox *m_overviewSecondUp = nullptr;
    QComboBox *m_threeFingerDown = nullptr;
    QComboBox *m_singleDesktopHorizontal = nullptr;

    // 4-Finger
    QComboBox *m_fourFingerVertMode = nullptr;
    QComboBox *m_fourFingerUp = nullptr;
    QComboBox *m_fourFingerDown = nullptr;
    QComboBox *m_fourFingerHorizMode = nullptr;
    QComboBox *m_fourFingerLeft = nullptr;
    QComboBox *m_fourFingerRight = nullptr;

    // Hold
    QSpinBox *m_holdFingers = nullptr;
    QSpinBox *m_holdDurationMs = nullptr;
    QComboBox *m_holdAction = nullptr;

    // Pinch
    QComboBox *m_pinchIn = nullptr;
    QComboBox *m_pinchOut = nullptr;

    // App Rules
    QSpinBox *m_appRuleFingers = nullptr;
    QComboBox *m_appRuleMode = nullptr;
    QLineEdit *m_appRuleClasses = nullptr;

    // Dynamic Workspaces
    QSpinBox *m_dynMinDesktops = nullptr;
    QSpinBox *m_dynMaxDesktops = nullptr;

    // Spring Animations
    QSpinBox *m_springDurationMs = nullptr;
    QDoubleSpinBox *m_springOvershoot = nullptr;

    // Physics
    QCheckBox *m_axisLock = nullptr;
    QDoubleSpinBox *m_axisLockThreshold = nullptr;
    QDoubleSpinBox *m_verticalSensitivity = nullptr;
    QDoubleSpinBox *m_horizontalSensitivity = nullptr;
    QDoubleSpinBox *m_customSwipeThreshold = nullptr;
    QDoubleSpinBox *m_pinchThreshold = nullptr;
    QDoubleSpinBox *m_sliderStepDistance = nullptr;
    QCheckBox *m_invertVertical = nullptr;
    QCheckBox *m_invertHorizontal = nullptr;

    // Live Diagnostics UI
    QPlainTextEdit *m_diagnosticsView = nullptr;
    QPushButton *m_refreshDiagBtn = nullptr;

    // Optional Extras UI
    QLabel *m_karouselStatus = nullptr;
    QPushButton *m_karouselInstallBtn = nullptr;
    QPushButton *m_karouselEnableBtn = nullptr;
    QPushButton *m_karouselDisableBtn = nullptr;
    QPushButton *m_karouselRemoveBtn = nullptr;

    QLabel *m_quickLookStatus = nullptr;
    QPushButton *m_quickLookInstallBtn = nullptr;

    bool m_karouselActive = false;
    bool m_loadedSpringState = false;
    bool m_loading = false;
};

} // namespace KWin
