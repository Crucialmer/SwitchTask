#ifndef WIN_SWITCHER_ICONONLYDELEGATE_H
#define WIN_SWITCHER_ICONONLYDELEGATE_H

#include <QStyledItemDelegate>
#include <QPainter>
#include <QIcon>
#include <QColor>
#include <QSet>
#include <Windows.h>
#include "utils/ConfigManager.h"

/// 三模式自绘 Delegate：经典图标网格 / 对称胶囊卡片 / 同心实时缩略图卡片（选中聚光透镜由 Widget 底层统一承载）
class IconOnlyDelegate : public QStyledItemDelegate {
    QColor hoverColor;
    QColor hoverStrokeColor;
    bool m_isDark = true;
    SwitcherLayout m_layout = LayoutThumbCards;
    int m_cardW = 228;
    int m_cardH = 44;
    int m_cardIconDim = 24;
    int m_cardHeaderH = 36;
    int m_gridCell = 80;
    bool m_thumbEnabled = true;
    QString m_searchQuery;
    QSet<HWND> m_noThumbHwnds;

public:
    explicit IconOnlyDelegate(QObject* parent,
                              QColor hoverFill,
                              QColor hoverStroke,
                              bool isDark = true)
        : QStyledItemDelegate(parent),
          hoverColor(hoverFill),
          hoverStrokeColor(hoverStroke),
          m_isDark(isDark) {}

    /// 主题切换时一次性推送悬停与深浅色状态（paint 热路径零配置查询）
    void setColors(const QColor& hoverFill,
                   const QColor& hoverStroke,
                   bool isDark) {
        hoverColor = hoverFill;
        hoverStrokeColor = hoverStroke;
        m_isDark = isDark;
    }

    void setLayoutMode(SwitcherLayout layout) {
        m_layout = layout;
    }

    void setPillCardMetrics(int cardW, int cardH, int iconDim) {
        m_cardW = qMax(120, cardW);
        m_cardH = qMax(26, cardH);
        m_cardIconDim = qMax(14, iconDim);
    }

    void setThumbCardMetrics(int cardW, int cardH, int headerH, bool thumbEnabled) {
        m_cardW = qMax(100, cardW);
        m_cardH = qMax(80, cardH);
        m_cardHeaderH = qMax(22, headerH);
        m_thumbEnabled = thumbEnabled;
    }

    void setGridCellSize(int cell) {
        m_gridCell = qMax(32, cell);
    }

    void setSearchQuery(const QString& query) {
        m_searchQuery = query;
    }

    void setNoThumbHwnds(const QSet<HWND>& hwnds) {
        m_noThumbHwnds = hwnds;
    }

    const QSet<HWND>& noThumbHwnds() const {
        return m_noThumbHwnds;
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
};


#endif //WIN_SWITCHER_ICONONLYDELEGATE_H
