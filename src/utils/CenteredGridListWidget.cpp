#include "utils/CenteredGridListWidget.h"
#include "utils/CoreLogic.h"
#include <QItemSelection>
#include <QPainter>
#include <QPaintEvent>
#include <QStyleOptionViewItem>

CenteredGridListWidget::CenteredGridListWidget(QWidget* parent)
    : QListWidget(parent) {}

void CenteredGridListWidget::setCenteredGrid(bool enabled, int cols, int cellW, int cellH) {
    const bool changed = (m_centeredGrid != enabled || m_cols != cols || m_cellW != cellW || m_cellH != cellH);
    m_centeredGrid = enabled;
    m_cols = qMax(1, cols);
    m_cellW = qMax(0, cellW);
    m_cellH = qMax(0, cellH);
    if (changed && viewport()) {
        viewport()->update();
    }
}

QRect CenteredGridListWidget::visualRect(const QModelIndex& index) const {
    if (!m_centeredGrid)
        return QListWidget::visualRect(index);
    if (!index.isValid() || index.model() != model())
        return {};
    return CoreLogic::computeCenteredGridItemRect(index.row(), count(), m_cols, m_cellW, m_cellH);
}

QModelIndex CenteredGridListWidget::indexAt(const QPoint& p) const {
    if (!m_centeredGrid)
        return QListWidget::indexAt(p);
    const int n = count();
    for (int i = 0; i < n; ++i) {
        if (CoreLogic::computeCenteredGridItemRect(i, n, m_cols, m_cellW, m_cellH).contains(p)) {
            return model() ? model()->index(i, 0) : QModelIndex{};
        }
    }
    return {};
}

QRegion CenteredGridListWidget::visualRegionForSelection(const QItemSelection& selection) const {
    if (!m_centeredGrid)
        return QListWidget::visualRegionForSelection(selection);
    QRegion region;
    for (const QModelIndex& idx : selection.indexes()) {
        const QRect r = visualRect(idx);
        if (r.isValid())
            region += r;
    }
    return region;
}

void CenteredGridListWidget::paintEvent(QPaintEvent* event) {
    if (!m_centeredGrid) {
        QListWidget::paintEvent(event);
        return;
    }
    Q_UNUSED(event);
    QPainter painter(viewport());
    const int n = count();
    const int cur = currentRow();
    if (!model())
        return;

    for (int i = 0; i < n; ++i) {
        const QModelIndex idx = model()->index(i, 0);
        const QRect r = CoreLogic::computeCenteredGridItemRect(i, n, m_cols, m_cellW, m_cellH);
        if (!r.isValid())
            continue;
        QStyleOptionViewItem opt;
        initViewItemOption(&opt);
        opt.rect = r;
        opt.decorationSize = iconSize();
        opt.state = QStyle::State_Enabled;
        if (i == cur)
            opt.state |= QStyle::State_Selected | QStyle::State_HasFocus;
        if (auto* delegate = itemDelegateForIndex(idx)) {
            delegate->paint(&painter, opt, idx);
        }
    }
}

void CenteredGridListWidget::currentChanged(const QModelIndex& current, const QModelIndex& previous) {
    QListWidget::currentChanged(current, previous);
    if (m_centeredGrid && viewport()) {
        viewport()->update();
    }
}
