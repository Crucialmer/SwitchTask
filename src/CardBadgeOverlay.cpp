#include "CardBadgeOverlay.h"
#include "utils/Util.h"
#include "utils/Theme.h"
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QPen>

CardBadgeOverlay::CardBadgeOverlay(QWidget* owner) : QWidget(owner) {
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint |
                   Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setFocusPolicy(Qt::NoFocus);
}

void CardBadgeOverlay::ensureClickThroughStyle() {
    if (HWND hwnd = reinterpret_cast<HWND>(winId())) {
        LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        const LONG_PTR want = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
        if ((exStyle & want) != want) {
            SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle | want);
        }
    }
}

void CardBadgeOverlay::syncOver(QWidget* host, const QList<CardBadgeItem>& items, bool isDark, qreal opacity) {
    if (!host || !host->isVisible() || items.isEmpty()) {
        hide();
        return;
    }

    m_items = items;
    m_isDark = isDark;

    setGeometry(host->geometry());
    setWindowOpacity(opacity);
    if (!isVisible())
        show(); // 必须经由 Qt show() 映射并触发 paintEvent（单纯 Win32 SWP_SHOWWINDOW 会导致 isVisible() 恒为 false 不绘制）
    ensureClickThroughStyle();

    if (HWND hwnd = reinterpret_cast<HWND>(winId())) {
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
    update();
}

void CardBadgeOverlay::setSelectedHwnd(HWND hwnd) {
    bool changed = false;
    for (auto& item : m_items) {
        const bool sel = (hwnd != nullptr && item.hwnd == hwnd);
        if (item.isSelected != sel) {
            item.isSelected = sel;
            changed = true;
        }
    }
    if (changed && isVisible()) {
        update();
    }
}

void CardBadgeOverlay::syncGeometry(QWidget* host) {
    if (!isVisible() || !host || !host->isVisible())
        return;
    setGeometry(host->geometry());
    if (HWND hwnd = reinterpret_cast<HWND>(winId())) {
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
}

void CardBadgeOverlay::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    if (m_items.isEmpty())
        return;

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);

    for (const auto& item : m_items) {
        const QRectF r = item.badgeRect;
        if (r.width() < 16.0 || r.height() < 16.0)
            continue;

        const qreal cornerR = (r.width() >= 34.0) ? 9.5 : (r.width() >= 28.0 ? 8.0 : 6.0);

        // 双层柔和环境投影：确保角标在深色/浅色任意画面角落都清晰悬浮
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, m_isDark ? 48 : 34));
        painter.drawPath(Util::continuousRoundedRectPath(r.translated(0.0, 3.0), cornerR));
        painter.setBrush(QColor(0, 0, 0, m_isDark ? 68 : 42));
        painter.drawPath(Util::continuousRoundedRectPath(r.translated(0.0, 1.5), cornerR));

        // 磨砂玻璃底座
        const QPainterPath plinthPath = Util::continuousRoundedRectPath(r, cornerR);
        const QColor fillCol = m_isDark ? QColor(22, 26, 36, 218) : QColor(250, 252, 255, 228);
        painter.setBrush(fillCol);
        painter.setPen(Qt::NoPen);
        painter.drawPath(plinthPath);

        // 品牌色柔和内光晕
        if (item.accent.isValid()) {
            QRadialGradient glow(r.center(), r.width() * 0.65);
            QColor inner = item.accent;
            inner.setAlpha(m_isDark ? 44 : 32);
            QColor outer = item.accent;
            outer.setAlpha(0);
            glow.setColorAt(0.0, inner);
            glow.setColorAt(1.0, outer);
            painter.setBrush(glow);
            painter.drawPath(plinthPath);
        }

        // 细边描边：选中态采用强调蓝，非选中态按品牌色轻点缀
        QColor borderCol;
        if (item.isSelected) {
            borderCol = Theme::listSelectionAccentBar();
        } else if (item.accent.isValid()) {
            borderCol = item.accent;
            borderCol.setAlpha(m_isDark ? 95 : 85);
        } else {
            borderCol = m_isDark ? QColor(255, 255, 255, 72) : QColor(0, 0, 0, 34);
        }
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(borderCol, item.isSelected ? 1.5 : 1.2));
        painter.drawPath(plinthPath);

        // 居中高清应用图标
        if (!item.icon.isNull()) {
            const qreal pad = (r.width() >= 34.0) ? 5.0 : (r.width() >= 28.0 ? 4.0 : 3.0);
            const QRect iconRect = r.adjusted(pad, pad, -pad, -pad).toAlignedRect();
            if (item.isOtherDesktop)
                painter.setOpacity(0.85);
            item.icon.paint(&painter, iconRect);
            painter.setOpacity(1.0);
        }
    }
}
