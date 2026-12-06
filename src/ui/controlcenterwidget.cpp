/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "controlcenterwidget.h"
#include "../gestureactions.h"
#include "gnomegesturesconfig.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTabWidget>
#include <QVBoxLayout>

namespace KWin
{

namespace
{

bool isTurkishLocale()
{
    return QLocale::system().language() == QLocale::Turkish;
}

QString trText(const char *en, const char *tr)
{
    return isTurkishLocale() ? QString::fromUtf8(tr) : QString::fromUtf8(en);
}

QString findCliBinary()
{
    const QString homeCli = QStandardPaths::findExecutable(
        QStringLiteral("gnome-gestures"),
        {QDir::homePath() + QStringLiteral("/.local/bin")});
    if (!homeCli.isEmpty()) {
        return homeCli;
    }
    return QStandardPaths::findExecutable(QStringLiteral("gnome-gestures"));
}

QWidget *wrapInScroll(QWidget *inner)
{
    auto *scroll = new QScrollArea();
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(inner);
    return scroll;
}

} // namespace

ControlCenterWidget::ControlCenterWidget(QWidget *parent)
    : QWidget(parent)
{
    buildUi();
    load();
    refreshExtrasStatus();
}

void ControlCenterWidget::populateActionCombo(QComboBox *combo, bool includeNative1to1)
{
    combo->clear();
    combo->addItem(trText("Disabled", "Devre Dışı"), static_cast<int>(GestureAction::None));
    if (includeNative1to1) {
        combo->addItem(trText("Overview (1:1 Native)", "Genel Bakış (1:1 Yerel)"), static_cast<int>(GestureAction::NativeOverview1to1));
        combo->addItem(trText("Desktop Grid (1:1 Native)", "Masaüstü Izgarası (1:1 Yerel)"), static_cast<int>(GestureAction::NativeGrid1to1));
    }
    combo->addItem(trText("Application Launcher / AppGrid", "Uygulama Izgarası / Başlatıcı"), static_cast<int>(GestureAction::AppLauncher));
    combo->addItem(trText("Present All Windows (Expose)", "Tüm Pencereleri Göster (Expose)"), static_cast<int>(GestureAction::WindowExpose));
    combo->addItem(trText("Peek at Desktop", "Masaüstünü Göster"), static_cast<int>(GestureAction::ShowDesktop));
    combo->addItem(trText("Open KRunner (Spotlight)", "KRunner Arama Aç (Spotlight)"), static_cast<int>(GestureAction::KRunner));
    combo->addItem(trText("Maximize Window", "Pencereyi Büyüt"), static_cast<int>(GestureAction::MaximizeWindow));
    combo->addItem(trText("Restore / Minimize Window", "Pencereyi Geri Al / Küçült"), static_cast<int>(GestureAction::RestoreOrMinimize));
    combo->addItem(trText("Toggle Fullscreen", "Tam Ekran Aç/Kapat"), static_cast<int>(GestureAction::FullscreenWindow));
    combo->addItem(trText("Quick Tile Left", "Pencereyi Sola Yasla"), static_cast<int>(GestureAction::QuickTileLeft));
    combo->addItem(trText("Quick Tile Right", "Pencereyi Sağa Yasla"), static_cast<int>(GestureAction::QuickTileRight));
    combo->addItem(trText("Move Window to Previous Desktop", "Pencereyi Önceki Masaüstüne Taşı"), static_cast<int>(GestureAction::WindowToPrevDesktop));
    combo->addItem(trText("Move Window to Next Desktop", "Pencereyi Sonraki Masaüstüne Taşı"), static_cast<int>(GestureAction::WindowToNextDesktop));
    combo->addItem(trText("Live Alt+Tab (Hold-to-Switch)", "Canlı Alt+Tab (Sürükleyerek Seç)"), static_cast<int>(GestureAction::LiveTaskSwitcher));
    combo->addItem(trText("Live Volume Slider", "Canlı Ses Sürgüsü"), static_cast<int>(GestureAction::LiveVolumeSlider));
    combo->addItem(trText("Live Brightness Slider", "Canlı Parlaklık Sürgüsü"), static_cast<int>(GestureAction::LiveBrightnessSlider));
    combo->addItem(trText("Switch to Next Window", "Sonraki Pencereye Geç"), static_cast<int>(GestureAction::NextWindow));
    combo->addItem(trText("Switch to Previous Window", "Önceki Pencereye Geç"), static_cast<int>(GestureAction::PrevWindow));
    combo->addItem(trText("Switch to Next Tab (Ctrl+Tab)", "Sonraki Sekme (Ctrl+Tab)"), static_cast<int>(GestureAction::SwitchTabNext));
    combo->addItem(trText("Switch to Previous Tab (Ctrl+Shift+Tab)", "Önceki Sekme (Ctrl+Shift+Tab)"), static_cast<int>(GestureAction::SwitchTabPrev));
    combo->addItem(trText("Navigate Back (Alt+Left)", "Geri Git (Alt+Sol)"), static_cast<int>(GestureAction::NavigateBack));
    combo->addItem(trText("Navigate Forward (Alt+Right)", "İleri Git (Alt+Sağ)"), static_cast<int>(GestureAction::NavigateForward));
    combo->addItem(trText("Close Active Window", "Aktif Pencereyi Kapat"), static_cast<int>(GestureAction::CloseWindow));
}

void ControlCenterWidget::setComboValue(QComboBox *combo, int value)
{
    const int idx = combo->findData(value);
    combo->setCurrentIndex(idx >= 0 ? idx : 0);
}

int ControlCenterWidget::comboValue(const QComboBox *combo)
{
    return combo->currentData().toInt();
}

void ControlCenterWidget::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(4, 4, 4, 4);

    auto *tabs = new QTabWidget(this);
    tabs->addTab(wrapInScroll(buildProfilesTab()), trText("Profiles & Modules", "Profiller & Modüller"));
    tabs->addTab(wrapInScroll(buildTouchpadTab()), trText("Touchpad Gestures", "Dokunmatik Yüzey"));
    tabs->addTab(wrapInScroll(buildAppRulesTab()), trText("App Rules", "Uygulama Kuralları"));
    tabs->addTab(wrapInScroll(buildDesktopVisualTab()), trText("Desktop & Visuals", "Masaüstü & Görsel"));
    tabs->addTab(wrapInScroll(buildPhysicsExtrasTab()), trText("Physics & Extras", "Fizik & Ek Modüller"));

    root->addWidget(tabs);

    auto connectCheck = [this](QCheckBox *cb) {
        connect(cb, &QCheckBox::toggled, this, [this]() {
            updateEnabledStates();
            emitChanged();
        });
    };
    auto connectCombo = [this](QComboBox *cb) {
        connect(cb, &QComboBox::currentIndexChanged, this, [this]() {
            updateEnabledStates();
            emitChanged();
        });
    };
    auto connectSpin = [this](QSpinBox *sb) {
        connect(sb, QOverload<int>::of(&QSpinBox::valueChanged), this, [this]() {
            emitChanged();
        });
    };
    auto connectDoubleSpin = [this](QDoubleSpinBox *sb) {
        connect(sb, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this]() {
            emitChanged();
        });
    };
    auto connectEdit = [this](QLineEdit *le) {
        connect(le, &QLineEdit::textEdited, this, [this]() {
            emitChanged();
        });
    };

    connectCheck(m_enableThreeFinger);
    connectCheck(m_enableFourFinger);
    connectCheck(m_enableHold);
    connectCheck(m_enablePinch);
    connectCheck(m_enableAppRules);
    connectCheck(m_enableDynamicWs);
    connectCheck(m_enableSpring);
    connectCheck(m_enableTiling);
    connectCheck(m_axisLock);
    connectCheck(m_invertVertical);
    connectCheck(m_invertHorizontal);

    connectCombo(m_overviewSecondUp);
    connectCombo(m_threeFingerDown);
    connectCombo(m_singleDesktopHorizontal);
    connectCombo(m_fourFingerVertMode);
    connectCombo(m_fourFingerUp);
    connectCombo(m_fourFingerDown);
    connectCombo(m_fourFingerHorizMode);
    connectCombo(m_fourFingerLeft);
    connectCombo(m_fourFingerRight);
    connectCombo(m_holdAction);
    connectCombo(m_pinchIn);
    connectCombo(m_pinchOut);
    connectCombo(m_appRuleMode);
    connectCombo(m_tilingLayout);

    connectSpin(m_holdFingers);
    connectSpin(m_holdDurationMs);
    connectSpin(m_appRuleFingers);
    connectSpin(m_dynMinDesktops);
    connectSpin(m_dynMaxDesktops);
    connectSpin(m_springDurationMs);
    connectSpin(m_tilingGap);

    connectDoubleSpin(m_springOvershoot);
    connectDoubleSpin(m_tilingMasterRatio);
    connectDoubleSpin(m_axisLockThreshold);
    connectDoubleSpin(m_verticalSensitivity);
    connectDoubleSpin(m_horizontalSensitivity);
    connectDoubleSpin(m_customSwipeThreshold);
    connectDoubleSpin(m_pinchThreshold);
    connectDoubleSpin(m_sliderStepDistance);

    connectEdit(m_appRuleClasses);
    connectEdit(m_tilingExcluded);
}

QWidget *ControlCenterWidget::buildProfilesTab()
{
    auto *page = new QWidget();
    auto *layout = new QVBoxLayout(page);
    layout->setSpacing(12);

    auto *presetGroup = new QGroupBox(trText("One-Click Desktop Profiles", "Tek Tıkla Hazır Profiller"), page);
    auto *presetLayout = new QVBoxLayout(presetGroup);

    auto *desc = new QLabel(
        trText("Pick a ready-made feel from GNOME, macOS, Windows 11, or Power User. You can fine-tune every module below.",
               "GNOME, macOS, Windows 11 veya Güç Kullanıcısı düzenini tek tıkla uygula. İstediğin her modülü aşağıdan ayrı ayrı açıp kapatabilirsin."),
        presetGroup);
    desc->setWordWrap(true);
    presetLayout->addWidget(desc);

    auto *btnGrid = new QGridLayout();
    auto addPresetBtn = [&](int row, int col, const QString &title, const QString &tip, const QString &id) {
        auto *btn = new QPushButton(title, presetGroup);
        btn->setToolTip(tip);
        btn->setMinimumHeight(38);
        connect(btn, &QPushButton::clicked, this, [this, id]() {
            applyPreset(id);
        });
        btnGrid->addWidget(btn, row, col);
    };

    addPresetBtn(0, 0,
                 trText("GNOME 40+ Flow", "GNOME 40+ Akışı"),
                 trText("3-finger 1:1 Overview/Grid/Desktops + Dynamic Workspaces + 4-finger window management",
                        "3 parmak 1:1 Genel Bakış/Izgara/Masaüstü + Dinamik Çalışma Alanları + 4 parmak pencere yönetimi"),
                 QStringLiteral("gnome"));
    addPresetBtn(0, 1,
                 trText("macOS Trackpad", "macOS Trackpad"),
                 trText("3-finger Overview/Desktops + 3-finger Pinch + Hold for KRunner + 4-finger Live Volume & Alt+Tab",
                        "3 parmak Genel Bakış/Masaüstü + Kıstırma + Basılı Tutma (Spotlight/KRunner) + 4 parmak Canlı Ses & Alt+Tab"),
                 QStringLiteral("macos"));
    addPresetBtn(1, 0,
                 trText("Windows 11 Precision", "Windows 11 Precision"),
                 trText("3-finger Overview & Show Desktop + Live Alt+Tab + 4-finger Desktop/Window control",
                        "3 parmak Genel Bakış ve Masaüstünü Göster + Canlı Alt+Tab + 4 parmak pencere kontrolü"),
                 QStringLiteral("win11"));
    addPresetBtn(1, 1,
                 trText("Power User (All-In)", "Güç Kullanıcısı (Tam Paket)"),
                 trText("GNOME 1:1 + Dynamic Workspaces + Spring Animations + Live Volume + Browser Tab Rules + Hold KRunner",
                        "GNOME 1:1 + Dinamik Çalışma Alanları + Yaylı Animasyonlar + Canlı Ses + Tarayıcı Sekme Kuralları + Hold KRunner"),
                 QStringLiteral("power"));

    presetLayout->addLayout(btnGrid);

    m_presetStatusLabel = new QLabel(presetGroup);
    m_presetStatusLabel->setEnabled(false);
    presetLayout->addWidget(m_presetStatusLabel);
    layout->addWidget(presetGroup);

    auto *modGroup = new QGroupBox(trText("Module Switches (Enable / Disable Independently)", "Bağımsız Modül Anahtarları (İstediğini Aç / Kapat)"), page);
    auto *modLayout = new QVBoxLayout(modGroup);

    m_enableThreeFinger = new QCheckBox(
        trText("3-Finger GNOME 1:1 Navigation (Overview, Grid, Virtual Desktops)",
               "3 Parmak GNOME 1:1 Akışı (Genel Bakış, Izgara, Sanal Masaüstleri)"),
        modGroup);
    m_enableFourFinger = new QCheckBox(
        trText("4-Finger Gestures (Window Management / Live Volume / Live Alt+Tab)",
               "4 Parmak Hareketleri (Pencere Yönetimi / Canlı Ses / Canlı Alt+Tab)"),
        modGroup);
    m_enableHold = new QCheckBox(
        trText("3/4-Finger Hold Gesture (Hold still to open KRunner / Launcher)",
               "3/4 Parmak Basılı Tutma (Sabit tutunca KRunner / Başlatıcı açar)"),
        modGroup);
    m_enablePinch = new QCheckBox(
        trText("3-Finger Pinch Gestures (1:1 Pinch-to-Overview & Spread-to-Desktop)",
               "3 Parmak Kıstırma Hareketleri (1:1 İçe Genel Bakış / Dışa Masaüstü)"),
        modGroup);
    m_enableAppRules = new QCheckBox(
        trText("Per-App Gesture Rules (Switch Tabs in Browsers & Code Editors)",
               "Uygulama Bazlı Kurallar (Tarayıcı ve Editörlerde Sekme Değiştir)"),
        modGroup);
    m_enableDynamicWs = new QCheckBox(
        trText("GNOME Dynamic Workspaces (Auto-add/remove empty trailing desktop)",
               "GNOME Dinamik Çalışma Alanları (Otomatik boş masaüstü ekle/temizle)"),
        modGroup);
    m_enableSpring = new QCheckBox(
        trText("Hyprland-Style Spring Window Animations (Elastic pop-in physics)",
               "Yaylı (Spring) Pencere Animasyonları (Açılışta hafif elastik fizik)"),
        modGroup);
    m_enableTiling = new QCheckBox(
        trText("Smart Auto-Tiling (COSMIC Master+Stack or Niri Horizontal Columns)",
               "Akıllı Pencere Döşeme (COSMIC Master+Stack veya Niri Yatay Sütunlar — opsiyonel)"),
        modGroup);

    modLayout->addWidget(m_enableThreeFinger);
    modLayout->addWidget(m_enableFourFinger);
    modLayout->addWidget(m_enableHold);
    modLayout->addWidget(m_enablePinch);
    modLayout->addWidget(m_enableAppRules);
    modLayout->addWidget(m_enableDynamicWs);
    modLayout->addWidget(m_enableSpring);
    modLayout->addWidget(m_enableTiling);

    layout->addWidget(modGroup);
    layout->addStretch();
    return page;
}

QWidget *ControlCenterWidget::buildTouchpadTab()
{
    auto *page = new QWidget();
    auto *layout = new QVBoxLayout(page);
    layout->setSpacing(12);

    // 3-Finger Group
    auto *threeGroup = new QGroupBox(trText("3-Finger GNOME 1:1 Flow", "3 Parmak GNOME 1:1 Akışı"), page);
    auto *threeForm = new QFormLayout(threeGroup);

    m_overviewSecondUp = new QComboBox(threeGroup);
    populateActionCombo(m_overviewSecondUp, true);
    threeForm->addRow(
        trText("Swipe up again (in Overview):", "Genel Bakış açıkken tekrar yukarı:"),
        m_overviewSecondUp);

    m_threeFingerDown = new QComboBox(threeGroup);
    populateActionCombo(m_threeFingerDown, true);
    threeForm->addRow(
        trText("Swipe down (on Desktop):", "Masaüstündeyken aşağı:"),
        m_threeFingerDown);

    m_singleDesktopHorizontal = new QComboBox(threeGroup);
    m_singleDesktopHorizontal->addItem(trText("Native Virtual Desktop behavior", "Yerel Sanal Masaüstü davranışı"), 0);
    m_singleDesktopHorizontal->addItem(trText("Switch Next/Prev Window", "Sonraki/Önceki Pencereye Geç"), 1);
    m_singleDesktopHorizontal->addItem(trText("Live Alt+Tab (Hold-to-Switch)", "Canlı Alt+Tab (Sürükleyerek Seç)"), 2);
    threeForm->addRow(
        trText("Left/Right with 1 desktop:", "Tek masaüstü varken sağ/sol:"),
        m_singleDesktopHorizontal);

    layout->addWidget(threeGroup);

    // 4-Finger Group
    auto *fourGroup = new QGroupBox(trText("4-Finger Gestures (Window Control / Live Sliders / Alt+Tab)", "4 Parmak Hareketleri (Pencere / Canlı Sürgü / Alt+Tab)"), page);
    auto *fourForm = new QFormLayout(fourGroup);

    m_fourFingerVertMode = new QComboBox(fourGroup);
    m_fourFingerVertMode->addItem(trText("Custom Up / Down Actions", "Özel Yukarı / Aşağı Aksiyonları"), 0);
    m_fourFingerVertMode->addItem(trText("1:1 Live Volume Slider (with OSD)", "1:1 Canlı Ses Sürgüsü (OSD Göstergeli)"), 1);
    m_fourFingerVertMode->addItem(trText("1:1 Live Brightness Slider (with OSD)", "1:1 Canlı Parlaklık Sürgüsü (OSD Göstergeli)"), 2);
    fourForm->addRow(trText("4-finger vertical mode:", "4 parmak dikey modu:"), m_fourFingerVertMode);

    m_fourFingerUp = new QComboBox(fourGroup);
    populateActionCombo(m_fourFingerUp, true);
    fourForm->addRow(trText("4-finger swipe up:", "4 parmak yukarı:"), m_fourFingerUp);

    m_fourFingerDown = new QComboBox(fourGroup);
    populateActionCombo(m_fourFingerDown, true);
    fourForm->addRow(trText("4-finger swipe down:", "4 parmak aşağı:"), m_fourFingerDown);

    m_fourFingerHorizMode = new QComboBox(fourGroup);
    m_fourFingerHorizMode->addItem(trText("Custom Left / Right Actions", "Özel Sola / Sağa Aksiyonları"), 0);
    m_fourFingerHorizMode->addItem(trText("Live Alt+Tab (Windows 11 Hold-to-Switch)", "Canlı Alt+Tab (Windows 11 Sürükleyerek Seç)"), 1);
    m_fourFingerHorizMode->addItem(trText("Continuous Tab Switching (Ctrl+Tab)", "Sürekli Sekme Değiştir (Ctrl+Tab)"), 2);
    m_fourFingerHorizMode->addItem(trText("1:1 Live Brightness Slider (with OSD)", "1:1 Canlı Parlaklık Sürgüsü (OSD Göstergeli)"), 3);
    m_fourFingerHorizMode->addItem(trText("1:1 Live Volume Slider (with OSD)", "1:1 Canlı Ses Sürgüsü (OSD Göstergeli)"), 4);
    fourForm->addRow(trText("4-finger horizontal mode:", "4 parmak yatay modu:"), m_fourFingerHorizMode);

    m_fourFingerLeft = new QComboBox(fourGroup);
    populateActionCombo(m_fourFingerLeft, true);
    fourForm->addRow(trText("4-finger swipe left:", "4 parmak sola:"), m_fourFingerLeft);

    m_fourFingerRight = new QComboBox(fourGroup);
    populateActionCombo(m_fourFingerRight, true);
    fourForm->addRow(trText("4-finger swipe right:", "4 parmak sağa:"), m_fourFingerRight);

    layout->addWidget(fourGroup);

    // Hold Group
    auto *holdGroup = new QGroupBox(trText("Hold Gesture (Rest Fingers)", "Basılı Tutma Hareketi (Hold)"), page);
    auto *holdForm = new QFormLayout(holdGroup);

    m_holdFingers = new QSpinBox(holdGroup);
    m_holdFingers->setRange(3, 4);
    holdForm->addRow(trText("Finger count:", "Parmak sayısı:"), m_holdFingers);

    m_holdDurationMs = new QSpinBox(holdGroup);
    m_holdDurationMs->setRange(200, 1200);
    m_holdDurationMs->setSingleStep(50);
    m_holdDurationMs->setSuffix(QStringLiteral(" ms"));
    holdForm->addRow(trText("Hold duration:", "Basılı tutma süresi:"), m_holdDurationMs);

    m_holdAction = new QComboBox(holdGroup);
    populateActionCombo(m_holdAction, false);
    holdForm->addRow(trText("Hold action:", "Basılı tutma aksiyonu:"), m_holdAction);

    layout->addWidget(holdGroup);

    // Pinch Group
    auto *pinchGroup = new QGroupBox(trText("3-Finger Pinch Gestures", "3 Parmak Kıstırma Hareketleri"), page);
    auto *pinchForm = new QFormLayout(pinchGroup);

    m_pinchIn = new QComboBox(pinchGroup);
    populateActionCombo(m_pinchIn, true);
    pinchForm->addRow(trText("3-finger pinch in (close):", "3 parmak kıstırma (içe):"), m_pinchIn);

    m_pinchOut = new QComboBox(pinchGroup);
    populateActionCombo(m_pinchOut, true);
    pinchForm->addRow(trText("3-finger pinch out (spread):", "3 parmak açma (dışa):"), m_pinchOut);

    layout->addWidget(pinchGroup);
    layout->addStretch();
    return page;
}

QWidget *ControlCenterWidget::buildAppRulesTab()
{
    auto *page = new QWidget();
    auto *layout = new QVBoxLayout(page);
    layout->setSpacing(12);

    auto *group = new QGroupBox(trText("Application-Specific Horizontal Swipe", "Uygulama Bazlı Yatay Kaydırma Kuralları"), page);
    auto *form = new QFormLayout(group);

    auto *info = new QLabel(
        trText("When one of the apps below is focused, horizontal swiping with the selected finger count switches tabs or navigates back/forward instead of the global action.",
               "Aşağıdaki uygulamalardan biri aktifken seçtiğin parmak sayısıyla sağa/sola kaydırmak genel aksiyon yerine sekme değiştirir veya geri/ileri gider."),
        group);
    info->setWordWrap(true);
    form->addRow(info);

    m_appRuleFingers = new QSpinBox(group);
    m_appRuleFingers->setRange(3, 4);
    form->addRow(trText("Finger count for app rules:", "Uygulama kuralı parmak sayısı:"), m_appRuleFingers);

    m_appRuleMode = new QComboBox(group);
    m_appRuleMode->addItem(trText("Disabled", "Devre Dışı"), static_cast<int>(AppRuleMode::Disabled));
    m_appRuleMode->addItem(trText("Switch Tabs (Ctrl+Tab / Ctrl+Shift+Tab)", "Sekme Değiştir (Ctrl+Tab / Ctrl+Shift+Tab)"), static_cast<int>(AppRuleMode::SwitchTabs));
    m_appRuleMode->addItem(trText("Navigate Back / Forward (Alt+Left / Alt+Right)", "Geri / İleri Git (Alt+Sol / Alt+Sağ)"), static_cast<int>(AppRuleMode::BackForward));
    form->addRow(trText("Horizontal behavior:", "Yatay hareket davranışı:"), m_appRuleMode);

    m_appRuleClasses = new QLineEdit(group);
    form->addRow(trText("Window classes (comma-separated):", "Pencere sınıfları (virgülle ayır):"), m_appRuleClasses);

    auto *resetBtn = new QPushButton(trText("Restore Default Browser & Editor List", "Varsayılan Tarayıcı & Editör Listesini Yükle"), group);
    connect(resetBtn, &QPushButton::clicked, this, [this]() {
        m_appRuleClasses->setText(QStringLiteral("firefox,org.mozilla.firefox,microsoft-edge,microsoft-edge-beta,chromium,google-chrome,brave-browser,vivaldi,zen,code,code-oss,codium,kate,org.kde.kate,konsole,org.kde.konsole,dolphin,org.kde.dolphin"));
        emitChanged();
    });
    form->addRow(QString(), resetBtn);

    layout->addWidget(group);
    layout->addStretch();
    return page;
}

QWidget *ControlCenterWidget::buildDesktopVisualTab()
{
    auto *page = new QWidget();
    auto *layout = new QVBoxLayout(page);
    layout->setSpacing(12);

    // Dynamic Workspaces
    auto *dynGroup = new QGroupBox(trText("GNOME Dynamic Workspaces", "GNOME Dinamik Çalışma Alanları"), page);
    auto *dynForm = new QFormLayout(dynGroup);

    auto *dynInfo = new QLabel(
        trText("Automatically keeps 1 empty workspace at the end when you open a window on the last workspace, and removes extra empty workspaces when windows close.",
               "Son masaüstüne pencere açtığında otomatik olarak sona 1 boş masaüstü ekler; pencereler kapanınca sondaki fazla boş masaüstlerini temizler."),
        dynGroup);
    dynInfo->setWordWrap(true);
    dynForm->addRow(dynInfo);

    m_dynMinDesktops = new QSpinBox(dynGroup);
    m_dynMinDesktops->setRange(1, 6);
    dynForm->addRow(trText("Minimum workspaces:", "En az masaüstü sayısı:"), m_dynMinDesktops);

    m_dynMaxDesktops = new QSpinBox(dynGroup);
    m_dynMaxDesktops->setRange(2, 16);
    dynForm->addRow(trText("Maximum workspaces:", "En fazla masaüstü sayısı:"), m_dynMaxDesktops);

    layout->addWidget(dynGroup);

    // Spring Animations
    auto *springGroup = new QGroupBox(trText("Spring Window Animations (Hyprland Style)", "Yaylı (Spring) Pencere Animasyonları"), page);
    auto *springForm = new QFormLayout(springGroup);

    m_springDurationMs = new QSpinBox(springGroup);
    m_springDurationMs->setRange(120, 600);
    m_springDurationMs->setSingleStep(20);
    m_springDurationMs->setSuffix(QStringLiteral(" ms"));
    springForm->addRow(trText("Animation duration:", "Animasyon süresi:"), m_springDurationMs);

    m_springOvershoot = new QDoubleSpinBox(springGroup);
    m_springOvershoot->setRange(1.00, 1.12);
    m_springOvershoot->setSingleStep(0.01);
    m_springOvershoot->setDecimals(2);
    springForm->addRow(trText("Spring bounce factor:", "Yaylanma şiddeti:"), m_springOvershoot);

    layout->addWidget(springGroup);

    // Auto-Tiling
    auto *tileGroup = new QGroupBox(trText("Smart Auto-Tiling (Optional Module)", "Akıllı Pencere Döşeme (Opsiyonel Modül)"), page);
    auto *tileForm = new QFormLayout(tileGroup);

    auto *tileInfo = new QLabel(
        trText("Toggle on/off from the Profiles & Modules tab. Arranges normal windows on the current workspace with clean gaps.",
               "Profiller & Modüller sekmesinden istediğin zaman açıp kapatabilirsin. Aktif masaüstündeki pencereleri temiz kenar boşluklarıyla otomatik yerleştirir."),
        tileGroup);
    tileInfo->setWordWrap(true);
    tileForm->addRow(tileInfo);

    m_tilingLayout = new QComboBox(tileGroup);
    m_tilingLayout->addItem(trText("Master + Stack (COSMIC / Hyprland)", "Ana Pencere + Yığın (COSMIC / Hyprland)"), static_cast<int>(TilingLayoutMode::MasterStack));
    m_tilingLayout->addItem(trText("Horizontal Columns (Niri Strip)", "Yatay Sütun Şeridi (Niri Tarzı)"), static_cast<int>(TilingLayoutMode::HorizontalStrip));
    tileForm->addRow(trText("Layout style:", "Yerleşim düzeni:"), m_tilingLayout);

    m_tilingGap = new QSpinBox(tileGroup);
    m_tilingGap->setRange(0, 40);
    m_tilingGap->setSuffix(QStringLiteral(" px"));
    tileForm->addRow(trText("Window gap:", "Pencere boşluğu (gap):"), m_tilingGap);

    m_tilingMasterRatio = new QDoubleSpinBox(tileGroup);
    m_tilingMasterRatio->setRange(0.35, 0.75);
    m_tilingMasterRatio->setSingleStep(0.05);
    tileForm->addRow(trText("Master width ratio:", "Ana pencere genişlik oranı:"), m_tilingMasterRatio);

    m_tilingExcluded = new QLineEdit(tileGroup);
    tileForm->addRow(trText("Excluded window classes:", "Dışlanan uygulamalar:"), m_tilingExcluded);

    layout->addWidget(tileGroup);
    layout->addStretch();
    return page;
}

QWidget *ControlCenterWidget::buildPhysicsExtrasTab()
{
    auto *page = new QWidget();
    auto *layout = new QVBoxLayout(page);
    layout->setSpacing(12);

    auto *feelGroup = new QGroupBox(trText("Sensitivity, Axis Lock & Direction", "Hassasiyet, Eksen Kilidi ve Yön"), page);
    auto *feelForm = new QFormLayout(feelGroup);

    m_axisLock = new QCheckBox(
        trText("Smart axis lock (prevents diagonal jitter like GNOME)",
               "Akıllı eksen kilidi (GNOME gibi çapraz titremeyi engeller)"),
        feelGroup);
    feelForm->addRow(m_axisLock);

    m_axisLockThreshold = new QDoubleSpinBox(feelGroup);
    m_axisLockThreshold->setRange(2.0, 30.0);
    m_axisLockThreshold->setSingleStep(1.0);
    m_axisLockThreshold->setSuffix(QStringLiteral(" px"));
    feelForm->addRow(trText("Axis lock threshold:", "Eksen kilidi eşiği:"), m_axisLockThreshold);

    m_verticalSensitivity = new QDoubleSpinBox(feelGroup);
    m_verticalSensitivity->setRange(0.40, 3.00);
    m_verticalSensitivity->setSingleStep(0.05);
    m_verticalSensitivity->setSuffix(QStringLiteral("x"));
    feelForm->addRow(trText("Vertical 1:1 sensitivity:", "Dikey 1:1 hassasiyet:"), m_verticalSensitivity);

    m_horizontalSensitivity = new QDoubleSpinBox(feelGroup);
    m_horizontalSensitivity->setRange(0.40, 3.00);
    m_horizontalSensitivity->setSingleStep(0.05);
    m_horizontalSensitivity->setSuffix(QStringLiteral("x"));
    feelForm->addRow(trText("Horizontal 1:1 sensitivity:", "Yatay 1:1 hassasiyet:"), m_horizontalSensitivity);

    m_customSwipeThreshold = new QDoubleSpinBox(feelGroup);
    m_customSwipeThreshold->setRange(20.0, 200.0);
    m_customSwipeThreshold->setSingleStep(5.0);
    m_customSwipeThreshold->setSuffix(QStringLiteral(" px"));
    feelForm->addRow(trText("Custom swipe trigger distance:", "Özel kaydırma tetikleme mesafesi:"), m_customSwipeThreshold);

    m_pinchThreshold = new QDoubleSpinBox(feelGroup);
    m_pinchThreshold->setRange(0.08, 0.60);
    m_pinchThreshold->setSingleStep(0.02);
    feelForm->addRow(trText("Custom pinch trigger delta:", "Özel kıstırma tetikleme eşiği:"), m_pinchThreshold);

    m_sliderStepDistance = new QDoubleSpinBox(feelGroup);
    m_sliderStepDistance->setRange(10.0, 80.0);
    m_sliderStepDistance->setSingleStep(2.0);
    m_sliderStepDistance->setSuffix(QStringLiteral(" px"));
    feelForm->addRow(trText("Live slider step distance:", "Canlı sürgü (Ses/Alt+Tab) adım mesafesi:"), m_sliderStepDistance);

    m_invertVertical = new QCheckBox(trText("Invert vertical swipe direction", "Dikey kaydırma yönünü ters çevir"), feelGroup);
    feelForm->addRow(m_invertVertical);

    m_invertHorizontal = new QCheckBox(trText("Invert horizontal swipe direction", "Yatay kaydırma yönünü ters çevir"), feelGroup);
    feelForm->addRow(m_invertHorizontal);

    layout->addWidget(feelGroup);

    // Optional Separate Modules (Karousel Niri Script & Dolphin Quick Preview)
    auto *extrasGroup = new QGroupBox(trText("Separate Optional Companion Modules", "Ayrı Opsiyonel Ek Modüller (Bağımsız Kur / Aç / Kapat)"), page);
    auto *extrasLayout = new QVBoxLayout(extrasGroup);

    // Karousel (Niri Scrollable Tiling)
    auto *karouselBox = new QGroupBox(trText("Niri Scrollable Tiling (Karousel KWin Script)", "Niri Kaydırılabilir Pencere Şeridi (Karousel KWin Betiği)"), extrasGroup);
    auto *karouselLay = new QVBoxLayout(karouselBox);
    auto *karouselDesc = new QLabel(
        trText("Official community KWin script that brings Niri's infinite horizontal scrollable window strip to Plasma 6. Managed separately so you can enable/disable anytime without affecting touchpad gestures.",
               "Niri'nin yatay kaydırılabilir pencere şeridini Plasma 6'ya getiren KWin betiği. Touchpad eklentisinden bağımsızdır; istediğin zaman ayrı kurup açıp kapatabilirsin."),
        karouselBox);
    karouselDesc->setWordWrap(true);
    karouselLay->addWidget(karouselDesc);

    m_karouselStatus = new QLabel(karouselBox);
    karouselLay->addWidget(m_karouselStatus);

    auto *kBtns = new QHBoxLayout();
    m_karouselInstallBtn = new QPushButton(trText("Install", "Kur"), karouselBox);
    m_karouselEnableBtn = new QPushButton(trText("Enable", "Etkinleştir"), karouselBox);
    m_karouselDisableBtn = new QPushButton(trText("Disable", "Devre Dışı Bırak"), karouselBox);
    m_karouselRemoveBtn = new QPushButton(trText("Remove", "Kaldır"), karouselBox);
    kBtns->addWidget(m_karouselInstallBtn);
    kBtns->addWidget(m_karouselEnableBtn);
    kBtns->addWidget(m_karouselDisableBtn);
    kBtns->addWidget(m_karouselRemoveBtn);
    kBtns->addStretch();
    karouselLay->addLayout(kBtns);

    connect(m_karouselInstallBtn, &QPushButton::clicked, this, [this]() { runExtraCommand({QStringLiteral("ekler"), QStringLiteral("karousel"), QStringLiteral("kur")}); });
    connect(m_karouselEnableBtn, &QPushButton::clicked, this, [this]() { runExtraCommand({QStringLiteral("ekler"), QStringLiteral("karousel"), QStringLiteral("ac")}); });
    connect(m_karouselDisableBtn, &QPushButton::clicked, this, [this]() { runExtraCommand({QStringLiteral("ekler"), QStringLiteral("karousel"), QStringLiteral("kapat")}); });
    connect(m_karouselRemoveBtn, &QPushButton::clicked, this, [this]() { runExtraCommand({QStringLiteral("ekler"), QStringLiteral("karousel"), QStringLiteral("kaldir")}); });

    extrasLayout->addWidget(karouselBox);

    // Quick Look / Dolphin Rich Preview
    auto *qlBox = new QGroupBox(trText("Dolphin Rich File Preview (Quick Look Support)", "Dolphin Zengin Dosya Önizleme (Quick Look Desteği)"), extrasGroup);
    auto *qlLay = new QVBoxLayout(qlBox);
    auto *qlDesc = new QLabel(
        trText("Installs video/PDF/image previewers (ffmpegthumbs, kdegraphics-thumbnailers) and enables Dolphin's built-in Information Preview panel (toggle anytime with F11).",
               "Video, PDF ve görsel önizleyicilerini (ffmpegthumbs, kdegraphics-thumbnailers) kurar ve Dolphin'in anlık Bilgi/Önizleme panelini (F11) aktif eder."),
        qlBox);
    qlDesc->setWordWrap(true);
    qlLay->addWidget(qlDesc);

    m_quickLookStatus = new QLabel(qlBox);
    qlLay->addWidget(m_quickLookStatus);

    auto *qlBtns = new QHBoxLayout();
    m_quickLookInstallBtn = new QPushButton(trText("Install & Enable Previews", "Önizleme Desteğini Kur & Aç"), qlBox);
    qlBtns->addWidget(m_quickLookInstallBtn);
    qlBtns->addStretch();
    qlLay->addLayout(qlBtns);

    connect(m_quickLookInstallBtn, &QPushButton::clicked, this, [this]() { runExtraCommand({QStringLiteral("ekler"), QStringLiteral("onizleme"), QStringLiteral("kur")}); });

    extrasLayout->addWidget(qlBox);
    layout->addWidget(extrasGroup);
    layout->addStretch();
    return page;
}

void ControlCenterWidget::applyPreset(const QString &presetId)
{
    m_loading = true;
    m_activePreset = presetId;

    if (presetId == QStringLiteral("gnome")) {
        m_enableThreeFinger->setChecked(true);
        setComboValue(m_overviewSecondUp, static_cast<int>(GestureAction::NativeGrid1to1));
        setComboValue(m_threeFingerDown, static_cast<int>(GestureAction::ShowDesktop));
        setComboValue(m_singleDesktopHorizontal, 1);

        m_enableFourFinger->setChecked(true);
        setComboValue(m_fourFingerVertMode, 0);
        setComboValue(m_fourFingerUp, static_cast<int>(GestureAction::MaximizeWindow));
        setComboValue(m_fourFingerDown, static_cast<int>(GestureAction::RestoreOrMinimize));
        setComboValue(m_fourFingerHorizMode, 0);
        setComboValue(m_fourFingerLeft, static_cast<int>(GestureAction::QuickTileLeft));
        setComboValue(m_fourFingerRight, static_cast<int>(GestureAction::QuickTileRight));

        m_enableHold->setChecked(true);
        m_holdFingers->setValue(3);
        setComboValue(m_holdAction, static_cast<int>(GestureAction::AppLauncher));

        m_enablePinch->setChecked(true);
        setComboValue(m_pinchIn, static_cast<int>(GestureAction::NativeOverview1to1));
        setComboValue(m_pinchOut, static_cast<int>(GestureAction::ShowDesktop));

        m_enableDynamicWs->setChecked(true);
        m_enableSpring->setChecked(false);
    } else if (presetId == QStringLiteral("macos")) {
        m_enableThreeFinger->setChecked(true);
        setComboValue(m_overviewSecondUp, static_cast<int>(GestureAction::AppLauncher));
        setComboValue(m_threeFingerDown, static_cast<int>(GestureAction::WindowExpose));
        setComboValue(m_singleDesktopHorizontal, 2);

        m_enableFourFinger->setChecked(true);
        setComboValue(m_fourFingerVertMode, 1); // Live Volume Slider
        setComboValue(m_fourFingerHorizMode, 1); // Live Alt+Tab

        m_enableHold->setChecked(true);
        m_holdFingers->setValue(3);
        setComboValue(m_holdAction, static_cast<int>(GestureAction::KRunner));

        m_enablePinch->setChecked(true);
        setComboValue(m_pinchIn, static_cast<int>(GestureAction::NativeOverview1to1));
        setComboValue(m_pinchOut, static_cast<int>(GestureAction::ShowDesktop));

        m_enableAppRules->setChecked(true);
        m_appRuleFingers->setValue(4);
        setComboValue(m_appRuleMode, static_cast<int>(AppRuleMode::SwitchTabs));

        m_enableDynamicWs->setChecked(false);
        m_enableSpring->setChecked(true);
    } else if (presetId == QStringLiteral("win11")) {
        m_enableThreeFinger->setChecked(true);
        setComboValue(m_overviewSecondUp, static_cast<int>(GestureAction::NativeGrid1to1));
        setComboValue(m_threeFingerDown, static_cast<int>(GestureAction::ShowDesktop));
        setComboValue(m_singleDesktopHorizontal, 2); // Live Alt+Tab

        m_enableFourFinger->setChecked(true);
        setComboValue(m_fourFingerVertMode, 0);
        setComboValue(m_fourFingerUp, static_cast<int>(GestureAction::MaximizeWindow));
        setComboValue(m_fourFingerDown, static_cast<int>(GestureAction::RestoreOrMinimize));
        setComboValue(m_fourFingerHorizMode, 1); // Live Alt+Tab

        m_enableHold->setChecked(true);
        m_holdFingers->setValue(3);
        setComboValue(m_holdAction, static_cast<int>(GestureAction::KRunner));

        m_enablePinch->setChecked(false);
        m_enableDynamicWs->setChecked(false);
        m_enableSpring->setChecked(false);
    } else if (presetId == QStringLiteral("power")) {
        m_enableThreeFinger->setChecked(true);
        setComboValue(m_overviewSecondUp, static_cast<int>(GestureAction::AppLauncher));
        setComboValue(m_threeFingerDown, static_cast<int>(GestureAction::ShowDesktop));
        setComboValue(m_singleDesktopHorizontal, 2);

        m_enableFourFinger->setChecked(true);
        setComboValue(m_fourFingerVertMode, 1); // Live Volume Slider
        setComboValue(m_fourFingerHorizMode, 1); // Live Alt+Tab

        m_enableHold->setChecked(true);
        m_holdFingers->setValue(3);
        setComboValue(m_holdAction, static_cast<int>(GestureAction::KRunner));

        m_enablePinch->setChecked(true);
        setComboValue(m_pinchIn, static_cast<int>(GestureAction::NativeOverview1to1));
        setComboValue(m_pinchOut, static_cast<int>(GestureAction::ShowDesktop));

        m_enableAppRules->setChecked(true);
        m_appRuleFingers->setValue(4);
        setComboValue(m_appRuleMode, static_cast<int>(AppRuleMode::SwitchTabs));

        m_enableDynamicWs->setChecked(true);
        m_enableSpring->setChecked(true);
    }

    m_presetStatusLabel->setText(trText("Selected profile: ", "Seçili profil: ") + presetId.toUpper() + trText(" (click Apply/Save to activate)", " (etkinleştirmek için Uygula/Tamam'a tıkla)"));
    updateEnabledStates();
    m_loading = false;
    emitChanged();
}

void ControlCenterWidget::updateEnabledStates()
{
    const bool three = m_enableThreeFinger->isChecked();
    m_overviewSecondUp->setEnabled(three);
    m_threeFingerDown->setEnabled(three);
    m_singleDesktopHorizontal->setEnabled(three);

    const bool four = m_enableFourFinger->isChecked();
    m_fourFingerVertMode->setEnabled(four);
    m_fourFingerHorizMode->setEnabled(four);
    const bool fourVertCustom = four && (comboValue(m_fourFingerVertMode) == 0);
    m_fourFingerUp->setEnabled(fourVertCustom);
    m_fourFingerDown->setEnabled(fourVertCustom);
    const bool fourHorizCustom = four && (comboValue(m_fourFingerHorizMode) == 0);
    m_fourFingerLeft->setEnabled(fourHorizCustom);
    m_fourFingerRight->setEnabled(fourHorizCustom);

    const bool hold = m_enableHold->isChecked();
    m_holdFingers->setEnabled(hold);
    m_holdDurationMs->setEnabled(hold);
    m_holdAction->setEnabled(hold);

    const bool pinch = m_enablePinch->isChecked();
    m_pinchIn->setEnabled(pinch);
    m_pinchOut->setEnabled(pinch);

    const bool appRules = m_enableAppRules->isChecked();
    m_appRuleFingers->setEnabled(appRules);
    m_appRuleMode->setEnabled(appRules);
    m_appRuleClasses->setEnabled(appRules);

    const bool dyn = m_enableDynamicWs->isChecked();
    m_dynMinDesktops->setEnabled(dyn);
    m_dynMaxDesktops->setEnabled(dyn);

    const bool spring = m_enableSpring->isChecked();
    m_springDurationMs->setEnabled(spring);
    m_springOvershoot->setEnabled(spring);

    const bool tile = m_enableTiling->isChecked();
    m_tilingLayout->setEnabled(tile);
    m_tilingGap->setEnabled(tile);
    m_tilingMasterRatio->setEnabled(tile && comboValue(m_tilingLayout) == static_cast<int>(TilingLayoutMode::MasterStack));
    m_tilingExcluded->setEnabled(tile);

    m_axisLockThreshold->setEnabled(m_axisLock->isChecked());
}

void ControlCenterWidget::refreshExtrasStatus()
{
    const QString cli = findCliBinary();
    if (cli.isEmpty()) {
        m_karouselStatus->setText(trText("Status: CLI not installed yet", "Durum: CLI henüz kurulmamış"));
        m_quickLookStatus->setText(trText("Status: CLI not installed yet", "Durum: CLI henüz kurulmamış"));
        return;
    }

    auto query = [&](const QStringList &args) -> QString {
        QProcess p;
        p.start(cli, args);
        if (p.waitForFinished(3000)) {
            return QString::fromUtf8(p.readAllStandardOutput()).trimmed();
        }
        return trText("Unknown", "Bilinmiyor");
    };

    const QString kStatus = query({QStringLiteral("ekler"), QStringLiteral("karousel"), QStringLiteral("durum")});
    m_karouselStatus->setText(trText("Status: ", "Durum: ") + (kStatus.isEmpty() ? trText("Not installed", "Kurulu değil") : kStatus));

    const QString qStatus = query({QStringLiteral("ekler"), QStringLiteral("onizleme"), QStringLiteral("durum")});
    m_quickLookStatus->setText(trText("Status: ", "Durum: ") + (qStatus.isEmpty() ? trText("Not checked", "Kontrol edilmedi") : qStatus));
}

void ControlCenterWidget::runExtraCommand(const QStringList &args)
{
    const QString cli = findCliBinary();
    if (cli.isEmpty()) {
        return;
    }
    auto *proc = new QProcess(this);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this, proc]() {
        proc->deleteLater();
        refreshExtrasStatus();
    });
    m_karouselStatus->setText(trText("Working...", "İşlem yapılıyor..."));
    proc->start(cli, args);
}

void ControlCenterWidget::emitChanged()
{
    if (!m_loading) {
        Q_EMIT changed();
    }
}

void ControlCenterWidget::load()
{
    m_loading = true;
    GnomeGesturesConfig::self()->read();

    m_activePreset = GnomeGesturesConfig::activePreset();
    m_presetStatusLabel->setText(trText("Active profile: ", "Aktif profil: ") + m_activePreset.toUpper());

    m_enableThreeFinger->setChecked(GnomeGesturesConfig::enableThreeFingerFlow());
    setComboValue(m_overviewSecondUp, GnomeGesturesConfig::overviewSecondUpAction());
    setComboValue(m_threeFingerDown, GnomeGesturesConfig::threeFingerDownAction());
    setComboValue(m_singleDesktopHorizontal, GnomeGesturesConfig::singleDesktopHorizontalMode());

    m_enableFourFinger->setChecked(GnomeGesturesConfig::enableFourFingerGestures());
    setComboValue(m_fourFingerVertMode, GnomeGesturesConfig::fourFingerVerticalMode());
    setComboValue(m_fourFingerUp, GnomeGesturesConfig::fourFingerUpAction());
    setComboValue(m_fourFingerDown, GnomeGesturesConfig::fourFingerDownAction());
    setComboValue(m_fourFingerHorizMode, GnomeGesturesConfig::fourFingerHorizontalMode());
    setComboValue(m_fourFingerLeft, GnomeGesturesConfig::fourFingerLeftAction());
    setComboValue(m_fourFingerRight, GnomeGesturesConfig::fourFingerRightAction());

    m_enableHold->setChecked(GnomeGesturesConfig::enableHoldGesture());
    m_holdFingers->setValue(GnomeGesturesConfig::holdFingers());
    m_holdDurationMs->setValue(GnomeGesturesConfig::holdDurationMs());
    setComboValue(m_holdAction, GnomeGesturesConfig::holdAction());

    m_enablePinch->setChecked(GnomeGesturesConfig::enablePinchGestures());
    setComboValue(m_pinchIn, GnomeGesturesConfig::threeFingerPinchInAction());
    setComboValue(m_pinchOut, GnomeGesturesConfig::threeFingerPinchOutAction());

    m_enableAppRules->setChecked(GnomeGesturesConfig::enableAppRules());
    m_appRuleFingers->setValue(GnomeGesturesConfig::appRuleFingers());
    setComboValue(m_appRuleMode, GnomeGesturesConfig::appRuleHorizontalMode());
    m_appRuleClasses->setText(GnomeGesturesConfig::appRuleClasses());

    m_enableDynamicWs->setChecked(GnomeGesturesConfig::enableDynamicWorkspaces());
    m_dynMinDesktops->setValue(GnomeGesturesConfig::dynamicMinDesktops());
    m_dynMaxDesktops->setValue(GnomeGesturesConfig::dynamicMaxDesktops());

    m_enableSpring->setChecked(GnomeGesturesConfig::enableSpringAnimations());
    m_springDurationMs->setValue(GnomeGesturesConfig::springDurationMs());
    m_springOvershoot->setValue(GnomeGesturesConfig::springOvershoot());

    m_enableTiling->setChecked(GnomeGesturesConfig::enableAutoTiling());
    setComboValue(m_tilingLayout, GnomeGesturesConfig::tilingLayout());
    m_tilingGap->setValue(GnomeGesturesConfig::tilingGap());
    m_tilingMasterRatio->setValue(GnomeGesturesConfig::tilingMasterRatio());
    m_tilingExcluded->setText(GnomeGesturesConfig::tilingExcludedClasses());

    m_axisLock->setChecked(GnomeGesturesConfig::axisLockEnabled());
    m_axisLockThreshold->setValue(GnomeGesturesConfig::axisLockThreshold());
    m_verticalSensitivity->setValue(GnomeGesturesConfig::verticalSensitivity());
    m_horizontalSensitivity->setValue(GnomeGesturesConfig::horizontalSensitivity());
    m_customSwipeThreshold->setValue(GnomeGesturesConfig::customSwipeThreshold());
    m_pinchThreshold->setValue(GnomeGesturesConfig::pinchThreshold());
    m_sliderStepDistance->setValue(GnomeGesturesConfig::sliderStepDistance());
    m_invertVertical->setChecked(GnomeGesturesConfig::invertVertical());
    m_invertHorizontal->setChecked(GnomeGesturesConfig::invertHorizontal());

    updateEnabledStates();
    m_loading = false;
}

void ControlCenterWidget::save()
{
    GnomeGesturesConfig::setActivePreset(m_activePreset);

    GnomeGesturesConfig::setEnableThreeFingerFlow(m_enableThreeFinger->isChecked());
    GnomeGesturesConfig::setOverviewSecondUpAction(comboValue(m_overviewSecondUp));
    GnomeGesturesConfig::setThreeFingerDownAction(comboValue(m_threeFingerDown));
    GnomeGesturesConfig::setSingleDesktopHorizontalMode(comboValue(m_singleDesktopHorizontal));

    GnomeGesturesConfig::setEnableFourFingerGestures(m_enableFourFinger->isChecked());
    GnomeGesturesConfig::setFourFingerVerticalMode(comboValue(m_fourFingerVertMode));
    GnomeGesturesConfig::setFourFingerUpAction(comboValue(m_fourFingerUp));
    GnomeGesturesConfig::setFourFingerDownAction(comboValue(m_fourFingerDown));
    GnomeGesturesConfig::setFourFingerHorizontalMode(comboValue(m_fourFingerHorizMode));
    GnomeGesturesConfig::setFourFingerLeftAction(comboValue(m_fourFingerLeft));
    GnomeGesturesConfig::setFourFingerRightAction(comboValue(m_fourFingerRight));

    GnomeGesturesConfig::setEnableHoldGesture(m_enableHold->isChecked());
    GnomeGesturesConfig::setHoldFingers(m_holdFingers->value());
    GnomeGesturesConfig::setHoldDurationMs(m_holdDurationMs->value());
    GnomeGesturesConfig::setHoldAction(comboValue(m_holdAction));

    GnomeGesturesConfig::setEnablePinchGestures(m_enablePinch->isChecked());
    GnomeGesturesConfig::setThreeFingerPinchInAction(comboValue(m_pinchIn));
    GnomeGesturesConfig::setThreeFingerPinchOutAction(comboValue(m_pinchOut));

    GnomeGesturesConfig::setEnableAppRules(m_enableAppRules->isChecked());
    GnomeGesturesConfig::setAppRuleFingers(m_appRuleFingers->value());
    GnomeGesturesConfig::setAppRuleHorizontalMode(comboValue(m_appRuleMode));
    GnomeGesturesConfig::setAppRuleClasses(m_appRuleClasses->text());

    GnomeGesturesConfig::setEnableDynamicWorkspaces(m_enableDynamicWs->isChecked());
    GnomeGesturesConfig::setDynamicMinDesktops(m_dynMinDesktops->value());
    GnomeGesturesConfig::setDynamicMaxDesktops(m_dynMaxDesktops->value());

    GnomeGesturesConfig::setEnableSpringAnimations(m_enableSpring->isChecked());
    GnomeGesturesConfig::setSpringDurationMs(m_springDurationMs->value());
    GnomeGesturesConfig::setSpringOvershoot(m_springOvershoot->value());

    GnomeGesturesConfig::setEnableAutoTiling(m_enableTiling->isChecked());
    GnomeGesturesConfig::setTilingLayout(comboValue(m_tilingLayout));
    GnomeGesturesConfig::setTilingGap(m_tilingGap->value());
    GnomeGesturesConfig::setTilingMasterRatio(m_tilingMasterRatio->value());
    GnomeGesturesConfig::setTilingExcludedClasses(m_tilingExcluded->text());

    GnomeGesturesConfig::setAxisLockEnabled(m_axisLock->isChecked());
    GnomeGesturesConfig::setAxisLockThreshold(m_axisLockThreshold->value());
    GnomeGesturesConfig::setVerticalSensitivity(m_verticalSensitivity->value());
    GnomeGesturesConfig::setHorizontalSensitivity(m_horizontalSensitivity->value());
    GnomeGesturesConfig::setCustomSwipeThreshold(m_customSwipeThreshold->value());
    GnomeGesturesConfig::setPinchThreshold(m_pinchThreshold->value());
    GnomeGesturesConfig::setSliderStepDistance(m_sliderStepDistance->value());
    GnomeGesturesConfig::setInvertVertical(m_invertVertical->isChecked());
    GnomeGesturesConfig::setInvertHorizontal(m_invertHorizontal->isChecked());

    GnomeGesturesConfig::self()->save();

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.KWin"),
        QStringLiteral("/Effects"),
        QStringLiteral("org.kde.kwin.Effects"),
        QStringLiteral("reconfigureEffect"));
    msg << QStringLiteral("gnome_gestures");
    QDBusConnection::sessionBus().asyncCall(msg);
}

void ControlCenterWidget::defaults()
{
    m_loading = true;
    GnomeGesturesConfig::self()->setDefaults();
    m_loading = false;
    load();
    emitChanged();
}

} // namespace KWin
