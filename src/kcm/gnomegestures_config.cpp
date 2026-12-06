/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "gnomegestures_config.h"
#include "gestureactions.h"
#include "gnomegesturesconfig.h"

#include <KLocalizedString>
#include <KPluginFactory>

#include <QCheckBox>
#include <QComboBox>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLocale>
#include <QScrollArea>
#include <QVBoxLayout>

namespace KWin
{

K_PLUGIN_CLASS(GnomeGesturesEffectConfig)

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

} // namespace

GnomeGesturesEffectConfig::GnomeGesturesEffectConfig(QObject *parent, const KPluginMetaData &data)
    : KCModule(parent, data)
{
    buildUi();
    load();
}

void GnomeGesturesEffectConfig::populateActionCombo(QComboBox *combo, bool includeNative1to1)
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
    combo->addItem(trText("Maximize Window", "Pencereyi Büyüt"), static_cast<int>(GestureAction::MaximizeWindow));
    combo->addItem(trText("Restore / Minimize Window", "Pencereyi Geri Al / Küçült"), static_cast<int>(GestureAction::RestoreOrMinimize));
    combo->addItem(trText("Toggle Fullscreen", "Tam Ekran Aç/Kapat"), static_cast<int>(GestureAction::FullscreenWindow));
    combo->addItem(trText("Quick Tile Left", "Pencereyi Sola Yasla"), static_cast<int>(GestureAction::QuickTileLeft));
    combo->addItem(trText("Quick Tile Right", "Pencereyi Sağa Yasla"), static_cast<int>(GestureAction::QuickTileRight));
    combo->addItem(trText("Move Window to Previous Desktop", "Pencereyi Önceki Masaüstüne Taşı"), static_cast<int>(GestureAction::WindowToPrevDesktop));
    combo->addItem(trText("Move Window to Next Desktop", "Pencereyi Sonraki Masaüstüne Taşı"), static_cast<int>(GestureAction::WindowToNextDesktop));
    combo->addItem(trText("Switch to Next Window", "Sonraki Pencereye Geç"), static_cast<int>(GestureAction::NextWindow));
    combo->addItem(trText("Switch to Previous Window", "Önceki Pencereye Geç"), static_cast<int>(GestureAction::PrevWindow));
    combo->addItem(trText("Close Active Window", "Aktif Pencereyi Kapat"), static_cast<int>(GestureAction::CloseWindow));
    combo->addItem(trText("Open KRunner Search", "KRunner Arama Aç"), static_cast<int>(GestureAction::KRunner));
}

void GnomeGesturesEffectConfig::setComboValue(QComboBox *combo, int value)
{
    const int idx = combo->findData(value);
    combo->setCurrentIndex(idx >= 0 ? idx : 0);
}

int GnomeGesturesEffectConfig::comboValue(const QComboBox *combo)
{
    return combo->currentData().toInt();
}

void GnomeGesturesEffectConfig::buildUi()
{
    auto *outerLayout = new QVBoxLayout(widget());
    outerLayout->setContentsMargins(0, 0, 0, 0);

    auto *scroll = new QScrollArea(widget());
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto *content = new QWidget(scroll);
    auto *mainLayout = new QVBoxLayout(content);
    mainLayout->setSpacing(12);

    // Group 1: 3-Finger GNOME 1:1 Flow
    auto *threeGroup = new QGroupBox(trText("3-Finger GNOME 1:1 Navigation", "3 Parmak GNOME 1:1 Akışı"), content);
    auto *threeForm = new QFormLayout(threeGroup);

    m_enableThreeFinger = new QCheckBox(
        trText("Enable 3-finger 1:1 Overview & Virtual Desktop switching",
               "3 parmak 1:1 Genel Bakış ve Sanal Masaüstü geçişini etkinleştir"),
        threeGroup);
    threeForm->addRow(m_enableThreeFinger);

    auto *infoLabel = new QLabel(
        trText("3-finger swipe up opens Overview (1:1), swipe down closes it (1:1), swipe left/right switches Virtual Desktops (1:1).",
               "3 parmak yukarı: 1:1 Genel Bakış açar · aşağı: 1:1 kapatır · sağ/sol: 1:1 Sanal Masaüstü değiştirir."),
        threeGroup);
    infoLabel->setWordWrap(true);
    infoLabel->setEnabled(false);
    threeForm->addRow(infoLabel);

    m_overviewSecondUp = new QComboBox(threeGroup);
    populateActionCombo(m_overviewSecondUp, true);
    threeForm->addRow(
        trText("3-finger swipe up again (in Overview):", "Genel Bakış açıkken tekrar 3 parmak yukarı:"),
        m_overviewSecondUp);

    m_threeFingerDown = new QComboBox(threeGroup);
    populateActionCombo(m_threeFingerDown, true);
    threeForm->addRow(
        trText("3-finger swipe down (on Desktop):", "Normal masaüstünde 3 parmak aşağı:"),
        m_threeFingerDown);

    m_singleDesktopHorizontal = new QComboBox(threeGroup);
    m_singleDesktopHorizontal->addItem(trText("Native Virtual Desktop behavior", "Yerel Sanal Masaüstü davranışı"), 0);
    m_singleDesktopHorizontal->addItem(trText("Switch Windows (Alt+Tab)", "Pencere Değiştir (Alt+Tab)"), 1);
    threeForm->addRow(
        trText("3-finger left/right with 1 desktop:", "Tek masaüstü varken 3 parmak sağ/sol:"),
        m_singleDesktopHorizontal);

    mainLayout->addWidget(threeGroup);

    // Group 2: 4-Finger Window Management
    auto *fourGroup = new QGroupBox(trText("4-Finger Window Management", "4 Parmak Pencere Yönetimi"), content);
    auto *fourForm = new QFormLayout(fourGroup);

    m_enableFourFinger = new QCheckBox(
        trText("Override 4-finger swipes for window management (uncheck for KWin defaults)",
               "4 parmak kaydırmayı pencere yönetimi için kullan (kapalıysa KWin varsayılanı çalışır)"),
        fourGroup);
    fourForm->addRow(m_enableFourFinger);

    m_fourFingerUp = new QComboBox(fourGroup);
    populateActionCombo(m_fourFingerUp, true);
    fourForm->addRow(trText("4-finger swipe up:", "4 parmak yukarı:"), m_fourFingerUp);

    m_fourFingerDown = new QComboBox(fourGroup);
    populateActionCombo(m_fourFingerDown, true);
    fourForm->addRow(trText("4-finger swipe down:", "4 parmak aşağı:"), m_fourFingerDown);

    m_fourFingerLeft = new QComboBox(fourGroup);
    populateActionCombo(m_fourFingerLeft, true);
    fourForm->addRow(trText("4-finger swipe left:", "4 parmak sola:"), m_fourFingerLeft);

    m_fourFingerRight = new QComboBox(fourGroup);
    populateActionCombo(m_fourFingerRight, true);
    fourForm->addRow(trText("4-finger swipe right:", "4 parmak sağa:"), m_fourFingerRight);

    mainLayout->addWidget(fourGroup);

    // Group 3: 3-Finger Pinch Gestures
    auto *pinchGroup = new QGroupBox(trText("3-Finger Pinch Gestures", "3 Parmak Kıstırma (Pinch) Hareketleri"), content);
    auto *pinchForm = new QFormLayout(pinchGroup);

    m_enablePinch = new QCheckBox(
        trText("Enable 3-finger pinch in/out gestures", "3 parmak kıstırma ve açma hareketlerini etkinleştir"),
        pinchGroup);
    pinchForm->addRow(m_enablePinch);

    m_pinchIn = new QComboBox(pinchGroup);
    populateActionCombo(m_pinchIn, true);
    pinchForm->addRow(trText("3-finger pinch in (close fingers):", "3 parmak kıstırma (içe):"), m_pinchIn);

    m_pinchOut = new QComboBox(pinchGroup);
    populateActionCombo(m_pinchOut, true);
    pinchForm->addRow(trText("3-finger pinch out (spread fingers):", "3 parmak açma (dışa):"), m_pinchOut);

    mainLayout->addWidget(pinchGroup);

    // Group 4: Sensitivity & GNOME Physics
    auto *feelGroup = new QGroupBox(trText("Sensitivity & Axis Lock", "Hassasiyet ve Eksen Kilidi"), content);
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

    m_invertVertical = new QCheckBox(
        trText("Invert vertical swipe direction", "Dikey kaydırma yönünü ters çevir"),
        feelGroup);
    feelForm->addRow(m_invertVertical);

    m_invertHorizontal = new QCheckBox(
        trText("Invert horizontal swipe direction", "Yatay kaydırma yönünü ters çevir"),
        feelGroup);
    feelForm->addRow(m_invertHorizontal);

    mainLayout->addWidget(feelGroup);
    mainLayout->addStretch();

    scroll->setWidget(content);
    outerLayout->addWidget(scroll);

    // Connect change signals
    auto connectCheck = [this](QCheckBox *cb) {
        connect(cb, &QCheckBox::toggled, this, [this]() {
            updateEnabledStates();
            markChanged();
        });
    };
    auto connectCombo = [this](QComboBox *cb) {
        connect(cb, &QComboBox::currentIndexChanged, this, [this]() {
            markChanged();
        });
    };
    auto connectSpin = [this](QDoubleSpinBox *sb) {
        connect(sb, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this]() {
            markChanged();
        });
    };

    connectCheck(m_enableThreeFinger);
    connectCheck(m_enableFourFinger);
    connectCheck(m_enablePinch);
    connectCheck(m_axisLock);
    connectCheck(m_invertVertical);
    connectCheck(m_invertHorizontal);

    connectCombo(m_overviewSecondUp);
    connectCombo(m_threeFingerDown);
    connectCombo(m_singleDesktopHorizontal);
    connectCombo(m_fourFingerUp);
    connectCombo(m_fourFingerDown);
    connectCombo(m_fourFingerLeft);
    connectCombo(m_fourFingerRight);
    connectCombo(m_pinchIn);
    connectCombo(m_pinchOut);

    connectSpin(m_axisLockThreshold);
    connectSpin(m_verticalSensitivity);
    connectSpin(m_horizontalSensitivity);
    connectSpin(m_customSwipeThreshold);
    connectSpin(m_pinchThreshold);
}

void GnomeGesturesEffectConfig::updateEnabledStates()
{
    const bool three = m_enableThreeFinger->isChecked();
    m_overviewSecondUp->setEnabled(three);
    m_threeFingerDown->setEnabled(three);
    m_singleDesktopHorizontal->setEnabled(three);

    const bool four = m_enableFourFinger->isChecked();
    m_fourFingerUp->setEnabled(four);
    m_fourFingerDown->setEnabled(four);
    m_fourFingerLeft->setEnabled(four);
    m_fourFingerRight->setEnabled(four);

    const bool pinch = m_enablePinch->isChecked();
    m_pinchIn->setEnabled(pinch);
    m_pinchOut->setEnabled(pinch);

    m_axisLockThreshold->setEnabled(m_axisLock->isChecked());
}

void GnomeGesturesEffectConfig::markChanged()
{
    if (!m_loading) {
        setNeedsSave(true);
    }
}

void GnomeGesturesEffectConfig::load()
{
    m_loading = true;
    GnomeGesturesConfig::self()->read();

    m_enableThreeFinger->setChecked(GnomeGesturesConfig::enableThreeFingerFlow());
    setComboValue(m_overviewSecondUp, GnomeGesturesConfig::overviewSecondUpAction());
    setComboValue(m_threeFingerDown, GnomeGesturesConfig::threeFingerDownAction());
    setComboValue(m_singleDesktopHorizontal, GnomeGesturesConfig::singleDesktopHorizontalMode());

    m_enableFourFinger->setChecked(GnomeGesturesConfig::enableFourFingerGestures());
    setComboValue(m_fourFingerUp, GnomeGesturesConfig::fourFingerUpAction());
    setComboValue(m_fourFingerDown, GnomeGesturesConfig::fourFingerDownAction());
    setComboValue(m_fourFingerLeft, GnomeGesturesConfig::fourFingerLeftAction());
    setComboValue(m_fourFingerRight, GnomeGesturesConfig::fourFingerRightAction());

    m_enablePinch->setChecked(GnomeGesturesConfig::enablePinchGestures());
    setComboValue(m_pinchIn, GnomeGesturesConfig::threeFingerPinchInAction());
    setComboValue(m_pinchOut, GnomeGesturesConfig::threeFingerPinchOutAction());

    m_axisLock->setChecked(GnomeGesturesConfig::axisLockEnabled());
    m_axisLockThreshold->setValue(GnomeGesturesConfig::axisLockThreshold());
    m_verticalSensitivity->setValue(GnomeGesturesConfig::verticalSensitivity());
    m_horizontalSensitivity->setValue(GnomeGesturesConfig::horizontalSensitivity());
    m_customSwipeThreshold->setValue(GnomeGesturesConfig::customSwipeThreshold());
    m_pinchThreshold->setValue(GnomeGesturesConfig::pinchThreshold());
    m_invertVertical->setChecked(GnomeGesturesConfig::invertVertical());
    m_invertHorizontal->setChecked(GnomeGesturesConfig::invertHorizontal());

    updateEnabledStates();
    m_loading = false;
    setNeedsSave(false);
}

void GnomeGesturesEffectConfig::save()
{
    GnomeGesturesConfig::setEnableThreeFingerFlow(m_enableThreeFinger->isChecked());
    GnomeGesturesConfig::setOverviewSecondUpAction(comboValue(m_overviewSecondUp));
    GnomeGesturesConfig::setThreeFingerDownAction(comboValue(m_threeFingerDown));
    GnomeGesturesConfig::setSingleDesktopHorizontalMode(comboValue(m_singleDesktopHorizontal));

    GnomeGesturesConfig::setEnableFourFingerGestures(m_enableFourFinger->isChecked());
    GnomeGesturesConfig::setFourFingerUpAction(comboValue(m_fourFingerUp));
    GnomeGesturesConfig::setFourFingerDownAction(comboValue(m_fourFingerDown));
    GnomeGesturesConfig::setFourFingerLeftAction(comboValue(m_fourFingerLeft));
    GnomeGesturesConfig::setFourFingerRightAction(comboValue(m_fourFingerRight));

    GnomeGesturesConfig::setEnablePinchGestures(m_enablePinch->isChecked());
    GnomeGesturesConfig::setThreeFingerPinchInAction(comboValue(m_pinchIn));
    GnomeGesturesConfig::setThreeFingerPinchOutAction(comboValue(m_pinchOut));

    GnomeGesturesConfig::setAxisLockEnabled(m_axisLock->isChecked());
    GnomeGesturesConfig::setAxisLockThreshold(m_axisLockThreshold->value());
    GnomeGesturesConfig::setVerticalSensitivity(m_verticalSensitivity->value());
    GnomeGesturesConfig::setHorizontalSensitivity(m_horizontalSensitivity->value());
    GnomeGesturesConfig::setCustomSwipeThreshold(m_customSwipeThreshold->value());
    GnomeGesturesConfig::setPinchThreshold(m_pinchThreshold->value());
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

    setNeedsSave(false);
}

void GnomeGesturesEffectConfig::defaults()
{
    m_loading = true;
    GnomeGesturesConfig::self()->setDefaults();

    m_enableThreeFinger->setChecked(GnomeGesturesConfig::enableThreeFingerFlow());
    setComboValue(m_overviewSecondUp, GnomeGesturesConfig::overviewSecondUpAction());
    setComboValue(m_threeFingerDown, GnomeGesturesConfig::threeFingerDownAction());
    setComboValue(m_singleDesktopHorizontal, GnomeGesturesConfig::singleDesktopHorizontalMode());

    m_enableFourFinger->setChecked(GnomeGesturesConfig::enableFourFingerGestures());
    setComboValue(m_fourFingerUp, GnomeGesturesConfig::fourFingerUpAction());
    setComboValue(m_fourFingerDown, GnomeGesturesConfig::fourFingerDownAction());
    setComboValue(m_fourFingerLeft, GnomeGesturesConfig::fourFingerLeftAction());
    setComboValue(m_fourFingerRight, GnomeGesturesConfig::fourFingerRightAction());

    m_enablePinch->setChecked(GnomeGesturesConfig::enablePinchGestures());
    setComboValue(m_pinchIn, GnomeGesturesConfig::threeFingerPinchInAction());
    setComboValue(m_pinchOut, GnomeGesturesConfig::threeFingerPinchOutAction());

    m_axisLock->setChecked(GnomeGesturesConfig::axisLockEnabled());
    m_axisLockThreshold->setValue(GnomeGesturesConfig::axisLockThreshold());
    m_verticalSensitivity->setValue(GnomeGesturesConfig::verticalSensitivity());
    m_horizontalSensitivity->setValue(GnomeGesturesConfig::horizontalSensitivity());
    m_customSwipeThreshold->setValue(GnomeGesturesConfig::customSwipeThreshold());
    m_pinchThreshold->setValue(GnomeGesturesConfig::pinchThreshold());
    m_invertVertical->setChecked(GnomeGesturesConfig::invertVertical());
    m_invertHorizontal->setChecked(GnomeGesturesConfig::invertHorizontal());

    updateEnabledStates();
    m_loading = false;
    setNeedsSave(true);
}

} // namespace KWin

#include "gnomegestures_config.moc"
