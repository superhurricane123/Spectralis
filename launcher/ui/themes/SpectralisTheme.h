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
#pragma once

#include "FusionTheme.h"

class SpectralisTheme : public FusionTheme {
   public:
    ~SpectralisTheme() override = default;

    QString id() override;
    QString name() override;
    QString tooltip() override;
    bool hasStyleSheet() override;
    QString appStyleSheet() override;
    QPalette colorScheme() override;
    double fadeAmount() override;
    QColor fadeColor() override;
    LogColors logColorScheme() override;
    void apply(bool initial) override;

    static QString defaultAccentHex();
    static QString normalizeAccentHex(const QString& input);
    static QColor resolveAccentColor();
    static QColor contrastTextColor(const QColor& bg);
    static QColor blendColors(const QColor& base, const QColor& overlay, double ratio);
    static QString applyAccentToStyleSheet(QString qss, const QColor& accent, bool isLight, bool isOled = false);
    static QString applyOledSurfacesToStyleSheet(QString qss);
};

class SpectralisOledTheme : public SpectralisTheme {
   public:
    ~SpectralisOledTheme() override = default;

    QString id() override;
    QString name() override;
    QString tooltip() override;
    QString appStyleSheet() override;
    QPalette colorScheme() override;
    QColor fadeColor() override;
};
