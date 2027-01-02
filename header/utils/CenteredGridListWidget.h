#ifndef WIN_SWITCHER_CENTEREDGRIDLISTWIDGET_H
#define WIN_SWITCHER_CENTEREDGRIDLISTWIDGET_H

#include <QListWidget>

/// 支持「前排固定列数 + 末行自动水平居中」的 QListWidget 子类（供缩略图卡片模式像素级对齐使用）
class CenteredGridListWidget : public QListWidget {
    Q_OBJECT

public:
    explicit CenteredGridListWidget(QWidget* parent = nullptr);

    void setCenteredGrid(bool enabled, int cols = 1, int cellW = 0, int cellH = 0);

    QRect visualRect(const QModelIndex& index) const override;
    QModelIndex indexAt(const QPoint& p) const override;

protected:
    QRegion visualRegionForSelection(const QItemSelection& selection) const override;
    void paintEvent(QPaintEvent* event) override;
    void currentChanged(const QModelIndex& current, const QModelIndex& previous) override;

private:
    bool m_centeredGrid = false;
    int m_cols = 1;
    int m_cellW = 0;
    int m_cellH = 0;
};

#endif // WIN_SWITCHER_CENTEREDGRIDLISTWIDGET_H
