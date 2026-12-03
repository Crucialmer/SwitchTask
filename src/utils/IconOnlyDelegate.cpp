#include "utils/IconOnlyDelegate.h"
#include "utils/Util.h"
#include "widget.h"
#include <QPen>

// 方圆角（squircle）路径由 Util::squirclePath 提供（归一化尺寸缓存；超椭圆指数 n=5）

void IconOnlyDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);

    const bool isSelected = (option.state & QStyle::State_Selected);
    // 非选中项悬停态：轻通透玻璃底 + 极细边缘光（选中态由 Widget 底层平滑滑动聚光透镜统一绘制）
    if (!isSelected && (option.state & QStyle::State_MouseOver)) {
        const QRectF hoverRect = QRectF(option.rect).adjusted(1.5, 1.5, -1.5, -1.5);
        const QPainterPath hoverPath = Util::squirclePath(hoverRect);
        painter->setBrush(hoverColor);
        painter->setPen(hoverStrokeColor.alpha() > 0 ? QPen(hoverStrokeColor, 1.0) : Qt::NoPen);
        painter->drawPath(hoverPath);
    }

    const auto info = index.data(Qt::UserRole).value<WindowInfo>();
    const bool isMinimized = info.isMinimized;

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
    painter->restore();
}
