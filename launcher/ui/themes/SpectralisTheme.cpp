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

#include <algorithm>
#include <cmath>

#include <QApplication>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QHash>
#include <QObject>
#include <QRegularExpression>

#include "Application.h"
#include "settings/SettingsObject.h"

namespace {
double linearizeChannel(double c)
{
    return (c <= 0.03928) ? (c / 12.92) : std::pow((c + 0.055) / 1.055, 2.4);
}

QString replaceHexTokens(const QString& input, const QHash<QString, QString>& map)
{
    static const QRegularExpression hexRe(QStringLiteral("#[0-9A-Fa-f]{6}"));
    QString result;
    result.reserve(input.size());

    qsizetype lastPos = 0;
    auto it = hexRe.globalMatch(input);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        const QString key = match.captured(0).toUpper();
        const auto found = map.constFind(key);
        if (found != map.constEnd()) {
            result.append(QStringView(input).mid(lastPos, match.capturedStart() - lastPos));
            result.append(found.value());
            lastPos = match.capturedEnd();
        }
    }
    result.append(QStringView(input).mid(lastPos));
    return result;
}
}  // namespace

QString SpectralisTheme::defaultAccentHex()
{
    return QStringLiteral("#1BD96A");
}

QString SpectralisTheme::normalizeAccentHex(const QString& input)
{
    QString s = input.trimmed();
    if (s.isEmpty()) {
        return QString();
    }
    if (!s.startsWith(QLatin1Char('#'))) {
        s.prepend(QLatin1Char('#'));
    }
    static const QRegularExpression validHexRe(QStringLiteral("^#[0-9A-Fa-f]{6}$"));
    if (!validHexRe.match(s).hasMatch()) {
        return QString();
    }
    return s.toUpper();
}

QColor SpectralisTheme::resolveAccentColor()
{
    if (APPLICATION && APPLICATION->settings()) {
        const QString normalized = normalizeAccentHex(APPLICATION->settings()->get(QStringLiteral("AccentColor")).toString());
        if (!normalized.isEmpty()) {
            return QColor(normalized);
        }
    }
    return QColor(defaultAccentHex());
}

QColor SpectralisTheme::contrastTextColor(const QColor& bg)
{
    if (!bg.isValid()) {
        return QColor(0x0D, 0x11, 0x16);
    }
    const double r = linearizeChannel(bg.redF());
    const double g = linearizeChannel(bg.greenF());
    const double b = linearizeChannel(bg.blueF());
    const double lum = 0.2126 * r + 0.7152 * g + 0.0722 * b;
    return (lum > 0.22) ? QColor(0x0D, 0x11, 0x16) : QColor(0xFF, 0xFF, 0xFF);
}

QColor SpectralisTheme::blendColors(const QColor& base, const QColor& overlay, double ratio)
{
    const double t = std::clamp(ratio, 0.0, 1.0);
    const int r = qRound(base.red() * (1.0 - t) + overlay.red() * t);
    const int g = qRound(base.green() * (1.0 - t) + overlay.green() * t);
    const int b = qRound(base.blue() * (1.0 - t) + overlay.blue() * t);
    return QColor(r, g, b);
}

QString SpectralisTheme::applyAccentToStyleSheet(QString qss, const QColor& accent, bool isLight, bool isOled)
{
    const QColor validAccent = accent.isValid() ? accent : QColor(0x1B, 0xD9, 0x6A);

    if (!isLight) {
        const QColor hover = validAccent.darker(112);
        const QColor pressed = validAccent.darker(126);
        const QColor contrast = contrastTextColor(validAccent);
        const QColor baseSurface = isOled ? QColor(0x08, 0x09, 0x0C) : QColor(0x1C, 0x1F, 0x24);
        const QColor disabledBg = blendColors(baseSurface, validAccent, 0.20);
        const QColor disabledText = blendColors(QColor(0x6B, 0x72, 0x80), validAccent, 0.30);
        const QColor checkedBg = blendColors(baseSurface, validAccent, 0.18);
        const QColor selActiveBg = blendColors(isOled ? QColor(0x0B, 0x0D, 0x10) : QColor(0x1E, 0x21, 0x26), validAccent, 0.22);
        const QColor selInactiveBg = blendColors(isOled ? QColor(0x0E, 0x10, 0x14) : QColor(0x22, 0x26, 0x2C), validAccent, 0.13);

        const QHash<QString, QString> tokens = {
            { QStringLiteral("#1BD96A"), validAccent.name(QColor::HexRgb) },
            { QStringLiteral("#16C45E"), hover.name(QColor::HexRgb) },
            { QStringLiteral("#12A850"), pressed.name(QColor::HexRgb) },
            { QStringLiteral("#0D1116"), contrast.name(QColor::HexRgb) },
            { QStringLiteral("#1E3A2A"), disabledBg.name(QColor::HexRgb) },
            { QStringLiteral("#6B8A77"), disabledText.name(QColor::HexRgb) },
            { QStringLiteral("#1F352A"), checkedBg.name(QColor::HexRgb) },
            { QStringLiteral("#223B2E"), selActiveBg.name(QColor::HexRgb) },
            { QStringLiteral("#26332D"), selInactiveBg.name(QColor::HexRgb) },
        };
        return replaceHexTokens(qss, tokens);
    }

    const QColor lightAccent = (validAccent.lightness() > 145) ? validAccent.darker(115) : validAccent;
    const QColor lightHover = lightAccent.darker(112);
    const QColor lightPressed = lightAccent.darker(126);
    const QColor lightContrast = contrastTextColor(lightAccent);
    const QColor softTint = blendColors(QColor(0xFF, 0xFF, 0xFF), lightAccent, 0.14);

    static const QRegularExpression accentTextRe(QStringLiteral("/\\*accent-text\\*/\\s*#FFFFFF"),
                                                 QRegularExpression::CaseInsensitiveOption);
    qss.replace(accentTextRe, lightContrast.name(QColor::HexRgb));

    const QHash<QString, QString> lightTokens = {
        { QStringLiteral("#12B857"), lightAccent.name(QColor::HexRgb) },
        { QStringLiteral("#0EA34C"), lightHover.name(QColor::HexRgb) },
        { QStringLiteral("#0B8C40"), lightPressed.name(QColor::HexRgb) },
        { QStringLiteral("#DCFCE7"), softTint.name(QColor::HexRgb) },
    };
    return replaceHexTokens(qss, lightTokens);
}

QString SpectralisTheme::applyOledSurfacesToStyleSheet(QString qss)
{
    static const QHash<QString, QString> oledMap = {
        { QStringLiteral("#16181C"), QStringLiteral("#000000") },
        { QStringLiteral("#1C1F24"), QStringLiteral("#08090C") },
        { QStringLiteral("#1A1D22"), QStringLiteral("#060709") },
        { QStringLiteral("#121418"), QStringLiteral("#040507") },
        { QStringLiteral("#1E2126"), QStringLiteral("#0A0B0E") },
        { QStringLiteral("#202329"), QStringLiteral("#0C0E12") },
        { QStringLiteral("#22262C"), QStringLiteral("#101217") },
        { QStringLiteral("#26292F"), QStringLiteral("#121419") },
        { QStringLiteral("#2A2E36"), QStringLiteral("#1B1E24") },
        { QStringLiteral("#2B2F36"), QStringLiteral("#14171D") },
        { QStringLiteral("#2E323B"), QStringLiteral("#181B22") },
        { QStringLiteral("#2E3440"), QStringLiteral("#191D24") },
        { QStringLiteral("#30343C"), QStringLiteral("#1C1F27") },
        { QStringLiteral("#333740"), QStringLiteral("#242832") },
    };
    return replaceHexTokens(qss, oledMap);
}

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
    const QColor accent = resolveAccentColor();
    const QColor accentText = contrastTextColor(accent);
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
    p.setColor(QPalette::LinkVisited, accent.darker(115));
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
        return applyAccentToStyleSheet(QString::fromUtf8(file.readAll()), resolveAccentColor(), false, false);
    }
    return {};
}

LogColors SpectralisTheme::logColorScheme()
{
    LogColors colors;
    colors.background[MessageLevel::Fatal] = QColor(0x3B, 0x15, 0x19);

    colors.foreground[MessageLevel::Launcher] = resolveAccentColor();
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

QString SpectralisOledTheme::id()
{
    return QStringLiteral("spectralis_oled");
}

QString SpectralisOledTheme::name()
{
    return QObject::tr("Spectralis OLED");
}

QString SpectralisOledTheme::tooltip()
{
    return QObject::tr("Pure black OLED theme with crisp dark cards and borders");
}

QPalette SpectralisOledTheme::colorScheme()
{
    QPalette p;

    const QColor bgWindow(0x00, 0x00, 0x00);
    const QColor bgSurface(0x08, 0x09, 0x0C);
    const QColor bgCard(0x12, 0x14, 0x19);
    const QColor bgHover(0x1C, 0x1F, 0x27);
    const QColor borderCol(0x24, 0x28, 0x32);
    const QColor textPrimary(0xEC, 0xF0, 0xF1);
    const QColor textSecondary(0x9B, 0xA3, 0xB0);
    const QColor accent = resolveAccentColor();
    const QColor accentText = contrastTextColor(accent);
    const QColor danger(0xEF, 0x44, 0x44);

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
    p.setColor(QPalette::LinkVisited, accent.darker(115));
    p.setColor(QPalette::Highlight, accent);
    p.setColor(QPalette::HighlightedText, accentText);
    p.setColor(QPalette::PlaceholderText, textSecondary);
    p.setColor(QPalette::Mid, borderCol);
    p.setColor(QPalette::Dark, QColor(0x04, 0x05, 0x07));
    p.setColor(QPalette::Midlight, bgHover);
    p.setColor(QPalette::Light, QColor(0x2E, 0x34, 0x40));
    p.setColor(QPalette::Shadow, QColor(0x00, 0x00, 0x00));

    return fadeInactive(p, fadeAmount(), fadeColor());
}

QColor SpectralisOledTheme::fadeColor()
{
    return QColor(0x00, 0x00, 0x00);
}

QString SpectralisOledTheme::appStyleSheet()
{
    QFile file(QStringLiteral(":/themes/SpectralisDark.qss"));
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QString oledQss = applyOledSurfacesToStyleSheet(QString::fromUtf8(file.readAll()));
        return applyAccentToStyleSheet(oledQss, resolveAccentColor(), false, true);
    }
    return {};
}
