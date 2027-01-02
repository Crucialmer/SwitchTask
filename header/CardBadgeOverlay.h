#ifndef WIN_SWITCHER_CARDBADGEOVERLAY_H
#define WIN_SWITCHER_CARDBADGEOVERLAY_H

#include <QWidget>
#include <QList>
#include <QRectF>
#include <QIcon>
#include <QColor>
#include <Windows.h>

struct CardBadgeItem {
    HWND hwnd = nullptr;
    QRectF badgeRect;
    QIcon icon;
    QColor accent;
    bool isSelected = false;
    bool isOtherDesktop = false;
};

/// 缩略图卡片浮空毛玻璃应用角标覆盖层（单透明鼠标穿透子窗口，叠加在 DWM GPU 缩略图之上）
class CardBadgeOverlay : public QWidget {
    Q_OBJECT

public:
    explicit CardBadgeOverlay(QWidget* owner = nullptr);
    ~CardBadgeOverlay() override = default;

    void syncOver(QWidget* host, const QList<CardBadgeItem>& items, bool isDark, qreal opacity);
    void setSelectedHwnd(HWND hwnd);
    void syncGeometry(QWidget* host);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void ensureClickThroughStyle();

    QList<CardBadgeItem> m_items;
    bool m_isDark = true;
};

#endif // WIN_SWITCHER_CARDBADGEOVERLAY_H
