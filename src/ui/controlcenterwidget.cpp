/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "controlcenterwidget.h"
#include "../gestureactions.h"
#include "gnomegesturesconfig.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QCheckBox>
#include <QComboBox>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusReply>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPlainTextEdit>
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
    refreshDiagnostics();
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
    combo->addItem(trText("Center Window", "Pencereyi Ortala"), static_cast<int>(GestureAction::CenterWindow));
    combo->addItem(trText("Toggle Fullscreen", "Tam Ekran Aç/Kapat"), static_cast<int>(GestureAction::FullscreenWindow));
    combo->addItem(trText("Quick Tile Left", "Pencereyi Sola Yasla"), static_cast<int>(GestureAction::QuickTileLeft));
    combo->addItem(trText("Quick Tile Right", "Pencereyi Sağa Yasla"), static_cast<int>(GestureAction::QuickTileRight));
    combo->addItem(trText("Quick Tile Top", "Pencereyi Üste Yasla"), static_cast<int>(GestureAction::QuickTileTop));
    combo->addItem(trText("Quick Tile Bottom", "Pencereyi Alta Yasla"), static_cast<int>(GestureAction::QuickTileBottom));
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
    combo->addItem(trText("Media Play / Pause", "Medya Oynat / Duraklat"), static_cast<int>(GestureAction::MediaPlayPause));
    combo->addItem(trText("Media Next Track", "Sonraki Parça"), static_cast<int>(GestureAction::MediaNext));
    combo->addItem(trText("Media Previous Track", "Önceki Parça"), static_cast<int>(GestureAction::MediaPrev));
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
    root->setSpacing(6);

    m_conflictBanner = new QLabel(this);
    m_conflictBanner->setWordWrap(true);
    m_conflictBanner->setStyleSheet(QStringLiteral(
        "QLabel { background-color: rgba(235, 168, 35, 0.18); border: 1px solid rgba(235, 168, 35, 0.65); "
        "border-radius: 6px; padding: 6px 10px; }"));
    m_conflictBanner->setVisible(false);
    root->addWidget(m_conflictBanner);

    auto *tabs = new QTabWidget(this);
    tabs->addTab(wrapInScroll(buildProfilesTab()), trText("Profiles & Modules", "Profiller & Modüller"));
    tabs->addTab(wrapInScroll(buildTouchpadTab()), trText("Touchpad Gestures", "Dokunmatik Yüzey"));
    tabs->addTab(wrapInScroll(buildAppRulesTab()), trText("App Rules", "Uygulama Kuralları"));
    tabs->addTab(wrapInScroll(buildDesktopVisualTab()), trText("Desktop & Visuals", "Masaüstü & Görsel"));
    tabs->addTab(wrapInScroll(buildPhysicsExtrasTab()), trText("Physics & Diagnostics", "Fizik & Tanılama"));

    root->addWidget(tabs, 1);

    auto connectCheck = [this](QCheckBox *cb) {
        connect(cb, &QCheckBox::toggled, this, [this]() {
            onManualControlEdited();
        });
    };
    auto connectCombo = [this](QComboBox *cb) {
        connect(cb, &QComboBox::currentIndexChanged, this, [this]() {
            onManualControlEdited();
        });
    };
    auto connectSpin = [this](QSpinBox *sb) {
        connect(sb, QOverload<int>::of(&QSpinBox::valueChanged), this, [this]() {
            onManualControlEdited();
        });
    };
    auto connectDoubleSpin = [this](QDoubleSpinBox *sb) {
        connect(sb, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this]() {
            onManualControlEdited();
        });
    };
    auto connectEdit = [this](QLineEdit *le) {
        connect(le, &QLineEdit::textEdited, this, [this]() {
            onManualControlEdited();
        });
    };

    connectCheck(m_enableThreeFinger);
    connectCheck(m_enableFourFinger);
    connectCheck(m_enableHold);
    connectCheck(m_enablePinch);
    connectCheck(m_enableAppRules);
    connectCheck(m_enableDynamicWs);
    connectCheck(m_enableSpring);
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

    connectSpin(m_holdFingers);
    connectSpin(m_holdDurationMs);
    connectSpin(m_appRuleFingers);
    connectSpin(m_dynMinDesktops);
    connectSpin(m_dynMaxDesktops);
    connectSpin(m_springDurationMs);

    connectDoubleSpin(m_springOvershoot);
    connectDoubleSpin(m_axisLockThreshold);
    connectDoubleSpin(m_verticalSensitivity);
    connectDoubleSpin(m_horizontalSensitivity);
    connectDoubleSpin(m_customSwipeThreshold);
    connectDoubleSpin(m_pinchThreshold);
    connectDoubleSpin(m_sliderStepDistance);

    connectEdit(m_appRuleClasses);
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
                 trText("Power User (Volume + Brightness)", "Güç Kullanıcısı (Ses + Parlaklık)"),
                 trText("GNOME 1:1 + Dynamic Workspaces + Spring Animations + 4-finger Live Volume & Brightness + Pinch",
                        "GNOME 1:1 + Dinamik Çalışma Alanları + Yaylı Animasyonlar + 4 parmak Canlı Ses (dikey) & Parlaklık (yatay) + Kıstırma"),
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
        trText("GNOME Dynamic Workspaces (Auto-add/remove empty desktops)",
               "GNOME Dinamik Çalışma Alanları (Otomatik boş masaüstü ekle/temizle)"),
        modGroup);
    m_enableSpring = new QCheckBox(
        trText("Hyprland-Style Spring Window Animations (Elastic pop-in physics)",
               "Yaylı (Spring) Pencere Animasyonları (Açılışta hafif elastik fizik)"),
        modGroup);

    modLayout->addWidget(m_enableThreeFinger);
    modLayout->addWidget(m_enableFourFinger);
    modLayout->addWidget(m_enableHold);
    modLayout->addWidget(m_enablePinch);
    modLayout->addWidget(m_enableAppRules);
    modLayout->addWidget(m_enableDynamicWs);
    modLayout->addWidget(m_enableSpring);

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
        trText("When one of the apps below is focused (non-fullscreen), horizontal swiping with the selected finger count switches tabs or navigates back/forward instead of the global action.",
               "Aşağıdaki uygulamalardan biri odaklıyken (tam ekran dışındayken) seçtiğin parmak sayısıyla sağa/sola kaydırmak genel aksiyon yerine sekme değiştirir veya geri/ileri gider."),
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
        onManualControlEdited();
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
        trText("Automatically keeps 1 empty workspace at the end and cleans up empty intermediate workspaces (deferred safely while Overview/Grid is open).",
               "Sonda her zaman 1 boş masaüstü tutar ve boşalan ara masaüstlerini otomatik temizler (Genel Bakış/Izgara açıkken sıçrama olmaması için kapanana kadar bekler)."),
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
        trText("Smart axis lock + diagonal dominance guard (prevents cross-axis jitter)",
               "Akıllı eksen kilidi ve çapraz koruma (yatay/dikey karışmasını engeller)"),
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

    // Live KWin Runtime Diagnostics
    auto *diagGroup = new QGroupBox(trText("Live KWin Plugin Diagnostics", "Canlı KWin Eklenti Durumu ve Son Hareketler"), page);
    auto *diagLay = new QVBoxLayout(diagGroup);
    m_diagnosticsView = new QPlainTextEdit(diagGroup);
    m_diagnosticsView->setReadOnly(true);
    m_diagnosticsView->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_diagnosticsView->setMaximumHeight(135);
    diagLay->addWidget(m_diagnosticsView);

    auto *diagBtns = new QHBoxLayout();
    m_refreshDiagBtn = new QPushButton(trText("Refresh Live State", "Canlı Durumu Yenile"), diagGroup);
    connect(m_refreshDiagBtn, &QPushButton::clicked, this, &ControlCenterWidget::refreshDiagnostics);
    diagBtns->addWidget(m_refreshDiagBtn);
    diagBtns->addStretch();
    diagLay->addLayout(diagBtns);
    layout->addWidget(diagGroup);

    // Optional Separate Modules
    auto *extrasGroup = new QGroupBox(trText("Separate Optional Companion Modules", "Ayrı Opsiyonel Ek Modüller (Bağımsız Kur / Aç / Kapat)"), page);
    auto *extrasLayout = new QVBoxLayout(extrasGroup);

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

    connect(m_karouselInstallBtn, &QPushButton::clicked, this, [this]() { runExtraCommand({QStringLiteral("ekler"), QStringLiteral("karousel"), QStringLiteral("kur")}, false); });
    connect(m_karouselEnableBtn, &QPushButton::clicked, this, [this]() { runExtraCommand({QStringLiteral("ekler"), QStringLiteral("karousel"), QStringLiteral("ac")}, false); });
    connect(m_karouselDisableBtn, &QPushButton::clicked, this, [this]() { runExtraCommand({QStringLiteral("ekler"), QStringLiteral("karousel"), QStringLiteral("kapat")}, false); });
    connect(m_karouselRemoveBtn, &QPushButton::clicked, this, [this]() { runExtraCommand({QStringLiteral("ekler"), QStringLiteral("karousel"), QStringLiteral("kaldir")}, false); });

    extrasLayout->addWidget(karouselBox);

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
    qlBtns->addWidget(qlBtns ? m_quickLookInstallBtn : m_quickLookInstallBtn);
    qlBtns->addStretch();
    qlLay->addLayout(qlBtns);

    connect(m_quickLookInstallBtn, &QPushButton::clicked, this, [this]() { runExtraCommand({QStringLiteral("ekler"), QStringLiteral("onizleme"), QStringLiteral("kur")}, true); });

    extrasLayout->addWidget(qlBox);
    layout->addWidget(extrasGroup);
    layout->addStretch();
    return page;
}

void ControlCenterWidget::onManualControlEdited()
{
    if (m_loading) {
        return;
    }
    if (m_activePreset != QStringLiteral("custom")) {
        m_activePreset = QStringLiteral("custom");
        m_presetStatusLabel->setText(trText("Active profile: CUSTOM (modified)", "Aktif profil: ÖZEL (kişiselleştirildi)"));
    }
    updateEnabledStates();
    updateConflictWarnings();
    emitChanged();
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

        m_enableHold->setChecked(false);
        m_holdFingers->setValue(3);
        m_holdDurationMs->setValue(420);
        setComboValue(m_holdAction, static_cast<int>(GestureAction::AppLauncher));

        m_enablePinch->setChecked(true);
        setComboValue(m_pinchIn, static_cast<int>(GestureAction::NativeOverview1to1));
        setComboValue(m_pinchOut, static_cast<int>(GestureAction::ShowDesktop));

        m_enableAppRules->setChecked(false);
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
        m_holdDurationMs->setValue(420);
        setComboValue(m_holdAction, static_cast<int>(GestureAction::KRunner));

        m_enablePinch->setChecked(true);
        setComboValue(m_pinchIn, static_cast<int>(GestureAction::NativeOverview1to1));
        setComboValue(m_pinchOut, static_cast<int>(GestureAction::ShowDesktop));

        m_enableAppRules->setChecked(false);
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

        m_enableHold->setChecked(false);
        m_enablePinch->setChecked(false);
        m_enableAppRules->setChecked(false);
        m_enableDynamicWs->setChecked(false);
        m_enableSpring->setChecked(false);
    } else if (presetId == QStringLiteral("power")) {
        m_enableThreeFinger->setChecked(true);
        setComboValue(m_overviewSecondUp, static_cast<int>(GestureAction::AppLauncher));
        setComboValue(m_threeFingerDown, static_cast<int>(GestureAction::ShowDesktop));
        setComboValue(m_singleDesktopHorizontal, 2);

        m_enableFourFinger->setChecked(true);
        setComboValue(m_fourFingerVertMode, 1); // Live Volume Slider
        setComboValue(m_fourFingerHorizMode, 3); // Live Brightness Slider

        m_enableHold->setChecked(true);
        m_holdFingers->setValue(3);
        m_holdDurationMs->setValue(420);
        setComboValue(m_holdAction, static_cast<int>(GestureAction::KRunner));

        m_enablePinch->setChecked(true);
        setComboValue(m_pinchIn, static_cast<int>(GestureAction::NativeOverview1to1));
        setComboValue(m_pinchOut, static_cast<int>(GestureAction::ShowDesktop));

        m_enableAppRules->setChecked(false);
        m_enableDynamicWs->setChecked(true);
        m_enableSpring->setChecked(true);
    }

    m_presetStatusLabel->setText(trText("Selected profile: ", "Seçili profil: ") + presetId.toUpper() + trText(" (click Apply/OK to activate)", " (etkinleştirmek için Uygula/Tamam'a tıkla)"));
    updateEnabledStates();
    updateConflictWarnings();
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

    m_axisLockThreshold->setEnabled(m_axisLock->isChecked());
}

void ControlCenterWidget::updateConflictWarnings()
{
    QStringList warnings;

    if (m_enableAppRules->isChecked()
        && comboValue(m_appRuleMode) != static_cast<int>(AppRuleMode::Disabled)
        && m_appRuleFingers->value() == 3
        && m_enableThreeFinger->isChecked()) {
        warnings << trText(
            "3-Finger App Rules override 3-finger horizontal desktop switching when a browser/editor is focused. Using 4 fingers for App Rules avoids this.",
            "Uygulama kuralı 3 parmağa ayarlı: tarayıcı/editör odaklıyken 3 parmak yatay masaüstü geçişi yerine sekme değiştirilir (çakışmaması için 4 parmak önerilir).");
    }

    if (m_enableAppRules->isChecked()
        && comboValue(m_appRuleMode) != static_cast<int>(AppRuleMode::Disabled)
        && m_appRuleFingers->value() == 4
        && m_enableFourFinger->isChecked()
        && comboValue(m_fourFingerHorizMode) != 0) {
        warnings << trText(
            "4-Finger Horizontal Live Mode takes priority over 4-Finger App Rules. Set 4-finger horizontal mode to 'Custom' if you want per-app tab rules.",
            "4 parmak yatay canlı modu (Alt+Tab/Ses/Parlaklık) açıkken 4 parmak Uygulama Kurallarının önüne geçer.");
    }

    if (m_enableHold->isChecked() && m_holdDurationMs->value() < 300) {
        warnings << trText(
            "Hold duration below 300 ms may trigger quickly when resting fingers briefly (380–450 ms is recommended).",
            "300 ms altındaki Basılı Tutma süresi parmakları kısa dinlendirirken erken tetiklenebilir (380–450 ms önerilir).");
    }

    if (m_karouselActive && m_enableFourFinger->isChecked() && comboValue(m_fourFingerHorizMode) == 0) {
        const int leftAct = comboValue(m_fourFingerLeft);
        const int rightAct = comboValue(m_fourFingerRight);
        if (leftAct == static_cast<int>(GestureAction::QuickTileLeft)
            || rightAct == static_cast<int>(GestureAction::QuickTileRight)) {
            warnings << trText(
                "Karousel scrollable tiling is active: Quick Tile Left/Right on 4-finger swipe may fight Karousel's column management.",
                "Karousel kaydırılabilir şerit betiği aktif: 4 parmak Sola/Sağa Yasla aksiyonu Karousel sütun düzeniyle çakışabilir.");
        }
    }

    if (warnings.isEmpty()) {
        m_conflictBanner->setVisible(false);
    } else {
        m_conflictBanner->setText(QStringLiteral("⚠️ ") + warnings.join(QStringLiteral("\n⚠️ ")));
        m_conflictBanner->setVisible(true);
    }
}

void ControlCenterWidget::refreshDiagnostics()
{
    if (!m_diagnosticsView) {
        return;
    }

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.KWin"),
        QStringLiteral("/Effects"),
        QStringLiteral("org.kde.kwin.Effects"),
        QStringLiteral("debug"));
    msg << QStringLiteral("gnome_gestures") << QString();

    QDBusReply<QString> reply = QDBusConnection::sessionBus().call(msg, QDBus::Block, 1200);
    if (reply.isValid() && !reply.value().trimmed().isEmpty()) {
        QString text = reply.value().trimmed();
        if (!text.contains(QStringLiteral("v2.4"))) {
            text.prepend(trText(
                "[NOTE] An older gnome_gestures.so is still in KWin memory. Log out and back in once to load v2.4.\n\n",
                "[NOT] KWin belleğinde hâlâ önceki .so sürümü çalışıyor. v2.4 düzeltmelerinin devreye girmesi için bir kez oturumu kapatıp açın.\n\n"));
        }
        m_diagnosticsView->setPlainText(text);
    } else {
        m_diagnosticsView->setPlainText(trText(
            "gnome_gestures effect is not currently loaded in KWin (or session restart needed).",
            "gnome_gestures eklentisi şu an KWin içinde yüklü değil (veya oturumu kapatıp açmanız gerekiyor)."));
    }
}

void ControlCenterWidget::refreshExtrasStatus()
{
    auto kwinCfg = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
    m_karouselActive = kwinCfg->group(QStringLiteral("Plugins")).readEntry(QStringLiteral("karouselEnabled"), false);
    updateConflictWarnings();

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

void ControlCenterWidget::runExtraCommand(const QStringList &args, bool isQuickLook)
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
    if (isQuickLook) {
        m_quickLookStatus->setText(trText("Working...", "İşlem yapılıyor..."));
    } else {
        m_karouselStatus->setText(trText("Working...", "İşlem yapılıyor..."));
    }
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
    auto *cfg = GnomeGesturesConfig::self();
    if (cfg->sharedConfig()) {
        cfg->sharedConfig()->reparseConfiguration();
    }
    cfg->load();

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

    m_loadedSpringState = GnomeGesturesConfig::enableSpringAnimations();
    m_enableSpring->setChecked(m_loadedSpringState);
    m_springDurationMs->setValue(GnomeGesturesConfig::springDurationMs());
    m_springOvershoot->setValue(GnomeGesturesConfig::springOvershoot());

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
    updateConflictWarnings();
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

    const bool springOn = m_enableSpring->isChecked();
    GnomeGesturesConfig::setEnableSpringAnimations(springOn);
    GnomeGesturesConfig::setSpringDurationMs(m_springDurationMs->value());
    GnomeGesturesConfig::setSpringOvershoot(m_springOvershoot->value());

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

    // Only touch KWin's built-in 'scale' effect when SpringAnimations is turned on or explicitly toggled off
    if (springOn || m_loadedSpringState != springOn) {
        auto kwinCfg = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
        KConfigGroup pluginsGrp = kwinCfg->group(QStringLiteral("Plugins"));
        pluginsGrp.writeEntry(QStringLiteral("scaleEnabled"), !springOn);
        kwinCfg->sync();

        QDBusMessage toggleScale = QDBusMessage::createMethodCall(
            QStringLiteral("org.kde.KWin"),
            QStringLiteral("/Effects"),
            QStringLiteral("org.kde.kwin.Effects"),
            springOn ? QStringLiteral("unloadEffect") : QStringLiteral("loadEffect"));
        toggleScale << QStringLiteral("scale");
        QDBusConnection::sessionBus().asyncCall(toggleScale);
        m_loadedSpringState = springOn;
    }

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.KWin"),
        QStringLiteral("/Effects"),
        QStringLiteral("org.kde.kwin.Effects"),
        QStringLiteral("reconfigureEffect"));
    msg << QStringLiteral("gnome_gestures");
    QDBusConnection::sessionBus().asyncCall(msg);

    refreshDiagnostics();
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
