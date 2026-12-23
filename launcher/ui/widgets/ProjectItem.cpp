#include "ProjectItem.h"

#include <QApplication>
#include <QFontMetrics>
#include <QIcon>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include "Common.h"
#include "ui/themes/SpectralisTheme.h"

ProjectItemDelegate::ProjectItemDelegate(QWidget* parent) : QStyledItemDelegate(parent) {}

QSize ProjectItemDelegate::sizeHint(const QStyleOptionViewItem& option, [[maybe_unused]] const QModelIndex& index) const
{
    QFont titleFont = option.font;
    titleFont.setPointSizeF(titleFont.pointSizeF() + 1.5);
    titleFont.setWeight(QFont::DemiBold);
    const int titleH = QFontMetrics(titleFont).height();
    const int descH = QFontMetrics(option.font).height();
    const int needed = titleH + descH * 2 + 28;
    return QSize(option.rect.width(), qMax(82, needed));
}

void ProjectItemDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);

    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);

    const bool isInstalled = index.data(UserDataTypes::INSTALLED).toBool();
    const bool isChecked = opt.checkState == Qt::Checked;
    const bool isSelected = (option.state & QStyle::State_Selected);
    const bool isHovered = (option.state & QStyle::State_MouseOver);

    const QStyle* style = opt.widget == nullptr ? QApplication::style() : opt.widget->style();

    // Card outer bounds with vertical spacing between items
    const QRect cardRect = opt.rect.adjusted(4, 3, -4, -3);
    const bool isLight = opt.palette.color(QPalette::Window).lightness() > 128;
    const bool isOled = !isLight && opt.palette.color(QPalette::Window).lightness() <= 6;
    const QColor paletteHighlight = opt.palette.color(QPalette::Highlight);
    const QColor accent = paletteHighlight.isValid() ? paletteHighlight : SpectralisTheme::resolveAccentColor();

    QColor bgColor = isLight ? QColor(0xFF, 0xFF, 0xFF) : (isOled ? QColor(0x0D, 0x0F, 0x13) : QColor(0x1E, 0x21, 0x27));
    QColor borderColor = isLight ? QColor(0xD5, 0xDB, 0xE4) : (isOled ? QColor(0x22, 0x26, 0x30) : QColor(0x2D, 0x31, 0x3A));
    qreal borderWidth = 1.0;

    if (isSelected) {
        bgColor = SpectralisTheme::blendColors(bgColor, accent, isHovered ? (isLight ? 0.16 : 0.22) : (isLight ? 0.10 : 0.15));
        borderColor = accent;
        borderWidth = 1.5;
    } else if (isChecked) {
        bgColor = SpectralisTheme::blendColors(bgColor, accent, isLight ? 0.10 : 0.14);
        borderColor = accent;
    } else if (isHovered) {
        bgColor = isLight ? QColor(0xF8, 0xFA, 0xFC) : (isOled ? QColor(0x16, 0x19, 0x20) : QColor(0x26, 0x2A, 0x32));
        borderColor = isLight ? QColor(0x94, 0xA3, 0xB8) : (isOled ? QColor(0x34, 0x3A, 0x48) : QColor(0x41, 0x47, 0x54));
    }

    QPainterPath cardPath;
    cardPath.addRoundedRect(QRectF(cardRect), 10.0, 10.0);
    painter->fillPath(cardPath, bgColor);
    painter->setPen(QPen(borderColor, borderWidth));
    painter->drawPath(cardPath);

    QRect contentRect = cardRect.adjusted(10, 8, -12, -8);

    if (opt.features & QStyleOptionViewItem::HasCheckIndicator) {
        QStyleOptionViewItem checkboxOpt = makeCheckboxStyleOption(opt, style);
        style->drawPrimitive(QStyle::PE_IndicatorItemViewItemCheck, &checkboxOpt, painter, opt.widget);
        contentRect.setLeft(checkboxOpt.rect.right() + 10);
    }

    if (!isSelected && !isChecked && isInstalled) {
        painter->setOpacity(0.55);
    }

    // Rounded icon container
    const int iconSize = qMin(48, qMax(32, contentRect.height() - 4));
    const QRect iconRect(contentRect.left(), contentRect.center().y() - iconSize / 2, iconSize, iconSize);

    QPainterPath iconBg;
    iconBg.addRoundedRect(QRectF(iconRect).adjusted(-1, -1, 1, 1), 9.0, 9.0);
    painter->fillPath(iconBg, isLight ? QColor(0xEA, 0xEE, 0xF3) : (isOled ? QColor(0x05, 0x06, 0x08) : QColor(0x15, 0x17, 0x1B)));

    if (!opt.icon.isNull() && iconSize > 0) {
        painter->save();
        QPainterPath clipPath;
        clipPath.addRoundedRect(iconRect, 8.0, 8.0);
        painter->setClipPath(clipPath);
        opt.icon.paint(painter, iconRect, Qt::AlignCenter);
        painter->restore();
    }

    const int textLeft = iconRect.right() + 12;
    const int remainingWidth = qMax(40, contentRect.right() - textLeft);

    // Title + optional [Installed] pill badge
    QFont titleFont = opt.font;
    titleFont.setPointSizeF(titleFont.pointSizeF() + 1.5);
    titleFont.setWeight(QFont::DemiBold);
    const QFontMetrics titleFm(titleFont);

    const QString titleRaw = index.data(UserDataTypes::TITLE).toString();
    int badgeReserve = 0;
    QString badgeText;
    QFont badgeFont = opt.font;
    badgeFont.setPointSizeF(qMax(8.0, opt.font.pointSizeF() - 1.0));
    badgeFont.setWeight(QFont::DemiBold);
    const QFontMetrics badgeFm(badgeFont);

    if (isInstalled) {
        badgeText = tr("Installed");
        badgeReserve = badgeFm.horizontalAdvance(badgeText) + 22;
    }

    const QString elidedTitle = titleFm.elidedText(titleRaw, Qt::ElideRight, qMax(20, remainingWidth - badgeReserve));
    const QRect titleRect(textLeft, contentRect.top(), qMax(20, remainingWidth - badgeReserve), titleFm.height());

    painter->setFont(titleFont);
    painter->setPen(isLight ? QColor(0x16, 0x18, 0x1C) : QColor(0xEC, 0xF0, 0xF1));
    painter->drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter, elidedTitle);

    if (isInstalled) {
        const int badgeW = badgeFm.horizontalAdvance(badgeText) + 14;
        const int badgeH = badgeFm.height() + 4;
        const QRect badgeRect(contentRect.right() - badgeW, titleRect.center().y() - badgeH / 2, badgeW, badgeH);
        QPainterPath badgePath;
        badgePath.addRoundedRect(QRectF(badgeRect), 6.0, 6.0);
        painter->fillPath(badgePath, SpectralisTheme::blendColors(bgColor, accent, 0.18));
        painter->setPen(QPen(accent, 1.0));
        painter->drawPath(badgePath);
        painter->setFont(badgeFont);
        painter->setPen(isLight ? accent.darker(125) : accent);
        painter->drawText(badgeRect, Qt::AlignCenter, badgeText);
    }

    // Two-line muted description
    {
        QString description = index.data(UserDataTypes::DESCRIPTION).toString().simplified();
        QTextLayout textLayout(description, opt.font);
        qreal height = 0;
        auto cutText = viewItemTextLayout(textLayout, remainingWidth, height);

        QString finalDesc;
        int numLines = 1;
        if (!cutText.isEmpty()) {
            finalDesc = cutText.first().second;
            const int availDescH = contentRect.bottom() - (titleRect.bottom() + 4);
            if (cutText.size() > 1) {
                if (availDescH < opt.fontMetrics.height() * 2) {
                    finalDesc = opt.fontMetrics.elidedText(finalDesc, Qt::ElideRight, remainingWidth);
                } else {
                    if (cutText.size() > 2) {
                        finalDesc += opt.fontMetrics.elidedText(cutText.at(1).second, Qt::ElideRight, remainingWidth);
                    } else {
                        finalDesc += cutText.at(1).second;
                    }
                    numLines = 2;
                }
            }
        }

        const int descTop = titleRect.bottom() + 4;
        const QRect descRect(textLeft, descTop, remainingWidth, qMin(numLines * opt.fontMetrics.height() + 2, qMax(14, contentRect.bottom() - descTop)));
        painter->setFont(opt.font);
        painter->setPen(isLight ? QColor(0x5B, 0x64, 0x72) : QColor(0x9B, 0xA3, 0xB0));
        painter->drawText(descRect, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, finalDesc);
    }

    painter->restore();
}

bool ProjectItemDelegate::editorEvent(QEvent* event,
                                      [[maybe_unused]] QAbstractItemModel* model,
                                      const QStyleOptionViewItem& option,
                                      const QModelIndex& index)
{
    if (!(event->type() == QEvent::MouseButtonRelease || event->type() == QEvent::MouseButtonPress ||
          event->type() == QEvent::MouseButtonDblClick))
        return false;

    auto* mouseEvent = static_cast<QMouseEvent*>(event);

    if (mouseEvent->button() != Qt::LeftButton)
        return false;

    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);

    const QStyle* style = opt.widget == nullptr ? QApplication::style() : opt.widget->style();
    const QStyleOptionViewItem checkboxOpt = makeCheckboxStyleOption(opt, style);

    if (!checkboxOpt.rect.contains(mouseEvent->pos().x(), mouseEvent->pos().y()))
        return false;

    if (event->type() != QEvent::MouseButtonRelease)
        return true;

    emit checkboxClicked(index);
    return true;
}

QStyleOptionViewItem ProjectItemDelegate::makeCheckboxStyleOption(const QStyleOptionViewItem& opt, const QStyle* style) const
{
    QStyleOptionViewItem checkboxOpt = opt;
    checkboxOpt.state &= ~QStyle::State_HasFocus;

    if (checkboxOpt.checkState == Qt::Checked)
        checkboxOpt.state |= QStyle::State_On;
    else
        checkboxOpt.state |= QStyle::State_Off;

    const QRect cardRect = opt.rect.adjusted(4, 3, -4, -3);
    const QRect checkboxRect = style->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &checkboxOpt, opt.widget);
    checkboxOpt.rect = QRect(cardRect.left() + 10, cardRect.center().y() - checkboxRect.height() / 2, checkboxRect.width(),
                             checkboxRect.height());

    return checkboxOpt;
}
