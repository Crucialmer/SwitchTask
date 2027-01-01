#include "utils/IconOnlyDelegate.h"
#include "utils/Util.h"
#include "widget.h"
#include <QFontMetrics>
#include <QPen>

// 方圆角（squircle）路径由 Util::squirclePath 提供（归一化尺寸缓存；超椭圆指数 n=5）

void IconOnlyDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);

    const bool isSelected = (option.state & QStyle::State_Selected);
    const auto info = index.data(Qt::UserRole).value<WindowInfo>();
    const bool isMinimized = info.isMinimized;
    const bool isOtherDesktop = info.isOnOtherDesktop;

    if (m_listMode) {
        // 紧凑列表视图（alt-tab-macos 风格）：连续圆角悬停底 + 28px 图标 + 标题/应用名 + 右侧状态胶囊
        const QRectF rowRect = QRectF(option.rect).adjusted(1.5, 1.5, -1.5, -1.5);
        if (!isSelected && (option.state & QStyle::State_MouseOver)) {
            const QPainterPath hoverPath = Util::continuousRoundedRectPath(rowRect, 10.0);
            painter->setBrush(hoverColor);
            painter->setPen(hoverStrokeColor.alpha() > 0 ? QPen(hoverStrokeColor, 1.0) : Qt::NoPen);
            painter->drawPath(hoverPath);
        }

        const int iconDim = 28;
        QRect iconRect(option.rect.left() + 10, option.rect.top() + (option.rect.height() - iconDim) / 2, iconDim, iconDim);
        auto icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
        if (!icon.isNull()) {
            if (isMinimized)
                painter->setOpacity(isSelected ? 0.88 : 0.72);
            icon.paint(painter, iconRect);
            painter->setOpacity(1.0);
        }

        // 右侧状态胶囊（自右向左排布，预留宽度给标题省略）
        int rightLimit = option.rect.right() - 10;
        auto drawPill = [&](const QString& text, int pillW, bool blueAccent) {
            if (rightLimit - pillW < iconRect.right() + 60)
                return;
            const QRectF pillRect(rightLimit - pillW, option.rect.top() + (option.rect.height() - 20.0) * 0.5, pillW, 20.0);
            const QPainterPath pillPath = Util::continuousRoundedRectPath(pillRect, 10.0);
            if (blueAccent) {
                painter->setPen(QPen(m_isDark ? QColor(10, 132, 255, 125) : QColor(0, 122, 255, 95), 1.0));
                painter->setBrush(m_isDark ? QColor(10, 132, 255, 58) : QColor(0, 122, 255, 28));
            } else {
                painter->setPen(QPen(m_isDark ? QColor(255, 255, 255, 42) : QColor(0, 0, 0, 24), 1.0));
                painter->setBrush(m_isDark ? QColor(255, 255, 255, 20) : QColor(0, 0, 0, 12));
            }
            painter->drawPath(pillPath);

            QFont pillFont = painter->font();
            pillFont.setPixelSize(10);
            pillFont.setWeight(QFont::Medium);
            painter->setFont(pillFont);
            painter->setPen(blueAccent
                ? (m_isDark ? QColor(160, 210, 255, 240) : QColor(0, 96, 215, 235))
                : (m_isDark ? QColor(245, 245, 248, 210) : QColor(48, 48, 52, 205)));
            painter->drawText(pillRect, Qt::AlignCenter, text);
            rightLimit = static_cast<int>(pillRect.left()) - 6;
        };

        if (isOtherDesktop)
            drawPill(QStringLiteral("跨桌面"), 48, true);
        if (isMinimized)
            drawPill(QStringLiteral("已最小化"), 54, false);

        // 中部标题与可选副标题
        const int textLeft = iconRect.right() + 10;
        const int textW = qMax(0, rightLimit - textLeft);
        if (textW > 8) {
            const QString titleText = info.title.isEmpty() ? info.appName : info.title;
            const bool showSub = !info.appName.isEmpty() && info.appName.compare(titleText, Qt::CaseInsensitive) != 0;

            QFont titleFont = painter->font();
            titleFont.setPixelSize(13);
            titleFont.setWeight(isSelected ? QFont::DemiBold : QFont::Medium);
            painter->setFont(titleFont);
            painter->setPen(m_isDark ? QColor(245, 245, 250, isSelected ? 255 : 228) : QColor(24, 24, 28, isSelected ? 255 : 225));
            const QFontMetrics titleFm(titleFont);
            const QString elidedTitle = titleFm.elidedText(titleText, Qt::ElideRight, textW);

            if (showSub) {
                const QRect titleRect(textLeft, option.rect.top() + 5, textW, 18);
                painter->drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter, elidedTitle);

                QFont subFont = painter->font();
                subFont.setPixelSize(11);
                subFont.setWeight(QFont::Normal);
                painter->setFont(subFont);
                painter->setPen(m_isDark ? QColor(235, 235, 245, 145) : QColor(60, 60, 67, 155));
                const QFontMetrics subFm(subFont);
                const QRect subRect(textLeft, option.rect.top() + 23, textW, 15);
                painter->drawText(subRect, Qt::AlignLeft | Qt::AlignVCenter, subFm.elidedText(info.appName, Qt::ElideRight, textW));
            } else {
                const QRect titleRect(textLeft, option.rect.top(), textW, option.rect.height());
                painter->drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter, elidedTitle);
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
