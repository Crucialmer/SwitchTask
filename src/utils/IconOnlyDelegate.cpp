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
            muted.setAlpha(qRound(muted.alpha() * 0.80));
            painter->setFont(baseFont);
            painter->setPen(muted);
            painter->drawText(QRect(x, rect.top(), rect.right() - x + 4, rect.height()), kTextFlags, seg);
            x += baseFm.horizontalAdvance(seg);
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
        muted.setAlpha(qRound(muted.alpha() * 0.80));
        painter->setFont(baseFont);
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
    if (m_listMode) {
        return QSize(m_listColW, m_listRowH);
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

    if (m_listMode) {
        // 统一基准 UI 字体：彻底隔离数字键帽的等宽字体，杜绝前 9 行中文回落宋体/基线错位
        QFont uiFont = option.font;
        uiFont.setFamilies({
            QStringLiteral("Segoe UI Variable Text"),
            QStringLiteral("Microsoft YaHei UI"),
            QStringLiteral("Microsoft YaHei"),
            QStringLiteral("Segoe UI")
        });

        const bool isCompact = (m_listRowH <= 28);
        const qreal cornerR = isCompact ? 7.0 : 10.0;
        const QRectF rowRect = QRectF(option.rect).adjusted(1.5, 1.0, -1.5, -1.0);
        if (!isSelected && (option.state & QStyle::State_MouseOver)) {
            const QPainterPath hoverPath = Util::continuousRoundedRectPath(rowRect, cornerR);
            painter->setBrush(hoverColor);
            painter->setPen(hoverStrokeColor.alpha() > 0 ? QPen(hoverStrokeColor, 1.0) : Qt::NoPen);
            painter->drawPath(hoverPath);
        }

        // 左侧预留 3px 蓝光锚点余量，使图标绝不压住选中竖条
        const int leftPad = isCompact ? 11 : 13;
        const int iconDim = m_listIconDim;
        QRect iconRect(option.rect.left() + leftPad, option.rect.top() + (option.rect.height() - iconDim) / 2, iconDim, iconDim);
        auto icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
        if (!icon.isNull()) {
            if (isMinimized)
                painter->setOpacity(isSelected ? 0.88 : 0.72);
            icon.paint(painter, iconRect);
            painter->setOpacity(1.0);
        }

        // 右侧元素自右向左排布：等宽数字键帽 (1-9) -> 状态胶囊 (跨桌面 / 已最小化)
        int rightLimit = option.rect.right() - (isCompact ? 7 : 9);

        if (index.row() >= 0 && index.row() < 9) {
            const int capDim = isCompact ? 16 : 18;
            const QRectF capRect(rightLimit - capDim, option.rect.top() + (option.rect.height() - capDim) * 0.5, capDim, capDim);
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
            capFont.setPixelSize(isCompact ? 9 : 10);
            capFont.setWeight(isSelected ? QFont::Bold : QFont::Normal);
            painter->setFont(capFont);
            painter->setPen(capText);
            painter->drawText(capRect, Qt::AlignCenter, QString::number(index.row() + 1));
            rightLimit = static_cast<int>(capRect.left()) - 6;
        }

        auto drawPill = [&](const QString& text, int pillW, bool blueAccent) {
            if (rightLimit - pillW < iconRect.right() + 54)
                return;
            const qreal pillH = isCompact ? 16.0 : 20.0;
            const QRectF pillRect(rightLimit - pillW, option.rect.top() + (option.rect.height() - pillH) * 0.5, pillW, pillH);
            const QPainterPath pillPath = Util::continuousRoundedRectPath(pillRect, pillH * 0.5);
            if (blueAccent) {
                painter->setPen(QPen(m_isDark ? QColor(10, 132, 255, 125) : QColor(0, 122, 255, 95), 1.0));
                painter->setBrush(m_isDark ? QColor(10, 132, 255, 58) : QColor(0, 122, 255, 28));
            } else {
                painter->setPen(QPen(m_isDark ? QColor(255, 255, 255, 42) : QColor(0, 0, 0, 24), 1.0));
                painter->setBrush(m_isDark ? QColor(255, 255, 255, 20) : QColor(0, 0, 0, 12));
            }
            painter->drawPath(pillPath);

            QFont pillFont = uiFont;
            pillFont.setPixelSize(isCompact ? 9 : 10);
            pillFont.setWeight(QFont::Medium);
            painter->setFont(pillFont);
            painter->setPen(blueAccent
                ? (m_isDark ? QColor(160, 210, 255, 240) : QColor(0, 96, 215, 235))
                : (m_isDark ? QColor(245, 245, 248, 210) : QColor(48, 48, 52, 205)));
            painter->drawText(pillRect, Qt::AlignCenter, text);
            rightLimit = static_cast<int>(pillRect.left()) - 5;
        };

        if (isOtherDesktop)
            drawPill(QStringLiteral("跨桌面"), isCompact ? 40 : 46, true);
        if (isMinimized)
            drawPill(QStringLiteral("已最小化"), isCompact ? 44 : 52, false);

        // 中部标题与可选副标题（三级对比度阶梯 + 单色字重命中高亮）
        const int textLeft = iconRect.right() + (isCompact ? 8 : 10);
        const int textW = qMax(0, rightLimit - textLeft);
        if (textW > 8) {
            const QString titleText = info.title.isEmpty() ? info.appName : info.title;
            const bool showSub = !info.appName.isEmpty() && info.appName.compare(titleText, Qt::CaseInsensitive) != 0;

            const QColor titleColor = isSelected
                ? (m_isDark ? QColor(255, 255, 255, 255) : QColor(15, 23, 42, 255))
                : (m_isDark ? QColor(235, 240, 248, 206) : QColor(28, 32, 40, 212));
            const QColor matchColor = isSelected
                ? (m_isDark ? QColor(0x7C, 0xC8, 0xFF, 255) : QColor(0x00, 0x5E, 0xC4, 255))
                : (m_isDark ? QColor(0x64, 0xD2, 0xFF, 255) : QColor(0x00, 0x7A, 0xFF, 255));
            const QColor subColor = isSelected
                ? (m_isDark ? QColor(220, 234, 252, 186) : QColor(52, 66, 88, 210))
                : (m_isDark ? QColor(205, 215, 230, 130) : QColor(72, 78, 90, 145));

            if (m_listTwoLine && showSub) {
                QFont titleFont = uiFont;
                titleFont.setPixelSize(m_listRowH >= 40 ? 14 : 13);
                // 避开 Microsoft YaHei UI 在 500/600 字重断层：选中态使用原生 Bold(700)，未选中态使用 Normal(400)
                titleFont.setWeight(isSelected ? QFont::Bold : QFont::Normal);
                const int titleH = m_listRowH >= 40 ? 21 : 18;
                const int subH = m_listRowH >= 40 ? 16 : 14;
                constexpr int lineGap = 1;
                const int topPad = qMax(2, (option.rect.height() - titleH - subH - lineGap) / 2);
                const QRect titleRect(textLeft, option.rect.top() + topPad, textW, titleH);
                drawHighlightedText(painter, titleRect, titleText, titleFont, titleColor, matchColor, m_searchQuery);

                QFont subFont = uiFont;
                subFont.setPixelSize(m_listRowH >= 40 ? 11 : 10);
                subFont.setWeight(QFont::Normal);
                const QRect subRect(textLeft, titleRect.top() + titleH + lineGap, textW, subH);
                drawHighlightedText(painter, subRect, info.appName, subFont, subColor, matchColor, m_searchQuery);
            } else {
                QFont titleFont = uiFont;
                titleFont.setPixelSize(m_listRowH >= 28 ? 13 : 12);
                titleFont.setWeight(isSelected ? QFont::Bold : QFont::Normal);
                if (!m_listTwoLine && showSub) {
                    const QFontMetrics titleFm(titleFont);
                    const int titleNaturalW = titleFm.horizontalAdvance(titleText);
                    const int remainW = textW - titleNaturalW;
                    if (remainW >= 64) {
                        const QRect titleRect(textLeft, option.rect.top(), titleNaturalW + 2, option.rect.height());
                        drawHighlightedText(painter, titleRect, titleText, titleFont, titleColor, matchColor, m_searchQuery);

                        QFont subFont = uiFont;
                        subFont.setPixelSize(m_listRowH >= 28 ? 11 : 10);
                        subFont.setWeight(QFont::Normal);
                        const QString subInline = QStringLiteral(" · ") + info.appName;
                        const QRect subRect(textLeft + titleNaturalW + 2, option.rect.top(), textW - titleNaturalW - 2, option.rect.height());
                        drawHighlightedText(painter, subRect, subInline, subFont, subColor, matchColor, m_searchQuery);
                    } else {
                        const QRect titleRect(textLeft, option.rect.top(), textW, option.rect.height());
                        drawHighlightedText(painter, titleRect, titleText, titleFont, titleColor, matchColor, m_searchQuery);
                    }
                } else {
                    const QRect titleRect(textLeft, option.rect.top(), textW, option.rect.height());
                    drawHighlightedText(painter, titleRect, titleText, titleFont, titleColor, matchColor, m_searchQuery);
                }
            }
        }

        painter->restore();
        return;
    }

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
