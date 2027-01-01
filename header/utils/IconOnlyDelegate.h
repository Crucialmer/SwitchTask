#ifndef WIN_SWITCHER_ICONONLYDELEGATE_H
#define WIN_SWITCHER_ICONONLYDELEGATE_H

#include <QStyledItemDelegate>
#include <QPainter>
#include <QIcon>
#include <QColor>

/// Icon Only / Compact List Mode for QListWidget — 悬停轻玻璃、1:1 锐利图标与双模式绘制（选中聚光透镜由 Widget 平滑滑动层统一承载）
class IconOnlyDelegate : public QStyledItemDelegate {
    QColor hoverColor;
    QColor hoverStrokeColor;
    bool m_isDark = true;
    bool m_listMode = false;
    int m_listRowH = 44;
    int m_listIconDim = 28;
    bool m_listTwoLine = true;
    QString m_searchQuery;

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

    void setListMode(bool listMode) {
        m_listMode = listMode;
    }

    void setListDensity(int rowH, int iconDim, bool twoLine) {
        m_listRowH = rowH;
        m_listIconDim = iconDim;
        m_listTwoLine = twoLine;
    }

    void setSearchQuery(const QString& query) {
        m_searchQuery = query;
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
};


#endif //WIN_SWITCHER_ICONONLYDELEGATE_H
