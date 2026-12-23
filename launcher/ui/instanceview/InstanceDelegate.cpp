// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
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

#include "InstanceDelegate.h"

#include <QApplication>
#include <QDateTime>
#include <QFileInfo>
#include <QFontMetrics>
#include <QIcon>
#include <QImageReader>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <tuple>

#include "ui/themes/SpectralisTheme.h"
#include <QTextEdit>

#include "BaseInstance.h"
#include "InstanceList.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"

namespace {
constexpr int kCardWidth = 256;
constexpr int kCardHeight = 120;
constexpr int kCardRadius = 12;
constexpr int kIconSize = 44;
constexpr int kIconRadius = 10;
constexpr int kPlayBtnSize = 34;

constexpr int kCompactHeight = 52;
constexpr int kCompactRadius = 10;
constexpr int kCompactIconSize = 32;
constexpr int kCompactIconRadius = 8;
constexpr int kCompactPlayBtnSize = 28;

QPixmap loadCroppedCover(const QString& coverPath, const QSize& targetSize, QCache<QString, QPixmap>& cache)
{
    if (coverPath.isEmpty() || !targetSize.isValid()) {
        return {};
    }
    const QFileInfo fi(coverPath);
    if (!fi.exists()) {
        return {};
    }
    const QString key = QStringLiteral("%1|%2|%3x%4")
                            .arg(coverPath)
                            .arg(fi.lastModified().toMSecsSinceEpoch())
                            .arg(targetSize.width())
                            .arg(targetSize.height());
    if (QPixmap* cached = cache.object(key)) {
        return *cached;
    }

    QImageReader reader(coverPath);
    reader.setAutoTransform(true);
    const QImage raw = reader.read();
    if (raw.isNull()) {
        return {};
    }

    const QImage scaled = raw.scaled(targetSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    const int cropX = qMax(0, (scaled.width() - targetSize.width()) / 2);
    const int cropY = qMax(0, (scaled.height() - targetSize.height()) / 2);
    const QImage cropped = scaled.copy(cropX, cropY, qMin(targetSize.width(), scaled.width()), qMin(targetSize.height(), scaled.height()));
    QPixmap pix = QPixmap::fromImage(cropped);
    cache.insert(key, new QPixmap(pix));
    return pix;
}

QString buildInstanceSubtitle(BaseInstance* instance)
{
    if (!instance) {
        return {};
    }
    auto* mc = dynamic_cast<MinecraftInstance*>(instance);
    if (!mc) {
        return QObject::tr("Minecraft");
    }
    auto profile = mc->getPackProfile();
    if (!profile) {
        return QObject::tr("Minecraft");
    }
    QString mcVer = profile->getComponentVersion(QStringLiteral("net.minecraft"));
    if (mcVer.isEmpty()) {
        // Reload offline metadata once if not loaded yet
        std::ignore = profile->reload(Net::Mode::Offline);
        mcVer = profile->getComponentVersion(QStringLiteral("net.minecraft"));
    }

    QString loader;
    if (!profile->getComponentVersion(QStringLiteral("net.fabricmc.fabric-loader")).isEmpty()) {
        loader = QStringLiteral("Fabric");
    } else if (!profile->getComponentVersion(QStringLiteral("net.neoforged")).isEmpty()) {
        loader = QStringLiteral("NeoForge");
    } else if (!profile->getComponentVersion(QStringLiteral("net.minecraftforge")).isEmpty()) {
        loader = QStringLiteral("Forge");
    } else if (!profile->getComponentVersion(QStringLiteral("org.quiltmc.quilt-loader")).isEmpty()) {
        loader = QStringLiteral("Quilt");
    } else if (!profile->getComponentVersion(QStringLiteral("com.mumfrey.liteloader")).isEmpty()) {
        loader = QStringLiteral("LiteLoader");
    } else if (!mcVer.isEmpty()) {
        loader = QStringLiteral("Vanilla");
    }

    if (!mcVer.isEmpty() && !loader.isEmpty()) {
        return QStringLiteral("%1 • %2").arg(mcVer, loader);
    }
    if (!mcVer.isEmpty()) {
        return mcVer;
    }
    return QObject::tr("Minecraft");
}
}  // namespace

ListViewDelegate::ListViewDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

void ListViewDelegate::setViewMode(InstanceViewMode mode)
{
    if (m_viewMode == mode) {
        return;
    }
    m_viewMode = mode;
    m_coverCache.clear();
}

QRect ListViewDelegate::playButtonRect(const QRect& cardRect, InstanceViewMode mode)
{
    if (mode == InstanceViewMode::CompactList) {
        const int x = cardRect.right() - kCompactPlayBtnSize - 12;
        const int y = cardRect.center().y() - kCompactPlayBtnSize / 2;
        return QRect(x, y, kCompactPlayBtnSize, kCompactPlayBtnSize);
    }
    const int x = cardRect.right() - kPlayBtnSize - 12;
    const int y = cardRect.bottom() - kPlayBtnSize - 14;
    return QRect(x, y, kPlayBtnSize, kPlayBtnSize);
}

QRect ListViewDelegate::serverButtonRect(const QRect& cardRect, InstanceViewMode mode)
{
    const QRect playRect = playButtonRect(cardRect, mode);
    const int gap = 6;
    return playRect.translated(-(playRect.width() + gap), 0);
}

static void drawServerQuickJoinButton(QPainter* painter, const QRect& rect, bool isLight, bool isOled, const QColor& accent, bool overCover)
{
    QPainterPath path;
    path.addRoundedRect(QRectF(rect), rect.width() > 30 ? 9.0 : 8.0, rect.width() > 30 ? 9.0 : 8.0);
    const QColor fill = overCover ? QColor(18, 22, 28, 220)
                                  : (isLight ? QColor(0xFF, 0xFF, 0xFF) : (isOled ? QColor(0x14, 0x17, 0x1E) : QColor(0x26, 0x29, 0x2F)));
    painter->fillPath(path, fill);
    painter->setPen(QPen(accent, 1.4));
    painter->drawPath(path);

    // Crisp minimal globe glyph
    const QPointF c = QRectF(rect).center();
    const qreal r = rect.width() * 0.25;
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(overCover ? QColor(0xFF, 0xFF, 0xFF) : (isLight ? QColor(0x16, 0x18, 0x1C) : QColor(0xEC, 0xF0, 0xF1)), 1.5));
    painter->drawEllipse(c, r, r);
    painter->drawEllipse(c, r * 0.48, r);
    painter->drawLine(QPointF(c.x() - r, c.y()), QPointF(c.x() + r, c.y()));
}

void ListViewDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);

    const bool isSelected = opt.state & QStyle::State_Selected;
    const bool isHovered = opt.state & QStyle::State_MouseOver;
    const bool isEnabled = opt.state & QStyle::State_Enabled;

    auto* instance = static_cast<BaseInstance*>(index.data(InstanceList::InstancePointerRole).value<void*>());
    auto* mcInstance = dynamic_cast<MinecraftInstance*>(instance);
    const QString serverAddr = mcInstance ? mcInstance->quickPlayServerAddress() : QString();
    const bool isRunning = instance && instance->isRunning();
    const bool hasProblem = instance && (instance->hasCrashed() || instance->hasVersionBroken());
    const bool showServerBtn = !serverAddr.isEmpty() && !isRunning;
    const QString coverPath = instance ? instance->coverImagePath() : QString();
    const bool hasCover = !coverPath.isEmpty();

    const QRectF cardRect = QRectF(opt.rect).adjusted(1.5, 1.5, -1.5, -1.5);
    const bool isLight = opt.palette.color(QPalette::Window).lightness() > 128;
    const bool isOled = !isLight && opt.palette.color(QPalette::Window).lightness() <= 6;
    const QColor paletteHighlight = opt.palette.color(QPalette::Highlight);
    const QColor accent = paletteHighlight.isValid() ? paletteHighlight : SpectralisTheme::resolveAccentColor();
    const QColor accentText = SpectralisTheme::contrastTextColor(accent);

    // Base theme card surface & border
    QColor bgColor = isLight ? QColor(0xFF, 0xFF, 0xFF) : (isOled ? QColor(0x0D, 0x0F, 0x13) : QColor(0x1E, 0x21, 0x27));
    QColor borderColor = isLight ? QColor(0xD5, 0xDB, 0xE4) : (isOled ? QColor(0x22, 0x26, 0x30) : QColor(0x2D, 0x31, 0x3A));
    qreal borderWidth = 1.0;

    if (isSelected) {
        bgColor = SpectralisTheme::blendColors(bgColor, accent, isHovered ? (isLight ? 0.16 : 0.22) : (isLight ? 0.10 : 0.15));
        borderColor = accent;
        borderWidth = 1.75;
    } else if (isHovered) {
        bgColor = isLight ? QColor(0xF8, 0xFA, 0xFC) : (isOled ? QColor(0x16, 0x19, 0x20) : QColor(0x26, 0x2A, 0x32));
        borderColor = isLight ? QColor(0x94, 0xA3, 0xB8) : (isOled ? QColor(0x34, 0x3A, 0x48) : QColor(0x41, 0x47, 0x54));
    }

    const bool showQuickBtn = isHovered || isSelected || isRunning;
    const QRect btnRect = playButtonRect(opt.rect, m_viewMode);
    const QRect srvBtnRect = serverButtonRect(opt.rect, m_viewMode);

    QString subtitle = buildInstanceSubtitle(instance);
    if (isRunning) {
        subtitle = subtitle.isEmpty() ? tr("Running") : QStringLiteral("%1 • %2").arg(tr("Running"), subtitle);
    }

    // -------------------------------------------------------------------------
    // Mode 1: Compact List Row
    // -------------------------------------------------------------------------
    if (m_viewMode == InstanceViewMode::CompactList) {
        QPainterPath cardPath;
        cardPath.addRoundedRect(cardRect, kCompactRadius, kCompactRadius);
        painter->fillPath(cardPath, bgColor);

        // Subtle faded banner strip on the right when a cover image is set
        if (hasCover) {
            const int stripW = qMin(140, qMax(80, opt.rect.width() / 4));
            const QRect stripRect(opt.rect.right() - stripW, opt.rect.top() + 1, stripW, opt.rect.height() - 2);
            const QPixmap stripPix = loadCroppedCover(coverPath, stripRect.size(), m_coverCache);
            if (!stripPix.isNull()) {
                painter->save();
                painter->setClipPath(cardPath);
                painter->setOpacity(isLight ? 0.24 : 0.34);
                painter->drawPixmap(stripRect, stripPix);
                painter->setOpacity(1.0);
                QLinearGradient fade(stripRect.left(), 0, stripRect.right(), 0);
                fade.setColorAt(0.0, bgColor);
                fade.setColorAt(0.65, QColor(bgColor.red(), bgColor.green(), bgColor.blue(), 110));
                fade.setColorAt(1.0, QColor(bgColor.red(), bgColor.green(), bgColor.blue(), 170));
                painter->fillRect(stripRect, fade);
                painter->restore();
            }
        }

        painter->setPen(QPen(borderColor, borderWidth));
        painter->drawPath(cardPath);

        const int iconX = opt.rect.left() + 12;
        const int iconY = opt.rect.center().y() - kCompactIconSize / 2;
        const QRect iconRect(iconX, iconY, kCompactIconSize, kCompactIconSize);

        QPainterPath iconBgPath;
        iconBgPath.addRoundedRect(QRectF(iconRect).adjusted(-1.5, -1.5, 1.5, 1.5), kCompactIconRadius + 1, kCompactIconRadius + 1);
        painter->fillPath(iconBgPath, isLight ? QColor(0xEA, 0xEE, 0xF3) : (isOled ? QColor(0x05, 0x06, 0x08) : QColor(0x15, 0x17, 0x1B)));

        painter->save();
        QPainterPath iconClip;
        iconClip.addRoundedRect(iconRect, kCompactIconRadius, kCompactIconRadius);
        painter->setClipPath(iconClip);
        opt.icon.paint(painter, iconRect, Qt::AlignCenter, isEnabled ? QIcon::Normal : QIcon::Disabled);
        painter->restore();

        if (isRunning || hasProblem) {
            const QPointF dotCenter(iconRect.right() - 1, iconRect.bottom() - 1);
            painter->setPen(QPen(bgColor, 2.0));
            painter->setBrush(isRunning ? accent : QColor(0xEF, 0x44, 0x44));
            painter->drawEllipse(dotCenter, 4.5, 4.5);
        }

        QFont titleFont = opt.font;
        titleFont.setWeight(QFont::DemiBold);
        const QFontMetrics titleFm(titleFont);

        QFont subFont = opt.font;
        subFont.setPointSizeF(qMax(8.0, subFont.pointSizeF() - 0.5));
        const QFontMetrics subFm(subFont);

        const int rightEdge = showQuickBtn ? ((showServerBtn ? srvBtnRect.left() : btnRect.left()) - 10) : (opt.rect.right() - 14);
        const int textLeft = iconRect.right() + 12;
        const int subWidth = qMin(200, subFm.horizontalAdvance(subtitle));
        const int showInlineSub = (rightEdge - textLeft > subWidth + 140) ? 1 : 0;

        const QColor titleColor = isLight ? QColor(0x16, 0x18, 0x1C) : QColor(0xEC, 0xF0, 0xF1);
        const QColor mutedColor = isLight ? QColor(0x5B, 0x64, 0x72) : QColor(0x9B, 0xA3, 0xB0);
        const QColor runningColor = isLight ? accent.darker(120) : accent;

        const int titleWidth = qMax(24, rightEdge - textLeft - (showInlineSub ? (subWidth + 16) : 0));
        const QString elidedTitle = titleFm.elidedText(index.data(Qt::DisplayRole).toString(), Qt::ElideRight, titleWidth);
        painter->setFont(titleFont);
        painter->setPen(isEnabled ? titleColor : QColor(0x6B, 0x72, 0x80));
        painter->drawText(QRect(textLeft, opt.rect.top(), titleWidth, opt.rect.height()), Qt::AlignLeft | Qt::AlignVCenter, elidedTitle);

        if (showInlineSub && !subtitle.isEmpty()) {
            const QRect subRect(rightEdge - subWidth, opt.rect.top(), subWidth, opt.rect.height());
            painter->setFont(subFont);
            painter->setPen(isRunning ? runningColor : (hasProblem ? QColor(0xDC, 0x26, 0x26) : mutedColor));
            painter->drawText(subRect, Qt::AlignRight | Qt::AlignVCenter, subFm.elidedText(subtitle, Qt::ElideRight, subWidth));
        }

        if (showQuickBtn) {
            if (showServerBtn) {
                drawServerQuickJoinButton(painter, srvBtnRect, isLight, isOled, accent, false);
            }
            QPainterPath btnPath;
            btnPath.addRoundedRect(QRectF(btnRect), 8.0, 8.0);
            painter->fillPath(btnPath, isRunning ? QColor(0xEF, 0x44, 0x44) : accent);
            painter->setPen(Qt::NoPen);
            if (isRunning) {
                const QRectF sq(btnRect.center().x() - 4.5, btnRect.center().y() - 4.5, 9.0, 9.0);
                painter->setBrush(QColor(0xFF, 0xFF, 0xFF));
                painter->drawRoundedRect(sq, 1.8, 1.8);
            } else {
                const QPointF c = QRectF(btnRect).center();
                QPolygonF tri;
                tri << QPointF(c.x() - 3.8, c.y() - 5.5) << QPointF(c.x() + 5.5, c.y()) << QPointF(c.x() - 3.8, c.y() + 5.5);
                painter->setBrush(accentText);
                painter->drawPolygon(tri);
            }
        }

        painter->restore();
        return;
    }

    // -------------------------------------------------------------------------
    // Mode 2: Large Cards (with optional banner cover + smooth dark gradient)
    // -------------------------------------------------------------------------
    QPainterPath cardPath;
    cardPath.addRoundedRect(cardRect, kCardRadius, kCardRadius);

    QPixmap coverPix;
    if (hasCover) {
        coverPix = loadCroppedCover(coverPath, cardRect.size().toSize(), m_coverCache);
    }
    const bool drawCover = !coverPix.isNull();

    if (drawCover) {
        painter->save();
        painter->setClipPath(cardPath);
        painter->drawPixmap(cardRect.toRect(), coverPix);

        // Smooth dark bottom fade so title & version are always crisp and readable
        QLinearGradient overlay(cardRect.left(), cardRect.top(), cardRect.left(), cardRect.bottom());
        overlay.setColorAt(0.0, QColor(0, 0, 0, isHovered ? 24 : 14));
        overlay.setColorAt(0.40, QColor(10, 12, 16, 108));
        overlay.setColorAt(0.74, QColor(10, 12, 16, 208));
        overlay.setColorAt(1.0, QColor(10, 12, 16, 240));
        painter->fillRect(cardRect, overlay);

        if (isSelected) {
            painter->fillRect(cardRect, QColor(accent.red(), accent.green(), accent.blue(), 26));
        }
        painter->restore();
    } else {
        painter->fillPath(cardPath, bgColor);

        // Subtle header sheen so coverless cards sit harmoniously beside banner cards
        painter->save();
        painter->setClipPath(cardPath);
        const QColor sheenTop = isLight ? QColor(0xE6, 0xEC, 0xF5, 110)
                                        : QColor(accent.red(), accent.green(), accent.blue(), isOled ? 28 : 22);
        QLinearGradient headerGrad(cardRect.left(), cardRect.top(), cardRect.left(), cardRect.top() + 50.0);
        headerGrad.setColorAt(0.0, sheenTop);
        headerGrad.setColorAt(1.0, Qt::transparent);
        painter->fillRect(QRectF(cardRect.left(), cardRect.top(), cardRect.width(), 50.0), headerGrad);
        painter->restore();
    }

    painter->setPen(QPen(borderColor, borderWidth));
    painter->drawPath(cardPath);

    // Bottom-left rounded icon well
    const int iconX = opt.rect.left() + 12;
    const int iconY = opt.rect.bottom() - kIconSize - 12;
    const QRect iconRect(iconX, iconY, kIconSize, kIconSize);

    QPainterPath iconBgPath;
    iconBgPath.addRoundedRect(QRectF(iconRect).adjusted(-2, -2, 2, 2), kIconRadius + 1, kIconRadius + 1);
    painter->fillPath(iconBgPath, drawCover ? QColor(16, 18, 24, 210)
                                            : (isLight ? QColor(0xEA, 0xEE, 0xF3) : (isOled ? QColor(0x05, 0x06, 0x08) : QColor(0x15, 0x17, 0x1B))));

    painter->save();
    QPainterPath iconClip;
    iconClip.addRoundedRect(iconRect, kIconRadius, kIconRadius);
    painter->setClipPath(iconClip);
    opt.icon.paint(painter, iconRect, Qt::AlignCenter, isEnabled ? QIcon::Normal : QIcon::Disabled);
    painter->restore();

    if (isRunning || hasProblem) {
        const QPointF dotCenter(iconRect.right() - 2, iconRect.bottom() - 2);
        painter->setPen(QPen(drawCover ? QColor(0x10, 0x12, 0x16) : bgColor, 2.5));
        painter->setBrush(isRunning ? accent : QColor(0xEF, 0x44, 0x44));
        painter->drawEllipse(dotCenter, 5.5, 5.5);
    }

    const int textLeft = iconRect.right() + 12;
    const int textRight = showQuickBtn ? ((showServerBtn ? srvBtnRect.left() : btnRect.left()) - 10) : (opt.rect.right() - 12);
    const int textWidth = qMax(20, textRight - textLeft);

    QFont titleFont = opt.font;
    titleFont.setPointSizeF(titleFont.pointSizeF() + 1.0);
    titleFont.setWeight(QFont::DemiBold);
    const QFontMetrics titleFm(titleFont);

    const QString elidedTitle = titleFm.elidedText(index.data(Qt::DisplayRole).toString(), Qt::ElideRight, textWidth);

    QFont subFont = opt.font;
    subFont.setPointSizeF(qMax(8.0, subFont.pointSizeF() - 0.5));
    const QFontMetrics subFm(subFont);
    const QString elidedSub = subFm.elidedText(subtitle, Qt::ElideRight, textWidth);

    const int totalTextH = titleFm.height() + 3 + subFm.height();
    const int textTop = iconRect.center().y() - totalTextH / 2;

    const QColor titleColor = drawCover ? QColor(0xFF, 0xFF, 0xFF) : (isLight ? QColor(0x16, 0x18, 0x1C) : QColor(0xEC, 0xF0, 0xF1));
    const QColor mutedColor = drawCover ? QColor(0xD1, 0xD5, 0xDB) : (isLight ? QColor(0x5B, 0x64, 0x72) : QColor(0x9B, 0xA3, 0xB0));
    const QColor runningColor = drawCover ? accent : (isLight ? accent.darker(120) : accent);

    painter->setFont(titleFont);
    painter->setPen(isEnabled ? titleColor : QColor(0x9C, 0xA3, 0xAF));
    painter->drawText(QRect(textLeft, textTop, textWidth, titleFm.height()), Qt::AlignLeft | Qt::AlignVCenter, elidedTitle);

    painter->setFont(subFont);
    painter->setPen(isRunning ? runningColor : (hasProblem ? QColor(0xF8, 0x71, 0x71) : mutedColor));
    painter->drawText(QRect(textLeft, textTop + titleFm.height() + 3, textWidth, subFm.height()), Qt::AlignLeft | Qt::AlignVCenter,
                      elidedSub);

    // Draw Quick Play/Stop Button
    if (showQuickBtn) {
        if (showServerBtn) {
            drawServerQuickJoinButton(painter, srvBtnRect, isLight, isOled, accent, drawCover);
        }
        QPainterPath btnPath;
        btnPath.addRoundedRect(QRectF(btnRect), 9.0, 9.0);
        const QColor btnFill = isRunning ? QColor(0xEF, 0x44, 0x44) : accent;
        painter->fillPath(btnPath, btnFill);

        if (isRunning) {
            const QRectF sq(btnRect.center().x() - 5.0, btnRect.center().y() - 5.0, 10.0, 10.0);
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(0xFF, 0xFF, 0xFF));
            painter->drawRoundedRect(sq, 2.0, 2.0);
        } else {
            const QPointF c = QRectF(btnRect).center();
            QPolygonF tri;
            tri << QPointF(c.x() - 4.5, c.y() - 6.5) << QPointF(c.x() + 6.5, c.y()) << QPointF(c.x() - 4.5, c.y() + 6.5);
            painter->setPen(Qt::NoPen);
            painter->setBrush(accentText);
            painter->drawPolygon(tri);
        }
    }

    painter->restore();
}

QSize ListViewDelegate::sizeHint([[maybe_unused]] const QStyleOptionViewItem& option, [[maybe_unused]] const QModelIndex& index) const
{
    if (m_viewMode == InstanceViewMode::CompactList) {
        return QSize(280, kCompactHeight);
    }
    return QSize(kCardWidth, kCardHeight);
}

class NoReturnTextEdit : public QTextEdit {
    Q_OBJECT
   public:
    explicit NoReturnTextEdit(QWidget* parent) : QTextEdit(parent)
    {
        setTextInteractionFlags(Qt::TextEditorInteraction);
        setHorizontalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOff);
    }
    bool event(QEvent* event) override
    {
        auto eventType = event->type();
        if (eventType == QEvent::KeyPress || eventType == QEvent::KeyRelease) {
            QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);
            auto key = keyEvent->key();
            if ((key == Qt::Key_Return || key == Qt::Key_Enter) && eventType == QEvent::KeyPress) {
                emit editingDone();
                return true;
            }
            if (key == Qt::Key_Tab) {
                return true;
            }
        }
        return QTextEdit::event(event);
    }
   signals:
    void editingDone();
};

void ListViewDelegate::updateEditorGeometry(QWidget* editor,
                                            const QStyleOptionViewItem& option,
                                            [[maybe_unused]] const QModelIndex& index) const
{
    QRect textRect = option.rect;
    if (m_viewMode == InstanceViewMode::CompactList) {
        textRect.setLeft(option.rect.left() + 12 + kCompactIconSize + 10);
        textRect.setRight(option.rect.right() - 12);
        textRect.setTop(option.rect.center().y() - 14);
        textRect.setHeight(28);
    } else {
        textRect.setLeft(option.rect.left() + 12 + kIconSize + 10);
        textRect.setRight(option.rect.right() - 12);
        textRect.setTop(option.rect.bottom() - kIconSize - 12);
        textRect.setHeight(28);
    }
    editor->setGeometry(textRect);
}

void ListViewDelegate::setEditorData(QWidget* editor, const QModelIndex& index) const
{
    auto text = index.data(Qt::EditRole).toString();
    QTextEdit* realEditor = qobject_cast<NoReturnTextEdit*>(editor);
    realEditor->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    realEditor->append(text);
    realEditor->selectAll();
    realEditor->document()->clearUndoRedoStacks();
}

void ListViewDelegate::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const
{
    QTextEdit* realEditor = qobject_cast<NoReturnTextEdit*>(editor);
    QString text = realEditor->toPlainText().trimmed();
    if (text.isEmpty()) {
        return;
    }
    const auto before = model->data(index).toString();
    if (model->setData(index, text)) {
        emit textChanged(before, model->data(index).toString());
    }
}

QWidget* ListViewDelegate::createEditor(QWidget* parent,
                                        [[maybe_unused]] const QStyleOptionViewItem& option,
                                        [[maybe_unused]] const QModelIndex& index) const
{
    auto editor = new NoReturnTextEdit(parent);
    connect(editor, &NoReturnTextEdit::editingDone, this, &ListViewDelegate::editingDone);
    return editor;
}

void ListViewDelegate::editingDone()
{
    NoReturnTextEdit* editor = qobject_cast<NoReturnTextEdit*>(sender());
    emit commitData(editor);
    emit closeEditor(editor);
}

#include "InstanceDelegate.moc"
