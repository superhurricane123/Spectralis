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
#include <QFontMetrics>
#include <QIcon>
#include <QKeyEvent>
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
constexpr int kCardWidth = 248;
constexpr int kCardHeight = 84;
constexpr int kCardRadius = 12;
constexpr int kIconSize = 48;
constexpr int kIconRadius = 10;
constexpr int kPlayBtnSize = 34;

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

QRect ListViewDelegate::playButtonRect(const QRect& cardRect)
{
    const int x = cardRect.right() - kPlayBtnSize - 12;
    const int y = cardRect.center().y() - kPlayBtnSize / 2;
    return QRect(x, y, kPlayBtnSize, kPlayBtnSize);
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
    const bool isRunning = instance && instance->isRunning();
    const bool hasProblem = instance && (instance->hasCrashed() || instance->hasVersionBroken());

    const QRectF cardRect = QRectF(opt.rect).adjusted(1.5, 1.5, -1.5, -1.5);
    const bool isLight = opt.palette.color(QPalette::Window).lightness() > 128;
    const bool isOled = !isLight && opt.palette.color(QPalette::Window).lightness() <= 6;
    const QColor paletteHighlight = opt.palette.color(QPalette::Highlight);
    const QColor accent = paletteHighlight.isValid() ? paletteHighlight : SpectralisTheme::resolveAccentColor();
    const QColor accentText = SpectralisTheme::contrastTextColor(accent);

    // Card surface & border (adapts cleanly to dark, OLED, and light themes)
    QColor bgColor = isLight ? QColor(0xFF, 0xFF, 0xFF) : (isOled ? QColor(0x0D, 0x0F, 0x13) : QColor(0x1E, 0x21, 0x27));
    QColor borderColor = isLight ? QColor(0xD5, 0xDB, 0xE4) : (isOled ? QColor(0x22, 0x26, 0x30) : QColor(0x2D, 0x31, 0x3A));
    qreal borderWidth = 1.0;

    if (isSelected) {
        bgColor = SpectralisTheme::blendColors(bgColor, accent, isHovered ? (isLight ? 0.16 : 0.22) : (isLight ? 0.10 : 0.15));
        borderColor = accent;
        borderWidth = 1.5;
    } else if (isHovered) {
        bgColor = isLight ? QColor(0xF8, 0xFA, 0xFC) : (isOled ? QColor(0x16, 0x19, 0x20) : QColor(0x26, 0x2A, 0x32));
        borderColor = isLight ? QColor(0x94, 0xA3, 0xB8) : (isOled ? QColor(0x34, 0x3A, 0x48) : QColor(0x41, 0x47, 0x54));
    }

    QPainterPath cardPath;
    cardPath.addRoundedRect(cardRect, kCardRadius, kCardRadius);
    painter->fillPath(cardPath, bgColor);
    painter->setPen(QPen(borderColor, borderWidth));
    painter->drawPath(cardPath);

    // Left rounded icon well
    const int iconX = opt.rect.left() + 14;
    const int iconY = opt.rect.center().y() - kIconSize / 2;
    const QRect iconRect(iconX, iconY, kIconSize, kIconSize);

    QPainterPath iconBgPath;
    iconBgPath.addRoundedRect(QRectF(iconRect).adjusted(-2, -2, 2, 2), kIconRadius + 1, kIconRadius + 1);
    painter->fillPath(iconBgPath, isLight ? QColor(0xEA, 0xEE, 0xF3) : (isOled ? QColor(0x05, 0x06, 0x08) : QColor(0x15, 0x17, 0x1B)));

    painter->save();
    QPainterPath iconClip;
    iconClip.addRoundedRect(iconRect, kIconRadius, kIconRadius);
    painter->setClipPath(iconClip);
    QIcon::Mode iconMode = isEnabled ? QIcon::Normal : QIcon::Disabled;
    opt.icon.paint(painter, iconRect, Qt::AlignCenter, iconMode);
    painter->restore();

    // Subtle status dot on icon bottom-right when running or errored
    if (isRunning || hasProblem) {
        const QPointF dotCenter(iconRect.right() - 2, iconRect.bottom() - 2);
        painter->setPen(QPen(bgColor, 2.5));
        painter->setBrush(isRunning ? accent : QColor(0xEF, 0x44, 0x44));
        painter->drawEllipse(dotCenter, 5.5, 5.5);
    }

    // Quick Play/Stop action button on hover, selection, or when running
    const bool showQuickBtn = isHovered || isSelected || isRunning;
    const QRect btnRect = playButtonRect(opt.rect);

    const int textLeft = iconRect.right() + 14;
    const int textRight = showQuickBtn ? (btnRect.left() - 10) : (opt.rect.right() - 14);
    const int textWidth = qMax(20, textRight - textLeft);

    // Instance Title
    QFont titleFont = opt.font;
    titleFont.setPointSizeF(titleFont.pointSizeF() + 1.0);
    titleFont.setWeight(QFont::DemiBold);
    const QFontMetrics titleFm(titleFont);

    const QString rawTitle = index.data(Qt::DisplayRole).toString();
    const QString elidedTitle = titleFm.elidedText(rawTitle, Qt::ElideRight, textWidth);

    // Subtitle (Minecraft version + loader, or Running status)
    QFont subFont = opt.font;
    subFont.setPointSizeF(qMax(8.0, subFont.pointSizeF() - 0.5));
    const QFontMetrics subFm(subFont);

    QString subtitle = buildInstanceSubtitle(instance);
    if (isRunning) {
        subtitle = subtitle.isEmpty() ? tr("Running") : QStringLiteral("%1 • %2").arg(tr("Running"), subtitle);
    }
    const QString elidedSub = subFm.elidedText(subtitle, Qt::ElideRight, textWidth);

    const int totalTextH = titleFm.height() + 4 + subFm.height();
    const int textTop = opt.rect.center().y() - totalTextH / 2;

    painter->setFont(titleFont);
    const QColor titleColor = isLight ? QColor(0x16, 0x18, 0x1C) : QColor(0xEC, 0xF0, 0xF1);
    const QColor mutedColor = isLight ? QColor(0x5B, 0x64, 0x72) : QColor(0x9B, 0xA3, 0xB0);
    const QColor runningColor = isLight ? accent.darker(120) : accent;
    painter->setPen(isEnabled ? titleColor : QColor(0x6B, 0x72, 0x80));
    painter->drawText(QRect(textLeft, textTop, textWidth, titleFm.height()), Qt::AlignLeft | Qt::AlignVCenter, elidedTitle);

    painter->setFont(subFont);
    painter->setPen(isRunning ? runningColor : (hasProblem ? QColor(0xDC, 0x26, 0x26) : mutedColor));
    painter->drawText(QRect(textLeft, textTop + titleFm.height() + 4, textWidth, subFm.height()), Qt::AlignLeft | Qt::AlignVCenter,
                      elidedSub);

    // Draw Quick Play/Stop Button
    if (showQuickBtn) {
        QPainterPath btnPath;
        btnPath.addRoundedRect(QRectF(btnRect), 9.0, 9.0);
        const QColor btnFill = isRunning ? QColor(0xEF, 0x44, 0x44) : accent;
        painter->fillPath(btnPath, btnFill);

        if (isRunning) {
            // Crisp white Stop square
            const QRectF sq(btnRect.center().x() - 5.0, btnRect.center().y() - 5.0, 10.0, 10.0);
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(0xFF, 0xFF, 0xFF));
            painter->drawRoundedRect(sq, 2.0, 2.0);
        } else {
            // Contrasting Play triangle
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
    textRect.adjust(14 + kIconSize + 10, 14, -14, -26);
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
