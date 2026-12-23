// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2024 Tayou <git@tayou.org>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */
#include "BrightTheme.h"

#include <QFile>
#include <QObject>

#include "SpectralisTheme.h"

QString BrightTheme::id()
{
    return "bright";
}

QString BrightTheme::name()
{
    return QObject::tr("Spectralis Light");
}

QPalette BrightTheme::colorScheme()
{
    const QColor rawAccent = SpectralisTheme::resolveAccentColor();
    const QColor accent = (rawAccent.lightness() > 145) ? rawAccent.darker(115) : rawAccent;
    const QColor accentText = SpectralisTheme::contrastTextColor(accent);

    QPalette brightPalette;
    brightPalette.setColor(QPalette::Window, QColor(0xF4, 0xF6, 0xF9));
    brightPalette.setColor(QPalette::WindowText, QColor(0x16, 0x18, 0x1C));
    brightPalette.setColor(QPalette::Base, QColor(0xFF, 0xFF, 0xFF));
    brightPalette.setColor(QPalette::AlternateBase, QColor(0xEA, 0xEE, 0xF3));
    brightPalette.setColor(QPalette::ToolTipBase, QColor(0x1E, 0x22, 0x29));
    brightPalette.setColor(QPalette::ToolTipText, QColor(0xEC, 0xF0, 0xF1));
    brightPalette.setColor(QPalette::Text, QColor(0x16, 0x18, 0x1C));
    brightPalette.setColor(QPalette::Button, QColor(0xFF, 0xFF, 0xFF));
    brightPalette.setColor(QPalette::ButtonText, QColor(0x16, 0x18, 0x1C));
    brightPalette.setColor(QPalette::BrightText, QColor(0xDC, 0x26, 0x26));
    brightPalette.setColor(QPalette::Link, accent);
    brightPalette.setColor(QPalette::Highlight, accent);
    brightPalette.setColor(QPalette::HighlightedText, accentText);
    brightPalette.setColor(QPalette::PlaceholderText, QColor(0x5B, 0x64, 0x72));
    return fadeInactive(brightPalette, fadeAmount(), fadeColor());
}

double BrightTheme::fadeAmount()
{
    return 0.45;
}

QColor BrightTheme::fadeColor()
{
    return QColor(0xF4, 0xF6, 0xF9);
}

bool BrightTheme::hasStyleSheet()
{
    return true;
}

QString BrightTheme::appStyleSheet()
{
    QFile file(QStringLiteral(":/themes/SpectralisLight.qss"));
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return SpectralisTheme::applyAccentToStyleSheet(QString::fromUtf8(file.readAll()), SpectralisTheme::resolveAccentColor(), true,
                                                        false);
    }
    return {};
}
QString BrightTheme::tooltip()
{
    return QString();
}
