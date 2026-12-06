/*
    SPDX-FileCopyrightText: 2026 akdrhmz
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "../ui/controlcenterwidget.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QIcon>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("gnome-gestures-center"));
    app.setDesktopFileName(QStringLiteral("kwin-gnome-gestures-center"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("input-touchpad")));

    const bool isTr = (QLocale::system().language() == QLocale::Turkish);

    QWidget window;
    window.setWindowTitle(isTr
        ? QStringLiteral("GNOME Touchpad Gestures — Kontrol Merkezi")
        : QStringLiteral("GNOME Touchpad Gestures — Control Center"));
    window.resize(740, 620);

    auto *layout = new QVBoxLayout(&window);
    auto *center = new KWin::ControlCenterWidget(&window);
    layout->addWidget(center, 1);

    auto *buttons = new QDialogButtonBox(&window);
    auto *defaultsBtn = buttons->addButton(
        isTr ? QStringLiteral("Varsayılanlar") : QStringLiteral("Defaults"),
        QDialogButtonBox::ResetRole);
    auto *applyBtn = buttons->addButton(
        isTr ? QStringLiteral("Uygula") : QStringLiteral("Apply"),
        QDialogButtonBox::ApplyRole);
    auto *okBtn = buttons->addButton(
        isTr ? QStringLiteral("Tamam") : QStringLiteral("OK"),
        QDialogButtonBox::AcceptRole);
    auto *cancelBtn = buttons->addButton(
        isTr ? QStringLiteral("Kapat") : QStringLiteral("Close"),
        QDialogButtonBox::RejectRole);

    applyBtn->setEnabled(false);

    QObject::connect(center, &KWin::ControlCenterWidget::changed, [applyBtn]() {
        applyBtn->setEnabled(true);
    });
    QObject::connect(defaultsBtn, &QPushButton::clicked, [center, applyBtn]() {
        center->defaults();
        applyBtn->setEnabled(true);
    });
    QObject::connect(applyBtn, &QPushButton::clicked, [center, applyBtn]() {
        center->save();
        applyBtn->setEnabled(false);
    });
    QObject::connect(okBtn, &QPushButton::clicked, [center, &window]() {
        center->save();
        window.close();
    });
    QObject::connect(cancelBtn, &QPushButton::clicked, [&window]() {
        window.close();
    });

    layout->addWidget(buttons);
    window.show();
    return app.exec();
}
