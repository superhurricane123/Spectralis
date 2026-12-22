// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Spectralis - Minecraft Launcher
 *  Copyright (C) 2026 Spectralis Contributors
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 */
#include "SpectralisTheme.h"

#include <QApplication>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QObject>

QString SpectralisTheme::id()
{
    return QStringLiteral("spectralis_dark");
}

QString SpectralisTheme::name()
{
    return QObject::tr("Spectralis Dark");
}

QString SpectralisTheme::tooltip()
{
    return QObject::tr("Modern dark minimalist theme inspired by Modrinth App");
}

QPalette SpectralisTheme::colorScheme()
{
    QPalette p;

    const QColor bgWindow(0x16, 0x18, 0x1C);      // #16181C primary window background
    const QColor bgSurface(0x1C, 0x1F, 0x24);     // #1C1F24 secondary panels / base
    const QColor bgCard(0x26, 0x29, 0x2F);        // #26292F cards / buttons / inputs
    const QColor bgHover(0x30, 0x34, 0x3C);       // #30343C hover surface
    const QColor borderCol(0x33, 0x37, 0x40);     // #333740 subtle divider
    const QColor textPrimary(0xEC, 0xF0, 0xF1);   // #ECF0F1 primary text
    const QColor textSecondary(0x9B, 0xA3, 0xB0); // #9BA3B0 muted text
    const QColor accent(0x1B, 0xD9, 0x6A);        // #1BD96A vibrant emerald accent
    const QColor accentText(0x0D, 0x11, 0x16);    // dark text on emerald accent
    const QColor danger(0xEF, 0x44, 0x44);        // #EF4444 bright error/danger

    p.setColor(QPalette::Window, bgWindow);
    p.setColor(QPalette::WindowText, textPrimary);
    p.setColor(QPalette::Base, bgSurface);
    p.setColor(QPalette::AlternateBase, bgCard);
    p.setColor(QPalette::ToolTipBase, bgCard);
    p.setColor(QPalette::ToolTipText, textPrimary);
    p.setColor(QPalette::Text, textPrimary);
    p.setColor(QPalette::Button, bgCard);
    p.setColor(QPalette::ButtonText, textPrimary);
    p.setColor(QPalette::BrightText, danger);
    p.setColor(QPalette::Link, accent);
    p.setColor(QPalette::LinkVisited, QColor(0x2D, 0xD4, 0xBF));
    p.setColor(QPalette::Highlight, accent);
    p.setColor(QPalette::HighlightedText, accentText);
    p.setColor(QPalette::PlaceholderText, textSecondary);
    p.setColor(QPalette::Mid, borderCol);
    p.setColor(QPalette::Dark, QColor(0x12, 0x14, 0x18));
    p.setColor(QPalette::Midlight, bgHover);
    p.setColor(QPalette::Light, QColor(0x3D, 0x42, 0x4D));
    p.setColor(QPalette::Shadow, QColor(0x0B, 0x0D, 0x10));

    return fadeInactive(p, fadeAmount(), fadeColor());
}

double SpectralisTheme::fadeAmount()
{
    return 0.45;
}

QColor SpectralisTheme::fadeColor()
{
    return QColor(0x16, 0x18, 0x1C);
}

bool SpectralisTheme::hasStyleSheet()
{
    return true;
}

QString SpectralisTheme::appStyleSheet()
{
    QFile file(QStringLiteral(":/themes/SpectralisDark.qss"));
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString::fromUtf8(file.readAll());
    }
    return {};
}

LogColors SpectralisTheme::logColorScheme()
{
    LogColors colors;
    colors.background[MessageLevel::Fatal] = QColor(0x3B, 0x15, 0x19);

    colors.foreground[MessageLevel::Launcher] = QColor(0x1B, 0xD9, 0x6A);
    colors.foreground[MessageLevel::Debug] = QColor(0x7D, 0xD3, 0xFC);
    colors.foreground[MessageLevel::Info] = QColor(0xEC, 0xF0, 0xF1);
    colors.foreground[MessageLevel::Message] = QColor(0xD1, 0xD7, 0xE0);
    colors.foreground[MessageLevel::Warning] = QColor(0xFB, 0xBF, 0x24);
    colors.foreground[MessageLevel::Error] = QColor(0xF8, 0x71, 0x71);
    colors.foreground[MessageLevel::Fatal] = QColor(0xFC, 0xA5, 0xA5);
    return colors;
}

void SpectralisTheme::apply(bool initial)
{
    QFont font = QApplication::font();
    const QStringList preferredFamilies = {
        QStringLiteral("Inter"),
        QStringLiteral("Segoe UI"),
        QStringLiteral("Noto Sans"),
        QStringLiteral("Cantarell"),
        QStringLiteral("Ubuntu"),
    };
    const QStringList installed = QFontDatabase::families();
    for (const QString& family : preferredFamilies) {
        if (installed.contains(family, Qt::CaseInsensitive)) {
            font.setFamily(family);
            break;
        }
    }
    font.setStyleHint(QFont::SansSerif);
    QApplication::setFont(font);

    FusionTheme::apply(initial);
}
