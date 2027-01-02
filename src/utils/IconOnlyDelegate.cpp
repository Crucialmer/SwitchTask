#include "utils/IconOnlyDelegate.h"
#include "utils/CoreLogic.h"
#include "utils/Util.h"
#include "widget.h"
#include <QFontMetrics>
#include <QPen>

namespace {
void drawHighlightedText(QPainter* painter,
                         const QRect& rect,
                         const QString& rawText,
                         const QFont& baseFont,
                         const QColor& baseColor,
                         const QColor& matchColor,
                         const QString& query) {
    if (rect.width() <= 2 || rawText.isEmpty())
        return;

    QString cleanText = rawText;
    if (cleanText.contains(QLatin1Char('\r')) || cleanText.contains(QLatin1Char('\n'))) {
        cleanText.replace(QLatin1Char('\r'), QLatin1Char(' '));
        cleanText.replace(QLatin1Char('\n'), QLatin1Char(' '));
    }

    constexpr int kTextFlags = Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine;
    const QFontMetrics baseFm(baseFont);
    const QString elided = baseFm.elidedText(cleanText, Qt::ElideRight, rect.width());
    if (query.trimmed().isEmpty()) {
        painter->setFont(baseFont);
        painter->setPen(baseColor);
        painter->drawText(rect, kTextFlags, elided);
        return;
    }

    const auto spans = CoreLogic::findMatchSpans(elided, query);
    if (spans.isEmpty()) {
        QColor dimmed = baseColor;
        dimmed.setAlpha(qRound(dimmed.alpha() * 0.85));
        painter->setFont(baseFont);
        painter->setPen(dimmed);
        painter->drawText(rect, kTextFlags, elided);
        return;
    }

    QFont normalFont = baseFont;
    normalFont.setWeight(QFont::Normal);
    const QFontMetrics normalFm(normalFont);

    QFont boldFont = baseFont;
    boldFont.setWeight(QFont::Bold);
    const QFontMetrics boldFm(boldFont);

    painter->save();
    painter->setClipRect(rect);
    int x = rect.left();
    int pos = 0;
    const int total = static_cast<int>(elided.size());
    for (const auto& sp : spans) {
        if (sp.start > pos) {
            const QString seg = elided.mid(pos, sp.start - pos);
            QColor muted = baseColor;
            muted.setAlpha(qRound(muted.alpha() * 0.72));
            painter->setFont(normalFont);
            painter->setPen(muted);
            painter->drawText(QRect(x, rect.top(), rect.right() - x + 4, rect.height()), kTextFlags, seg);
            x += normalFm.horizontalAdvance(seg);
        }
        const QString matchSeg = elided.mid(sp.start, sp.length);
        painter->setFont(boldFont);
        painter->setPen(matchColor);
        painter->drawText(QRect(x, rect.top(), rect.right() - x + 4, rect.height()), kTextFlags, matchSeg);
        x += boldFm.horizontalAdvance(matchSeg);
        pos = sp.start + sp.length;
        if (x > rect.right())
            break;
    }
    if (pos < total && x <= rect.right()) {
        const QString tail = elided.mid(pos);
        QColor muted = baseColor;
        muted.setAlpha(qRound(muted.alpha() * 0.72));
        painter->setFont(normalFont);
        painter->setPen(muted);
        painter->drawText(QRect(x, rect.top(), rect.right() - x + 4, rect.height()), kTextFlags, tail);
    }
    painter->restore();
}
} // namespace

// 方圆角（squircle）路径由 Util::squirclePath 提供（归一化尺寸缓存；超椭圆指数 n=5）

QSize IconOnlyDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const {
    Q_UNUSED(option);
    Q_UNUSED(index);
    if (m_layout == LayoutPillCards || m_layout == LayoutThumbCards) {
        return QSize(m_cardW, m_cardH);
    }
    return QSize(m_gridCell, m_gridCell);
}

void IconOnlyDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);

    const bool isSelected = (option.state & QStyle::State_Selected);
    const auto info = index.data(Qt::UserRole).value<WindowInfo>();
    const bool isMinimized = info.isMinimized;
    const bool isOtherDesktop = info.isOnOtherDesktop;

    // 统一基准 UI 字体：彻底隔离数字键帽的等宽字体，杜绝前 9 行中文回落宋体/基线错位
    QFont uiFont = option.font;
    uiFont.setFamilies({
        QStringLiteral("Segoe UI Variable Text"),
        QStringLiteral("Microsoft YaHei UI"),
        QStringLiteral("Microsoft YaHei"),
        QStringLiteral("Segoe UI")
    });

    auto paintKeycap = [&](int rightLimit, qreal centerY, int capDim) -> int {
        if (index.row() < 0 || index.row() >= 9)
            return rightLimit;
        const QRectF capRect(rightLimit - capDim, centerY - capDim * 0.5, capDim, capDim);
        const QPainterPath capPath = Util::continuousRoundedRectPath(capRect, 5.0);
        const QColor capBorder = isSelected
            ? (m_isDark ? QColor(190, 224, 255, 96) : QColor(0, 122, 255, 82))
            : (m_isDark ? QColor(255, 255, 255, 30) : QColor(0, 0, 0, 20));
        const QColor capFill = isSelected
            ? (m_isDark ? QColor(162, 210, 255, 38) : QColor(0, 122, 255, 24))
            : (m_isDark ? QColor(255, 255, 255, 12) : QColor(0, 0, 0, 8));
        const QColor capText = isSelected
            ? (m_isDark ? QColor(255, 255, 255, 255) : QColor(0x00, 0x5E, 0xC4, 255))
            : (m_isDark ? QColor(235, 240, 248, 145) : QColor(52, 56, 64, 140));
        painter->setPen(QPen(capBorder, 1.0));
        painter->setBrush(capFill);
        painter->drawPath(capPath);

        QFont capFont;
        capFont.setFamilies({QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas"), QStringLiteral("Segoe UI Variable Text")});
        capFont.setPixelSize(capDim <= 16 ? 9 : 10);
        capFont.setWeight(isSelected ? QFont::Bold : QFont::Normal);
        painter->setFont(capFont);
        painter->setPen(capText);
        painter->drawText(capRect, Qt::AlignCenter, QString::number(index.row() + 1));
        return static_cast<int>(capRect.left()) - 6;
    };

    if (m_layout == LayoutPillCards) {
        const bool isCompact = (m_cardH <= 32);
        const qreal cornerR = isCompact ? 7.0 : 10.0;
        const QRectF cardRect = QRectF(option.rect).adjusted(3.0, 2.5, -3.0, -2.5);

        // 非选中态渲染温润内容层玻璃微卡，使多列胶囊呈现整齐清晰的 macOS 26 卡片秩序
        if (!isSelected) {
            const QPainterPath cardPath = Util::continuousRoundedRectPath(cardRect, cornerR);
            const bool hovered = (option.state & QStyle::State_MouseOver);
            const QColor fill = hovered
                ? hoverColor
                : (m_isDark ? QColor(255, 255, 255, 13) : QColor(255, 255, 255, 128));
            const QColor stroke = hovered
                ? (hoverStrokeColor.alpha() > 0 ? hoverStrokeColor : (m_isDark ? QColor(255, 255, 255, 42) : QColor(0, 0, 0, 26)))
                : (m_isDark ? QColor(255, 255, 255, 24) : QColor(0, 0, 0, 18));
            painter->setBrush(fill);
            painter->setPen(QPen(stroke, 1.0));
            painter->drawPath(cardPath);
        }

        // 左侧图标（预留 3px 蓝光锚点余量）
        const int leftPad = isCompact ? 11 : 12;
        const int iconDim = m_cardIconDim;
        QRect iconRect(static_cast<int>(cardRect.left()) + leftPad,
                       static_cast<int>(cardRect.center().y()) - iconDim / 2,
                       iconDim, iconDim);
        auto icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
        if (!icon.isNull()) {
            if (isMinimized)
                painter->setOpacity(isSelected ? 0.88 : 0.68);
            icon.paint(painter, iconRect);
            painter->setOpacity(1.0);
        }

        int rightLimit = static_cast<int>(cardRect.right()) - (isCompact ? 6 : 8);
        rightLimit = paintKeycap(rightLimit, cardRect.center().y(), isCompact ? 16 : 18);

        // 克制状态指示点（窄胶囊不堆文字胶囊，保持呼吸感）
        auto drawDot = [&](const QColor& col) {
            if (rightLimit - 10 < iconRect.right() + 36)
                return;
            painter->setPen(Qt::NoPen);
            painter->setBrush(col);
            painter->drawEllipse(QPointF(rightLimit - 3.5, cardRect.center().y()), 2.5, 2.5);
            rightLimit -= 10;
        };
        if (isOtherDesktop)
            drawDot(QColor(0x0A, 0x84, 0xFF));
        if (isMinimized)
            drawDot(m_isDark ? QColor(255, 255, 255, 165) : QColor(0, 0, 0, 110));

        const int textLeft = iconRect.right() + (isCompact ? 7 : 9);
        const int textW = qMax(0, rightLimit - textLeft);
        if (textW > 8) {
            const QString titleText = info.title.isEmpty() ? info.appName : info.title;
            const QColor titleColor = isSelected
                ? (m_isDark ? QColor(255, 255, 255, 255) : QColor(15, 23, 42, 255))
                : (m_isDark ? QColor(230, 236, 246, 204) : QColor(32, 36, 44, 204));
            const QColor matchColor = isSelected
                ? (m_isDark ? QColor(0x7C, 0xC8, 0xFF, 255) : QColor(0x00, 0x5E, 0xC4, 255))
                : (m_isDark ? QColor(0x64, 0xD2, 0xFF, 255) : QColor(0x00, 0x7A, 0xFF, 255));

            QFont titleFont = uiFont;
            titleFont.setPixelSize(isCompact ? 12 : 13);
            titleFont.setWeight(QFont::Bold);
            const QRect titleRect(textLeft, static_cast<int>(cardRect.top()), textW, static_cast<int>(cardRect.height()));
            drawHighlightedText(painter, titleRect, titleText, titleFont, titleColor, matchColor, m_searchQuery);
        }

        painter->restore();
        return;
    }

    if (m_layout == LayoutThumbCards) {
        // macOS 26 同心实时缩略图卡片：外面板 r=24, 间距 12 -> 卡片 r=12, 缩略图内井 r=7
        const QRectF cardRect = QRectF(option.rect).adjusted(5.0, 5.0, -5.0, -5.0);
        const QPainterPath cardPath = Util::continuousRoundedRectPath(cardRect, 12.0);
        if (!isSelected) {
            const bool hovered = (option.state & QStyle::State_MouseOver);
            const QColor fill = hovered
                ? (m_isDark ? QColor(255, 255, 255, 26) : QColor(255, 255, 255, 200))
                : (m_isDark ? QColor(255, 255, 255, 15) : QColor(255, 255, 255, 145));
            const QColor stroke = hovered
                ? (m_isDark ? QColor(255, 255, 255, 58) : QColor(0, 0, 0, 32))
                : (m_isDark ? QColor(255, 255, 255, 28) : QColor(0, 0, 0, 20));
            painter->setBrush(fill);
            painter->setPen(QPen(stroke, 1.0));
            painter->drawPath(cardPath);
        }

        // 卡片顶栏（三档随卡片尺寸自适应）：大卡 36/18/14px、中卡 32/16/13px、密集卡 26/14/12px
        const bool isLargeCard = (m_cardHeaderH >= 35);
        const bool isMediumCard = (!isLargeCard && m_cardHeaderH >= 30);
        const int iconDim = isLargeCard ? 18 : (isMediumCard ? 16 : 14);
        const int leftPad = isLargeCard ? 10 : (isMediumCard ? 8 : 7);
        const int rightPad = isLargeCard ? 8 : (isMediumCard ? 7 : 6);
        const int keycapDim = isLargeCard ? 18 : (isMediumCard ? 16 : 15);
        const int iconTextGap = isLargeCard ? 7 : (isMediumCard ? 6 : 5);
        const int titlePx = isLargeCard ? 14 : (isMediumCard ? 13 : 12);

        const qreal hdrTop = cardRect.top();
        const qreal hdrMidY = hdrTop + m_cardHeaderH * 0.5;

        // 卡片内凹缩略图井（与 Widget::syncCardThumbnails 像素严格对齐）
        const QRectF wellRect(cardRect.left() + 5.0,
                              cardRect.top() + m_cardHeaderH + 2.0,
                              cardRect.width() - 10.0,
                              cardRect.height() - m_cardHeaderH - 7.0);

        // 判定是否启用左下角浮空毛玻璃大图标角标（条件与 syncCardThumbnails 严格一致）
        const int badgePlinth = isLargeCard ? 40 : 32;
        const int badgeInset = isLargeCard ? 8 : 6;
        const bool noThumb = !m_thumbEnabled || m_noThumbHwnds.contains(info.hwnd);
        const bool hasFloatingBadge = !noThumb && m_cardHeaderH >= 30 &&
            (wellRect.width() - 4.0 >= badgePlinth + badgeInset * 2 + 12) &&
            (wellRect.height() - 4.0 >= badgePlinth + badgeInset * 2 + 12);

        // 方案 B：顶栏品牌主色微光氛围 + 左侧分组锚点竖条（相邻同软件自然成块）
        const bool hasAccent = info.appAccent.isValid();
        if (hasAccent) {
            painter->save();
            painter->setClipPath(cardPath);
            const QRectF hdrWashRect(cardRect.left(), cardRect.top(), cardRect.width(), m_cardHeaderH);
            QLinearGradient wash(cardRect.left(), cardRect.top(),
                                 cardRect.left() + cardRect.width() * 0.68, cardRect.top());
            QColor washStart = info.appAccent;
            washStart.setAlpha(isSelected ? (m_isDark ? 34 : 26) : (m_isDark ? 48 : 34));
            QColor washEnd = info.appAccent;
            washEnd.setAlpha(0);
            wash.setColorAt(0.0, washStart);
            wash.setColorAt(1.0, washEnd);
            painter->setPen(Qt::NoPen);
            painter->setBrush(wash);
            painter->drawRect(hdrWashRect);
            painter->restore();

            const qreal pillH = qBound<qreal>(10.0, m_cardHeaderH * 0.48, 18.0);
            const QRectF pillRect(cardRect.left() + 5.0, hdrMidY - pillH * 0.5, 3.0, pillH);
            QColor pillCol = info.appAccent;
            pillCol.setAlpha((isSelected || info.isGroupStart) ? 235 : 150);
            painter->setPen(Qt::NoPen);
            painter->setBrush(pillCol);
            painter->drawRoundedRect(pillRect, 1.5, 1.5);
        }

        auto icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
        int textLeft = static_cast<int>(cardRect.left()) + (hasAccent ? 13 : leftPad);
        int iconRightForDot = textLeft;
        if (!hasFloatingBadge) {
            const int iconLeftOffset = leftPad + (hasAccent ? 5 : 0);
            QRect hdrIconRect(static_cast<int>(cardRect.left()) + iconLeftOffset,
                              static_cast<int>(hdrMidY) - iconDim / 2,
                              iconDim, iconDim);
            if (!icon.isNull()) {
                icon.paint(painter, hdrIconRect);
            }
            textLeft = hdrIconRect.right() + iconTextGap;
            iconRightForDot = hdrIconRect.right();
        }

        int rightLimit = static_cast<int>(cardRect.right()) - rightPad;
        rightLimit = paintKeycap(rightLimit, hdrMidY, keycapDim);

        auto drawHdrDot = [&](const QColor& col) {
            if (rightLimit - 10 < iconRightForDot + 28)
                return;
            painter->setPen(Qt::NoPen);
            painter->setBrush(col);
            painter->drawEllipse(QPointF(rightLimit - 3.5, hdrMidY), 2.5, 2.5);
            rightLimit -= 10;
        };
        if (isOtherDesktop)
            drawHdrDot(QColor(0x0A, 0x84, 0xFF));
        if (isMinimized)
            drawHdrDot(m_isDark ? QColor(255, 255, 255, 165) : QColor(0, 0, 0, 110));

        const int textW = qMax(0, rightLimit - textLeft);
        if (textW > 6) {
            const QString titleText = info.title.isEmpty() ? info.appName : info.title;
            const QColor titleColor = isSelected
                ? (m_isDark ? QColor(255, 255, 255, 255) : QColor(15, 23, 42, 255))
                : (m_isDark ? QColor(230, 236, 246, 204) : QColor(32, 36, 44, 204));
            const QColor matchColor = isSelected
                ? (m_isDark ? QColor(0x7C, 0xC8, 0xFF, 255) : QColor(0x00, 0x5E, 0xC4, 255))
                : (m_isDark ? QColor(0x64, 0xD2, 0xFF, 255) : QColor(0x00, 0x7A, 0xFF, 255));
            QFont titleFont = uiFont;
            titleFont.setPixelSize(titlePx);
            titleFont.setWeight(QFont::Bold);
            const QRect titleRect(textLeft, static_cast<int>(hdrTop), textW, m_cardHeaderH);
            drawHighlightedText(painter, titleRect, titleText, titleFont, titleColor, matchColor, m_searchQuery);
        }

        if (wellRect.width() > 16.0 && wellRect.height() > 16.0) {
            const QPainterPath wellPath = Util::continuousRoundedRectPath(wellRect, 7.0);
            painter->setBrush(m_isDark ? QColor(0, 0, 0, 74) : QColor(15, 23, 42, 18));
            painter->setPen(QPen(m_isDark ? QColor(255, 255, 255, 22) : QColor(0, 0, 0, 16), 1.0));
            painter->drawPath(wellPath);

            // 居中兜底应用图标（仅在关闭缩略图或 DWM 无缓存画面时呈现；Win+D 最小化窗口有缓存画面则照常展示）
            if (!icon.isNull() && noThumb) {
                const int bigDim = qBound(24, static_cast<int>(qMin(wellRect.width(), wellRect.height()) * 0.40), 48);
                QRect bigRect(0, 0, bigDim, bigDim);
                bigRect.moveCenter(wellRect.center().toPoint());
                painter->setOpacity(isMinimized ? 0.56 : 0.85);
                icon.paint(painter, bigRect);
                painter->setOpacity(1.0);
            }
        }

        painter->restore();
        return;
    }

    // --- 经典图标网格模式 (LayoutGrid) ---
    // 非选中项悬停态：轻通透玻璃底 + 极细边缘光（选中态由 Widget 底层平滑滑动聚光透镜统一绘制）
    if (!isSelected && (option.state & QStyle::State_MouseOver)) {
        const QRectF hoverRect = QRectF(option.rect).adjusted(1.5, 1.5, -1.5, -1.5);
        const QPainterPath hoverPath = Util::squirclePath(hoverRect);
        painter->setBrush(hoverColor);
        painter->setPen(hoverStrokeColor.alpha() > 0 ? QPen(hoverStrokeColor, 1.0) : Qt::NoPen);
        painter->drawPath(hoverPath);
    }

    // 居中绘制图标：macOS 原则——图标保持 1:1 原生像素绝对清晰锐利
    auto icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
    if (!icon.isNull()) {
        QRect iconRect{{}, option.decorationSize}; // QListWidget::iconSize()
        iconRect.moveCenter(option.rect.center());
        if (isMinimized) {
            painter->setOpacity(isSelected ? 0.85 : 0.68);
        }
        icon.paint(painter, iconRect);
        painter->setOpacity(1.0);
    }

    // 最小化窗口状态微点：于单元格底部居中绘制克制的 4px 磨砂指示点，方便同应用多窗口区分状态
    if (isMinimized) {
        const QPointF dotCenter(option.rect.center().x(), option.rect.bottom() - 4.0);
        const QColor dotColor = isSelected
            ? (m_isDark ? QColor(255, 255, 255, 230) : QColor(20, 48, 84, 210))
            : (m_isDark ? QColor(255, 255, 255, 130) : QColor(0, 0, 0, 100));
        painter->setPen(Qt::NoPen);
        painter->setBrush(dotColor);
        painter->drawEllipse(dotCenter, 2.0, 2.0);
    }

    // 跨虚拟桌面指示点：右下角克制的 4.5px Apple 蓝圆点 + 细亮描边
    if (isOtherDesktop) {
        const QPointF dotCenter(option.rect.right() - 9.0, option.rect.bottom() - 7.0);
        painter->setPen(QPen(m_isDark ? QColor(255, 255, 255, 190) : QColor(255, 255, 255, 230), 1.0));
        painter->setBrush(QColor(0x0A, 0x84, 0xFF));
        painter->drawEllipse(dotCenter, 2.25, 2.25);
    }
    painter->restore();
}
