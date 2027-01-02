#include "../header/widget.h"
#include "ui_Widget.h"
#include "utils/Util.h"
#include <QDebug>
#include <QWindow>
#include <QScreen>
#include "utils/setWindowBlur.h"
#include "utils/IconOnlyDelegate.h"
#include "utils/CenteredGridListWidget.h"
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QDateTime>
#include "utils/QtWin.h"
#include <QWheelEvent>
#include <QMouseEvent>
#include <QStyleHints>
#include <QTimer>
#include <QElapsedTimer>
#include <QVariantAnimation>
#include <QEasingCurve>
#include <QSignalBlocker>
#include <QShowEvent>
#include <QMoveEvent>
#include <QResizeEvent>
#include <QEvent>
#include <QImage>
#include <QMetaEnum>
#include <QFontMetrics>
#include <QLineEdit>
#include <QScrollBar>
#include <QToolTip>
#include <QSet>
#include <QHash>
#include <algorithm>
#include <tuple>
#include "utils/SystemTray.h"
#include "utils/ConfigManager.h"
#include "utils/CoreLogic.h"
#include "utils/KeyboardHooker.h"
#include "utils/Theme.h"
#include "utils/MacToast.h"
#include "ThumbnailPreview.h"
#include "CardBadgeOverlay.h"

// 耗时探针：默认关闭，SWITCHTASK_TIMING=1 时用 qInfo 输出各阶段耗时（qInfo 不受 QT_NO_DEBUG_OUTPUT 影响）
static const bool kTimingEnabled = qEnvironmentVariableIsSet("SWITCHTASK_TIMING");

// 图标模式：true=优先每个窗口自身的图标（可区分不同文件夹/头像；源图通常 32px，放大到 64px 实测偏糊）；
// false=统一应用图标（锐利）+ QQ 窗口叠加聊天头像角标。2026-10-11 实测后采用 false（B 方案）
static constexpr bool USE_WINDOW_ICON = false;

// macOS 风格：图标单元格与底部标题的固定间距（垂直留白规则：图标顶边距 == 文字底边距，标题字号变化时底部留白随之调整）
// 视觉上"图标底 → 文字顶"距离 = 图标内缩(8) + 本值；16 为增加呼吸感后的取值（原 8：选中项放大后观感偏紧）
static constexpr int kCellLabelGap = 16;

namespace {
void annotateAppGroups(QList<WindowInfo>& list) {
    for (int i = 0; i < list.size();) {
        const QString gKey = !list.at(i).aumid.isEmpty()
            ? list.at(i).aumid.toLower()
            : list.at(i).exePath.toLower();
        int j = i + 1;
        while (j < list.size()) {
            const QString nKey = !list.at(j).aumid.isEmpty()
                ? list.at(j).aumid.toLower()
                : list.at(j).exePath.toLower();
            if (nKey != gKey) break;
            ++j;
        }
        const int gSize = j - i;
        for (int k = i; k < j; ++k) {
            list[k].isGroupStart = (k == i);
            list[k].groupSize = gSize;
        }
        i = j;
    }
}

void reannotateListWidgetGroups(QListWidget* listWidget) {
    if (!listWidget) return;
    const int n = listWidget->count();
    for (int i = 0; i < n;) {
        auto* firstItem = listWidget->item(i);
        const auto firstInfo = firstItem ? firstItem->data(Qt::UserRole).value<WindowInfo>() : WindowInfo{};
        const QString gKey = !firstInfo.aumid.isEmpty()
            ? firstInfo.aumid.toLower()
            : firstInfo.exePath.toLower();
        int j = i + 1;
        while (j < n) {
            auto* nextItem = listWidget->item(j);
            const auto nextInfo = nextItem ? nextItem->data(Qt::UserRole).value<WindowInfo>() : WindowInfo{};
            const QString nKey = !nextInfo.aumid.isEmpty()
                ? nextInfo.aumid.toLower()
                : nextInfo.exePath.toLower();
            if (nKey != gKey) break;
            ++j;
        }
        const int gSize = j - i;
        for (int k = i; k < j; ++k) {
            auto* item = listWidget->item(k);
            if (!item) continue;
            auto info = item->data(Qt::UserRole).value<WindowInfo>();
            const bool start = (k == i);
            if (info.isGroupStart != start || info.groupSize != gSize) {
                info.isGroupStart = start;
                info.groupSize = gSize;
                item->setData(Qt::UserRole, QVariant::fromValue(info));
            }
        }
        i = j;
    }
}
} // namespace

Widget::Widget(QWidget* parent) : QWidget(parent), ui(new Ui::Widget) {
    ui->setupUi(this);
    centeredLw = new CenteredGridListWidget(this);
    centeredLw->setGeometry(ui->listWidget->geometry());
    ui->listWidget->hide();
    ui->listWidget->deleteLater();
    lw = centeredLw;
    ui->label->setTextFormat(Qt::PlainText); // 标题按纯文本渲染：防止窗口标题中的“伪 HTML”片段被富文本解析（省略号宽度按纯文本计算，两者保持一致）
    setWindowFlag(Qt::WindowStaysOnTopHint);
    setWindowFlag(Qt::FramelessWindowHint);
    setWindowFlag(Qt::Tool); // 必须在 Qt 级别声明 Qt::Tool：使 Qt 内部及其 platform plugin 永久维护 WS_EX_TOOLWINDOW，不被 show() 时的 updateWindowFlags 覆盖重置
    setAttribute(Qt::WA_TranslucentBackground); //设置窗口背景透明 !但是会造成show()时的闪烁 和 绘制延迟(?)
    QtWin::taskbarDeleteTab(this); //删除任务栏图标
    setWindowTitle("SwitchTask");

    HWND hwnd = this->hWnd();
    if (hwnd) {
        // 设置 WS_EX_TOOLWINDOW：使 Chromium 的 NativeWindowOcclusionTrackerWin 自动将其识别为免遮挡工具视窗，
        // 彻底杜绝 SwitchTask 弹出时 Chromium 将后台窗口误判为全遮挡（Occluded）而卸载/挂起硬件视频 DirectComposition 交换链
        LONG_PTR exStyle = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
        SetWindowLongPtr(hwnd, GWL_EXSTYLE, exStyle | WS_EX_TOOLWINDOW);
        Util::setWindowRoundCorner(hwnd); // 设置窗口圆角
    }
    // 窗口材质（磨砂模糊）统一在 applyTheme() 内应用（须配合 WA_TranslucentBackground；见下）

    setupLabelFont();

    lw->setViewMode(QListView::IconMode);
    lw->setMovement(QListView::Static);
    lw->setFlow(QListView::LeftToRight);
    lw->setWrapping(false);
    lw->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    lw->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    lw->setIconSize({64, 64});
    lw->setGridSize({80, 80});
    lw->setFixedHeight(lw->gridSize().height());
    lw->setUniformItemSizes(true); // optimization ?
    lw->setStyleSheet(R"(
        QListWidget {
            background-color: transparent;
            border: none;
            outline: none; /* 去除选中时的虚线框（在文字为空时，会形成闪电一样的标志 离谱） */
        }
    )");
    // 就算Text为Null，也会占用空间，很难做到真正的IConMode，所以只能delegate自绘
    // 本来为了去除图标选中变色样式，可以对Icon手动addPixmap(..., QIcon::Selected) or (& ~Qt::ItemIsSelectable)
    // 但是采用delegate后，就没必要了
    // will not take ownership of delegate
    iconDelegate = new IconOnlyDelegate(
        lw,
        Theme::hoverFill(),
        Theme::hoverStroke(),
        Theme::isSwitcherDark()
    );
    lw->setItemDelegate(iconDelegate);

    searchEdit = new QLineEdit(this);
    searchEdit->setObjectName(QStringLiteral("switcherSearchEdit"));
    searchEdit->setPlaceholderText(QStringLiteral("搜索窗口标题或应用名... (Esc 退出)"));
    searchEdit->setClearButtonEnabled(true);
    searchEdit->setVisible(false);
    searchEdit->installEventFilter(this);
    connect(searchEdit, &QLineEdit::textChanged, this, [this](const QString&) {
        applySearchFilter();
    });

    if (auto* vbar = lw->verticalScrollBar()) {
        connect(vbar, &QScrollBar::valueChanged, this, [this](int) {
            updateSelectionLens(false);
        });
    }

    fadeAnim = new QVariantAnimation(this);
    fadeAnim->setDuration(70);
    fadeAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(fadeAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        const qreal opacity = v.toReal();
        setWindowOpacity(opacity);
        if (cardBadgeOverlay && cardBadgeOverlay->isVisible()) {
            cardBadgeOverlay->setWindowOpacity(opacity);
        }
    });

    stageHoverAnim = new QVariantAnimation(this);
    stageHoverAnim->setDuration(140);
    stageHoverAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(stageHoverAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        stageHoverProgress = v.toReal();
        if (!stageRect.isEmpty())
            update(stageRect.adjusted(-4, -4, 4, 4));
    });

    lensAnim = new QVariantAnimation(this);
    lensAnim->setDuration(125);
    QEasingCurve lensSpring(QEasingCurve::OutBack);
    lensSpring.setOvershoot(0.45);
    lensAnim->setEasingCurve(lensSpring);
    connect(lensAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        const qreal t = v.toReal();
        const QRectF oldRect = lensCurrentRect;
        lensCurrentRect = QRectF(
            lensStartRect.x() + (lensTargetRect.x() - lensStartRect.x()) * t,
            lensStartRect.y() + (lensTargetRect.y() - lensStartRect.y()) * t,
            lensStartRect.width() + (lensTargetRect.width() - lensStartRect.width()) * t,
            lensStartRect.height() + (lensTargetRect.height() - lensStartRect.height()) * t
        );
        const QRect dirty = oldRect.united(lensCurrentRect).toAlignedRect().adjusted(-6, -6, 6, 6);
        if (!dirty.isEmpty())
            update(dirty);
        if (cachedTransparent && !Theme::isReduceMotionEnabled())
            update(); // 联动顶部镜面动态流光
    });

    stageNudgeTimer = new QTimer(this);
    stageNudgeTimer->setSingleShot(true);
    connect(stageNudgeTimer, &QTimer::timeout, this, [this] {
        if (!stageTargetHwnd || !stageThumbnail || !IsWindow(stageTargetHwnd)) return;
        Util::nudgeWindowRendering(stageTargetHwnd);
        updateStageThumbnailProperties();
        if (stageNudgeStep == 0) {
            stageNudgeStep = 1;
            stageNudgeTimer->start(70); // 50ms + 70ms = 120ms 复核脉冲
        }
    });

    thumbCoalesceTimer = new QTimer(this);
    thumbCoalesceTimer->setSingleShot(true);
    thumbCoalesceTimer->setInterval(16);
    connect(thumbCoalesceTimer, &QTimer::timeout, this, &Widget::updateThumbnailForCurrentItemNow);

    lw->installEventFilter(this);
    // 鼠标事件实际投递给列表的 viewport（不是 QListWidget 本身，QAbstractScrollArea 子类的经典坑）——
    // 必须同时装在 viewport 上，否则点击图标的按下事件会被列表默认处理消费，过滤器收不到（单击切换失效的根因）
    lw->viewport()->installEventFilter(this);
    // 悬停实时选中：开启 viewport 的鼠标跟踪——无按键按下的移动事件才会投递（eventFilter 的 MouseMove 分支依赖）
    lw->viewport()->setMouseTracking(true);
    setMouseTracking(true); // 开启大面板鼠标跟踪，感知鼠标移入舞台区
    ui->label->installEventFilter(this);
    ui->label->setCursor(Qt::PointingHandCursor);

    // 方案 1 悬浮卡片窗口改为按需懒加载（默认方案 2 舞台模式下零额外窗口句柄开销）
    popupWidget = nullptr;
    cardBadgeOverlay = new CardBadgeOverlay(this);

    // 深浅色主题：面板/标题/选中底配色随系统自动切换（config.ini 的 ThemeMode 可强制 light/dark）
    applyTheme();
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this](Qt::ColorScheme) {
        applyTheme(); // 系统深浅色切换时即时刷新（弹窗保持可见时也立即生效）
    });
    connect(&CFG, &ConfigManager::configEdited, this, [this] {
        // 强制模式同步（applyConfiguredScheme）由 SystemTray 的 configEdited 处理器统一负责；
        // 此处刷新配色，仅在面板可见时实时重排与同步缩略图（隐藏态留待下次呼出全量构建）
        applyTheme();
        if (this->isVisible()) {
            relayoutGeometry();
        }
    });

    connect(lw, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* cur, QListWidgetItem*) {
        if (cur) {
            showLabelForItem(cur);
            updateSelectionLens(this->isVisible());
            if (cachedLayout == LayoutThumbCards) {
                // 缩略图卡片模式下键盘切换焦点零 DWM IPC：仅同步选中透镜与角标高亮边框
                if (cardBadgeOverlay && cardBadgeOverlay->isVisible()) {
                    cardBadgeOverlay->setSelectedHwnd(cur->data(Qt::UserRole).value<WindowInfo>().hwnd);
                }
                return;
            }
            // 鼠标无按键移动（悬停快扫）走 16ms 合帧防抖，键盘切换即时同步缩略图
            const bool isHoverOnly = (QApplication::mouseButtons() == Qt::NoButton) && lw->viewport()->underMouse();
            updateThumbnailForCurrentItem(isHoverOnly);
        }
    });

    // 单击切换的兜底路径：若某环境下过滤器仍未截获按下事件（由列表默认处理消费），
    // itemPressed 信号依然会带条目命中信息（pressed 时鼠标左键须处于按下态，以排除右键等其它按键）。
    // 正常路径（过滤器已消费事件）不会触发本信号，因此不会双发
    connect(lw, &QListWidget::itemPressed, this, [this](QListWidgetItem* item) {
        if (QApplication::mouseButtons() & Qt::LeftButton)
            handleIconClick(item);
        else if (QApplication::mouseButtons() & Qt::MiddleButton)
            closeWindowItem(item); // 中键关闭的兜底路径（与过滤器互斥，不会双发）
    });

    connect(qApp, &QApplication::focusWindowChanged, this, [this](QWindow* focusWindow) {
        if (!this->isVisible()) return;
        const bool isSelfWindow = (focusWindow == this->windowHandle()) ||
            (popupWidget && popupWidget->windowHandle() && focusWindow == popupWidget->windowHandle()) ||
            (cardBadgeOverlay && cardBadgeOverlay->windowHandle() && focusWindow == cardBadgeOverlay->windowHandle());
        if (focusWindow != nullptr && !isSelfWindow) {
            // 焦点切往同进程设置/更新窗口或菜单时，自动隐藏切换器
            pinned = false;
            hide();
            return;
        }
        if (focusWindow == nullptr) {
            const bool overPopup = popupWidget && popupWidget->isVisible() && popupWidget->underMouse();
            if (!this->underMouse() && !overPopup) { // hide when lost focus & mouse outside (means user choose to)
                pinned = false; // 非 Enter 确认路径的隐藏都视为取消
                hide();
            } else { // Windows Terminal will do
                qWarning() << "Someone tried to steal focus!";
            }
        }
    });
}

Widget::~Widget() {
    hideThumbnails();
    if (popupWidget) {
        delete popupWidget;
        popupWidget = nullptr;
    }
    delete ui;
}

bool Widget::event(QEvent* event) {
    if (event->type() == QEvent::DevicePixelRatioChange) {
        applyWindowContinuousRegion(hWnd(), QRectF(rect()), 24.0, devicePixelRatioF(), cachedTransparent);
        if (cachedLayout == LayoutThumbCards)
            syncCardThumbnails();
        else
            updateStageThumbnailProperties();
    }
    return QWidget::event(event);
}

void Widget::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    setWindowBlur(hWnd(), cachedTransparent);
    applyWindowContinuousRegion(hWnd(), QRectF(rect()), 24.0, devicePixelRatioF(), cachedTransparent);
    if (lw) lw->doItemsLayout();
    updateSelectionLens(false);
}

void Widget::moveEvent(QMoveEvent* event) {
    QWidget::moveEvent(event);
    if (cardBadgeOverlay && cardBadgeOverlay->isVisible())
        cardBadgeOverlay->syncGeometry(this);
}

void Widget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    applyWindowContinuousRegion(hWnd(), QRectF(rect()), 24.0, devicePixelRatioF(), cachedTransparent);
    if (cardBadgeOverlay && cardBadgeOverlay->isVisible())
        cardBadgeOverlay->syncGeometry(this);
}

void Widget::hideEvent(QHideEvent* event) {
    QWidget::hideEvent(event);
    searchMode = false;
    KeyboardHooker::s_searchActive.store(false, std::memory_order_release);
    if (iconDelegate) iconDelegate->setSearchQuery({});
    if (searchEdit) {
        QSignalBlocker b(searchEdit);
        searchEdit->clear();
        searchEdit->hide();
    }
    if (fadeAnim) fadeAnim->stop();
    setWindowOpacity(1.0);
    stageHovered = false;
    stageHoverProgress = 0.0;
    hoveredQuickBtn = 0;
    if (stageHoverAnim) stageHoverAnim->stop();
    if (lensAnim) lensAnim->stop();
    if (thumbCoalesceTimer) thumbCoalesceTimer->stop();
    lensCurrentRect = QRectF();
    QToolTip::hideText();
    unsetCursor();
    hideThumbnails();
}

void Widget::keyPressEvent(QKeyEvent* event) {
    auto key = event->key();
    auto modifiers = event->modifiers();
    if (this->isVisible() && key >= Qt::Key_1 && key <= Qt::Key_9) {
        if ((!searchMode && modifiers == Qt::NoModifier) || (modifiers == Qt::AltModifier)) {
            selectAndSwitchRow(key - Qt::Key_1);
            return;
        }
    }
    if (this->isVisible() && !searchMode && lw && lw->count() > 0 && (key == Qt::Key_Home || key == Qt::Key_End)) {
        lw->setCurrentRow(key == Qt::Key_Home ? 0 : lw->count() - 1);
        return;
    }
    if (this->isVisible() && !searchMode) {
        if ((key == Qt::Key_Slash && !(modifiers & (Qt::ControlModifier | Qt::AltModifier))) ||
            (key == Qt::Key_F && modifiers == Qt::ControlModifier)) {
            setSearchMode(true);
            return;
        }
    }
    static const QHash<int, int> LetterArrows = {
        {Qt::Key_E, Qt::Key_Up},    // ESDF ↑
        {Qt::Key_D, Qt::Key_Down},  // ESDF ↓
        {Qt::Key_S, Qt::Key_Left},  // ESDF ←
        {Qt::Key_F, Qt::Key_Right}, // ESDF →（Ctrl+F 已在上方打开搜索）
        {Qt::Key_K, Qt::Key_Up},    // Vim ↑
        {Qt::Key_J, Qt::Key_Down},  // Vim ↓
        {Qt::Key_H, Qt::Key_Left},  // Vim ←
        {Qt::Key_L, Qt::Key_Right}, // Vim →
    };
    // 记录非搜索模式下的 ESDF 纵向键，避免在单行经典图标网格中误触滚轮预览/最小化
    const bool isEsdfVertical = !searchMode && !(modifiers & Qt::ControlModifier) &&
                                (key == Qt::Key_E || key == Qt::Key_D);
    // ESDF 与 Vim 键先行归一化为方向键（搜索模式及 Ctrl 组合键下保持原语义）
    if (!searchMode && !(modifiers & Qt::ControlModifier)) {
        if (const int mapped = LetterArrows.value(key, 0); mapped != 0)
            key = mapped;
    }
    if (key == Qt::Key_Return || key == Qt::Key_Enter) {
        // 确认切换：仅存在当前选中项时执行
        if (this->isVisible() && lw && lw->currentItem()) {
            switchToCurrentItem();
            return;
        }
    } else if (key == Qt::Key_Space && !searchMode) {
        // 确认切换：非搜索模式下可用空格快速确认
        if (this->isVisible() && lw && lw->currentItem()) {
            switchToCurrentItem();
            return;
        }
    } else if (key == Qt::Key_Escape) {
        // 搜索模式下首次 Esc 仅退出搜索并恢复完整列表；第二次 Esc 关闭切换器
        if (this->isVisible()) {
            if (searchMode) {
                setSearchMode(false);
                return;
            }
            pinned = false;
            hide();
            return;
        }
    } else if (key == Qt::Key_W && modifiers == Qt::ControlModifier) {
        // Ctrl+W：关闭当前选中的窗口（与鼠标中键等效；弹窗保持显示，可连续关闭）
        if (this->isVisible()) {
            closeCurrentItem();
            return;
        }
    } else if (key == Qt::Key_Tab || key == Qt::Key_Backtab) { // switch to next or prev
        cycleSelection(!((modifiers & Qt::ShiftModifier) || key == Qt::Key_Backtab)); // Backtab = Shift+Tab
    } else if (key == Qt::Key_QuoteLeft && this->isVisible() && !searchMode) {
        // 弹出器显示中：`（Tab 上方键）= 向左循环选择（与 Tab 向右对称）；Shift+` 向右
        // 注意：此分支在 Alt+` 同应用轮换分支之前——弹出器可见时 ` 键优先用于列表选择，
        // Alt+` 的同应用窗口轮换仅在弹出器不可见时生效（原语义保留）
        cycleSelection(modifiers & Qt::ShiftModifier);
    } else if (key == Qt::Key_QuoteLeft && (modifiers & Qt::AltModifier)) { // Alt + `, 在前台窗口同组窗口间切换（弹出器不可见时；可见时的 ` 已由上一分支处理为列表选择）
        auto foreWin = GetForegroundWindow();
        // 重建条件含“不含当前前台窗口”：击穿陈旧缓存（如任务栏滚轮遗留的分组、未观察到的 Alt 释放），避免轮换静默无动作
        if (groupWindowOrder.isEmpty() || !groupWindowOrder.contains(foreWin)) {
            auto targetExe = Util::getWindowProcessPath(foreWin);
            groupWindowOrder = buildGroupWindowOrder(targetExe);
        }
        if (auto nextWin = rotateWindowInGroup(groupWindowOrder, foreWin, !(modifiers & Qt::ShiftModifier))) {
            if (IsWindow(nextWin)) { // 句柄可能已失效（组内窗口刚关闭）：避免对死句柄执行切换
                Util::switchToWindow(nextWin, true);
                qInfo() << "(Alt+`)Switch to" << Util::getWindowTitle(nextWin) << Util::getClassName(nextWin);
            }
        }
    } else if (key == Qt::Key_Up || key == Qt::Key_Down) {
        if (cachedLayout == LayoutPillCards || cachedLayout == LayoutThumbCards) {
            if (cardRows > 1 && cardCols > 0 && lw && lw->count() > 0) {
                const int cur = qMax(0, lw->currentRow());
                const int n = lw->count();
                int next = cur;
                if (cachedLayout == LayoutThumbCards) {
                    next = CoreLogic::findVerticalNeighborRow(
                        cur, n, cardCols,
                        lw->gridSize().width(), lw->gridSize().height(),
                        key == Qt::Key_Down
                    );
                } else {
                    next = cur + (key == Qt::Key_Down ? cardCols : -cardCols);
                    if (next >= n) {
                        next = cur % cardCols;
                    } else if (next < 0) {
                        const int col = cur % cardCols;
                        int target = (cardRows - 1) * cardCols + col;
                        if (target >= n) target = n - 1;
                        next = target;
                    }
                }
                lw->setCurrentRow(next);
            } else if (searchMode) {
                // 搜索模式下左右方向键用于移动输入框光标，保留 ↑/↓ 浏览单行搜索结果
                cycleSelection(key == Qt::Key_Down);
            }
            return;
        }
        if (searchMode) {
            cycleSelection(key == Qt::Key_Down);
            return;
        }
        if (isEsdfVertical) {
            return;
        }
        if (auto item = lw->currentItem()) {
            auto center = lw->visualItemRect(item).center();
            // 转发映射到WheelEvent；伪造事件的 angleDelta 与 eventFilter 中读取的轴保持一致（x 分量）
            auto wheelEvent = new QWheelEvent(center, lw->mapToGlobal(center), {},
                                              {key == Qt::Key_Up ? 120 : -120, 0},
                                              Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::postEvent(lw, wheelEvent);
        }
    } else if (!searchMode && (key == Qt::Key_Left || key == Qt::Key_Right)) {
        // 左右循环选择（完整处理而非仅边界）：钩子转发的合成事件直达本函数，
        // 不经过列表控件的原生光标移动，因此这里需要处理全部位置
        cycleSelection(key == Qt::Key_Right);
    }
    QWidget::keyPressEvent(event);
}

bool Widget::forceShow() {
    QElapsedTimer fgTimer;
    if (kTimingEnabled) fgTimer.start();
    const bool wasHidden = !isVisible();
    if (wasHidden && fadeAnim) {
        fadeAnim->stop();
        if (!Theme::isReduceMotionEnabled()) {
            setWindowOpacity(0.35);
        } else {
            setWindowOpacity(1.0);
        }
    }
    // 优先采用无动画闪烁的焦点获取机制：
    // 模拟空按键输入以获得 Windows 前台转移许可，杜绝 showMinimized/showNormal 触发 DWM 最小化恢复动画和闪烁
    INPUT input = {.type = INPUT_KEYBOARD};
    SendInput(1, &input, sizeof(INPUT));

    SetWindowPos(hWnd(), HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    SetForegroundWindow(hWnd());
    show();
    raise();
    activateWindow();

    if (wasHidden && fadeAnim && !Theme::isReduceMotionEnabled()) {
        fadeAnim->setStartValue(0.35);
        fadeAnim->setEndValue(1.0);
        fadeAnim->start();
    }

    // 严禁调用 showMinimized()/showNormal() 强刷焦点：
    // 最小化会触发系统 DWM 广播并打断 Chromium DirectComposition 硬件视频交换链，导致 YouTube 播放器白屏/黑屏。
    // 采用 AttachThreadInput 标准安全方案进行前台协同接管（加 IsHungAppWindow 防护避免挂起窗口拖死主线程）：
    if (!isForeground()) {
        HWND hFore = GetForegroundWindow();
        DWORD foreThread = hFore ? GetWindowThreadProcessId(hFore, nullptr) : 0;
        DWORD curThread = GetCurrentThreadId();
        if (foreThread && foreThread != curThread && !IsHungAppWindow(hFore)) {
            AttachThreadInput(curThread, foreThread, TRUE);
            SetForegroundWindow(hWnd());
            SetWindowPos(hWnd(), HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
            AttachThreadInput(curThread, foreThread, FALSE);
        } else {
            SetForegroundWindow(hWnd());
            SetWindowPos(hWnd(), HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
        }
    }
    updateSelectionLens(false);
    updateThumbnailForCurrentItem();
    if (cachedLayout == LayoutThumbCards)
        syncCardThumbnails();
    if (kTimingEnabled)
        qInfo().nospace() << "[timing] forceShow " << fgTimer.elapsed() << "ms foreground=" << isForeground();
    return isForeground();
}

/// show App description under the icon
void Widget::showLabelForItem(QListWidgetItem* item) {
    if (!item) {
        ui->label->clear();
        ui->label->adjustSize();
        updateQuickActionRects();
        return;
    }

    // 底部标签：显示窗口自身标题；标题为空时兜底为进程描述
    auto info = item->data(Qt::UserRole).value<WindowInfo>();
    QString text = info.title;
    if (text.isEmpty())
        text = Util::getFileDescription(info.exePath);

    // macOS 风格：标题超出面板可用宽度时中部省略（…）；卡片模式为左侧 [🔍]+计数胶囊与右侧 [−][×] 预留对称空间
    const int sideReserve = (cachedLayout != LayoutGrid)
        ? (this->width() >= 520 ? 210 : 140)
        : 32;
    const int maxTextWidth = qMax(40, this->width() - sideReserve);
    const QFontMetrics fm(ui->label->font());
    ui->label->setText(fm.elidedText(text, Qt::ElideMiddle, maxTextWidth));
    ui->label->adjustSize();

    // macOS 核心规范：底部标题水平【绝对居中】，不随选中项左右跳动抖动！
    auto labelRect = ui->label->rect();
    labelRect.moveTop(lw->y() + lw->height() + kCellLabelGap);
    labelRect.moveLeft((this->width() - labelRect.width()) / 2);

    ui->label->move(labelRect.topLeft());
    updateQuickActionRects();
}

void Widget::reloadLabelFont() {
    // Windows 11 优先使用光学可变西文字体 Segoe UI Variable Display，中文自动回落 Microsoft YaHei UI
    const QStringList Fonts = {"Segoe UI Variable Display", "Segoe UI Variable Text", "Microsoft YaHei UI", "Microsoft YaHei", "Segoe UI", "Consolas"};
    auto labelFont = ui->label->font();
    auto fontSize = CFG.get("label/font_size", 10.5).toDouble(); // 默认 10.5pt（100% 缩放下即 14px，视觉更饱满清晰）
    if (fontSize <= 0)
        fontSize = 10.5;
    labelFont.setPointSizeF(fontSize);
    const QString customFF = CFG.get("label/font_family", QString()).toString().trimmed();
    QStringList families;
    if (!customFF.isEmpty())
        families << customFF;
    families << Fonts;
    labelFont.setFamilies(families);

    // 默认 Bold (700)，字骨饱满扎实，同时支持在 config.ini [label] 节自由定制
    const auto weightCfg = CFG.get("label/font_weight", "bold").toString().trimmed().toLower();
    int weight = 700;
    if (!weightCfg.isEmpty()) {
        if (weightCfg == "bold" || weightCfg == "b" || weightCfg == "700")
            weight = 700;
        else if (weightCfg == "normal" || weightCfg == "regular" || weightCfg == "n" || weightCfg == "400")
            weight = 400;
        else if (weightCfg == "medium" || weightCfg == "m" || weightCfg == "500")
            weight = 500;
        else if (weightCfg == "semibold" || weightCfg == "demibold" || weightCfg == "600")
            weight = 600;
        else {
            bool ok = false;
            const int num = weightCfg.toInt(&ok);
            if (ok && num >= 100 && num <= 900)
                weight = num;
        }
        if (weight <= 0) {
            weight = 700;
            qWarning() << "Invalid label/font_weight (expect 100~900/bold/medium/normal):" << weightCfg;
        }
    }
    labelFont.setWeight(QFont::Weight(weight));
    ui->label->setFont(labelFont);
    qDebug() << labelFont.families();
    qDebug() << "Label Actual Font:" << QFontInfo(labelFont).family();
}

void Widget::setupLabelFont() {
    reloadLabelFont();
    connect(&CFG, &ConfigManager::configEdited, this, &Widget::reloadLabelFont);
}

void Widget::applyLayoutModeToListWidget() {
    if (!lw) return;
    if (lw->viewMode() != QListView::IconMode)
        lw->setViewMode(QListView::IconMode); // 三种中轴对称模式统一使用 IconMode，避免重置 gridSize
    lw->setMovement(QListView::Static);
    lw->setFlow(QListView::LeftToRight);
    lw->setUniformItemSizes(cachedLayout == LayoutGrid);
    lw->setResizeMode(QListView::Fixed);
    lw->setFrameShape(QFrame::NoFrame);
    lw->setContentsMargins(0, 0, 0, 0);
    lw->setSpacing(0);
    lw->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    lw->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    lw->setStyleSheet(QStringLiteral(R"(
        QListWidget {
            background-color: transparent;
            border: none;
            outline: none;
        }
    )"));
    if (iconDelegate) {
        iconDelegate->setLayoutMode(cachedLayout);
    }
    if (centeredLw && cachedLayout != LayoutThumbCards) {
        centeredLw->setCenteredGrid(false);
    }
}

void Widget::updateSearchBarStyle() {
    if (!searchEdit) return;
    const bool tinted = (CFG.getGlassStyle() == GlassTinted);
    QString bg;
    QString border;
    QString text;
    QString focusBorder = cachedIsDark ? QStringLiteral("rgba(10, 132, 255, 0.85)") : QStringLiteral("rgba(0, 122, 255, 0.85)");
    if (cachedIsDark) {
        bg = tinted ? QStringLiteral("rgba(255, 255, 255, 0.14)") : QStringLiteral("rgba(255, 255, 255, 0.10)");
        border = QStringLiteral("rgba(255, 255, 255, 0.22)");
        text = QStringLiteral("rgba(248, 248, 252, 0.96)");
    } else {
        bg = tinted ? QStringLiteral("rgba(255, 255, 255, 0.82)") : QStringLiteral("rgba(255, 255, 255, 0.65)");
        border = QStringLiteral("rgba(0, 0, 0, 0.14)");
        text = QStringLiteral("rgba(22, 22, 26, 0.96)");
    }
    searchEdit->setStyleSheet(QStringLiteral(R"(
        QLineEdit#switcherSearchEdit {
            background-color: %1;
            border: 1px solid %2;
            border-radius: 16px;
            padding: 0px 14px;
            color: %3;
            font-size: 13px;
            font-weight: 500;
            selection-background-color: rgba(10, 132, 255, 0.65);
        }
        QLineEdit#switcherSearchEdit:focus {
            border: 1.5px solid %4;
        }
    )").arg(bg, border, text, focusBorder));
}

/// 应用当前弹出任务窗口颜色（默认深色）：底部标题颜色、列表选中/悬停/描边色、面板与列表重绘
void Widget::applyTheme() {
    Theme::refreshSystemVisualSettings();
    cachedIsDark = Theme::isSwitcherDark();
    cachedTransparent = Theme::isTransparencyEnabled();
    cachedThumbMode = CFG.getThumbnailMode();
    cachedLayout = CFG.getSwitcherLayout();

    // 窗口材质：支持 Windows 11/10 DWM 磨砂模糊（遵循系统「透明效果」开关）
    setWindowBlur(hWnd(), cachedTransparent);
    applyWindowContinuousRegion(hWnd(), QRectF(rect()), 24.0, devicePixelRatioF(), cachedTransparent);
    ui->label->setStyleSheet(QStringLiteral("color: %1;").arg(Theme::labelColor().name()));
    applyLayoutModeToListWidget();
    updateSearchBarStyle();
    if (iconDelegate) {
        iconDelegate->setColors(
            Theme::hoverFill(),
            Theme::hoverStroke(),
            cachedIsDark
        );
    }
    if (popupWidget) {
        popupWidget->applyTheme();
    }
    if (lw)
        lw->viewport()->update();
    update(); // 面板 Liquid Glass 底色/折光描边重绘
}

void Widget::keyReleaseEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Alt) {
        groupWindowOrder.clear(); // for Alt + `
        // 双切窗模式：经典「松开 Alt 即切」模式（!pinned）下释放 Alt 立即确认切换；
        // 默认「驻留模式」（pinned）下松开 Alt 保持显示，由 Enter/空格/点击确认、Esc 取消
        if (this->isVisible() && !pinned) {
            switchToCurrentItem();
            event->accept();
            return;
        }
        QWidget::keyReleaseEvent(event);
        return;
    }
    QWidget::keyReleaseEvent(event);
}

void Widget::mousePressEvent(QMouseEvent* event) {
    if (this->isVisible()) {
        if (event->button() == Qt::LeftButton) {
            if (!quickSearchRect.isEmpty() && quickSearchRect.contains(event->position())) {
                setSearchMode(!searchMode);
                event->accept();
                return;
            }
            if (!quickCloseRect.isEmpty() && quickCloseRect.contains(event->position())) {
                closeCurrentItem();
                event->accept();
                return;
            }
            if (!quickMinRect.isEmpty() && quickMinRect.contains(event->position())) {
                toggleMinimizeCurrentItem();
                event->accept();
                return;
            }
        }
        if (!stageRect.isEmpty() && stageRect.contains(event->pos())) {
            if (event->button() == Qt::LeftButton) {
                Util::armClickShield(QGuiApplication::styleHints()->mouseDoubleClickInterval() + 100);
                qInfo() << "Stage preview clicked -> switch to current window";
                switchToCurrentItem();
                event->accept();
                return;
            } else if (event->button() == Qt::MiddleButton) {
                qInfo() << "Stage preview middle-clicked -> close current window";
                closeCurrentItem();
                event->accept();
                return;
            }
        }
    }
    QWidget::mousePressEvent(event);
}

void Widget::setStageHovered(bool hovered) {
    if (stageHovered == hovered) return;
    stageHovered = hovered;
    if (stageHovered || hoveredQuickBtn != 0) {
        setCursor(Qt::PointingHandCursor);
    } else {
        unsetCursor();
    }
    if (stageHoverAnim && this->isVisible() && !Theme::isReduceMotionEnabled()) {
        stageHoverAnim->stop();
        stageHoverAnim->setStartValue(stageHoverProgress);
        stageHoverAnim->setEndValue(stageHovered ? 1.0 : 0.0);
        stageHoverAnim->start();
    } else {
        if (stageHoverAnim) stageHoverAnim->stop();
        stageHoverProgress = stageHovered ? 1.0 : 0.0;
        if (!stageRect.isEmpty())
            update(stageRect.adjusted(-4, -4, 4, 4));
    }
}

void Widget::mouseMoveEvent(QMouseEvent* event) {
    int nextQuick = 0;
    if (this->isVisible()) {
        if (!quickCloseRect.isEmpty() && quickCloseRect.contains(event->position()))
            nextQuick = 2;
        else if (!quickMinRect.isEmpty() && quickMinRect.contains(event->position()))
            nextQuick = 1;
        else if (!quickSearchRect.isEmpty() && quickSearchRect.contains(event->position()))
            nextQuick = 3;
    }
    if (hoveredQuickBtn != nextQuick) {
        hoveredQuickBtn = nextQuick;
        const QRect dirty = quickMinRect.united(quickCloseRect).united(quickSearchRect).toAlignedRect().adjusted(-4, -4, 4, 4);
        if (!dirty.isEmpty()) update(dirty);
        if (nextQuick == 1) {
            QToolTip::showText(event->globalPosition().toPoint(), QStringLiteral("最小化 / 还原选中窗口"), this);
        } else if (nextQuick == 2) {
            QToolTip::showText(event->globalPosition().toPoint(), QStringLiteral("关闭选中窗口 (Ctrl+W)"), this);
        } else if (nextQuick == 3) {
            QToolTip::showText(event->globalPosition().toPoint(),
                               searchMode ? QStringLiteral("退出搜索 (Esc)") : QStringLiteral("搜索窗口 (/ 或 Ctrl+F)"),
                               this);
        } else {
            QToolTip::hideText();
        }
    }

    const bool inStage = this->isVisible() && nextQuick == 0 && !stageRect.isEmpty() && stageRect.contains(event->pos());
    setStageHovered(inStage);
    if (nextQuick != 0 || inStage)
        setCursor(Qt::PointingHandCursor);
    else
        unsetCursor();
    QWidget::mouseMoveEvent(event);
}

void Widget::leaveEvent(QEvent* event) {
    if (hoveredQuickBtn != 0) {
        hoveredQuickBtn = 0;
        QToolTip::hideText();
        const QRect dirty = quickMinRect.united(quickCloseRect).united(quickSearchRect).toAlignedRect().adjusted(-4, -4, 4, 4);
        if (!dirty.isEmpty()) update(dirty);
    }
    setStageHovered(false);
    QWidget::leaveEvent(event);
    // 若先前鼠标停留在面板上而焦点已被其他热键抢走，光标移出时自动收起防止变成僵尸置顶窗
    if (this->isVisible() && !isForeground()) {
        const bool overPopup = popupWidget && popupWidget->isVisible() && popupWidget->underMouse();
        if (!overPopup) {
            pinned = false;
            hide();
        }
    }
}

void Widget::updateQuickActionRects() {
    if (!ui || !ui->label) {
        quickMinRect = QRectF();
        quickCloseRect = QRectF();
        quickSearchRect = QRectF();
        return;
    }
    constexpr qreal kBtnSize = 24.0;
    constexpr qreal kGap = 6.0;
    constexpr qreal kSideMargin = 20.0;
    const qreal footerH = qMax<qreal>(kBtnSize, ui->label->height());
    const qreal centerY = (ui->label->height() > 0)
        ? (ui->label->y() + (ui->label->height() - kBtnSize) * 0.5)
        : (this->height() - kSideMargin - footerH * 0.5 - kBtnSize * 0.5);

    const QRectF searchCandidate(kSideMargin, centerY, kBtnSize, kBtnSize);
    if (ui->label->text().isEmpty() || searchCandidate.right() + 10 < ui->label->geometry().left()) {
        quickSearchRect = searchCandidate;
    } else {
        quickSearchRect = QRectF();
    }

    const QRectF closeCandidate(this->width() - kSideMargin - kBtnSize, centerY, kBtnSize, kBtnSize);
    const QRectF minCandidate(closeCandidate.left() - kGap - kBtnSize, centerY, kBtnSize, kBtnSize);
    if (ui->label->text().isEmpty() || minCandidate.left() > ui->label->geometry().right() + 10) {
        quickCloseRect = closeCandidate;
        quickMinRect = minCandidate;
    } else {
        quickCloseRect = QRectF();
        quickMinRect = QRectF();
    }
}

void Widget::setSearchMode(bool active) {
    if (searchMode == active) {
        if (active && searchEdit)
            searchEdit->setFocus(Qt::OtherFocusReason);
        return;
    }
    searchMode = active;
    KeyboardHooker::s_searchActive.store(active, std::memory_order_release);

    if (active) {
        pinned = true; // 搜索模式下保持面板驻留（即使处于 release_alt 切窗模式）
        if (searchEdit) {
            QSignalBlocker b(searchEdit);
            searchEdit->clear();
            searchEdit->show();
        }
        relayoutGeometry();
        if (searchEdit)
            searchEdit->setFocus(Qt::OtherFocusReason);
    } else {
        if (iconDelegate) iconDelegate->setSearchQuery({});
        if (searchEdit) {
            QSignalBlocker b(searchEdit);
            searchEdit->clear();
            searchEdit->hide();
        }
        if (this->isVisible()) {
            populateListFromWindows(allWindows, nullptr, 0, true);
            this->setFocus(Qt::OtherFocusReason);
        }
    }
    update();
}

void Widget::applySearchFilter() {
    if (!searchMode || !searchEdit) return;
    const QString query = searchEdit->text();
    if (iconDelegate) iconDelegate->setSearchQuery(query);
    QList<WindowInfo> filtered;
    filtered.reserve(allWindows.size());
    for (const auto& info : allWindows) {
        if (CoreLogic::matchesWindowFilter(query, info.title, info.exePath, info.appName)) {
            filtered.append(info);
        }
    }
    annotateAppGroups(filtered);
    populateListFromWindows(filtered, nullptr, filtered.isEmpty() ? -1 : 0, true);
    if (filtered.isEmpty()) {
        ui->label->clear();
        hideThumbnails();
        updateSelectionLens(false);
        updateQuickActionRects();
    }
    update();
}

void Widget::updateSelectionLens(bool animate) {
    if (!lw) return;
    auto* cur = lw->currentItem();
    if (!cur) {
        lensCurrentRect = QRectF();
        lensTargetRect = QRectF();
        if (lensAnim) lensAnim->stop();
        update();
        return;
    }

    const QRect itemRect = lw->visualItemRect(cur);
    if (!itemRect.isValid()) return;
    const QRectF target(
        lw->viewport()->mapTo(this, itemRect.topLeft()),
        QSizeF(itemRect.size())
    );
    const QRectF prevUnion = lensCurrentRect.united(target);
    lensTargetRect = target;

    if (!animate || !this->isVisible() || lensCurrentRect.isEmpty() || !lensAnim || Theme::isReduceMotionEnabled()) {
        if (lensAnim) lensAnim->stop();
        lensCurrentRect = target;
        update(prevUnion.toAlignedRect().adjusted(-6, -6, 6, 6));
        return;
    }

    if (lensCurrentRect == target) return;
    lensAnim->stop();
    lensStartRect = lensCurrentRect;
    lensAnim->setStartValue(0.0);
    lensAnim->setEndValue(1.0);
    lensAnim->start();
}

void Widget::paintEvent(QPaintEvent*) { // 不绘制会导致鼠标穿透背景
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    // macOS 26.2 (Tahoe / Liquid Glass)：连续超椭圆玻璃主体（r=24）+ 动态镜面流光 + 外暗内亮双描边
    const QPointF* focusPt = nullptr;
    QPointF computedFocus;
    if (!lensCurrentRect.isEmpty()) {
        computedFocus = QPointF(lensCurrentRect.center().x(), stageRect.isEmpty() ? 24.0 : stageRect.bottom() + 28.0);
        focusPt = &computedFocus;
    }
    Theme::paintLiquidGlassSurface(painter, QRectF(rect()), 24.0, cachedIsDark, cachedTransparent, focusPt);

    // 方案 2：macOS 26 同心内凹光学舞台井（r=14 连续超椭圆 + 平滑悬停微光）
    if (cachedThumbMode == ThumbnailIntegrated && !stageRect.isEmpty()) {
        const QRectF stageBox = QRectF(stageRect).adjusted(-2.0, -2.0, 2.0, 2.0);
        Theme::paintLiquidGlassStageWell(painter, stageBox, 14.0, stageHoverProgress, cachedIsDark);

        if (!stageThumbnail || !stageTargetHwnd || !IsWindow(stageTargetHwnd)) {
            painter.setPen(Theme::stageEmptyText(cachedIsDark));
            QFont f = painter.font();
            f.setPointSize(10);
            painter.setFont(f);
            painter.drawText(stageRect, Qt::AlignCenter, QStringLiteral("窗口已最小化或暂无实时画面"));
        }
    }

    // 面板左下角对称圆形玻璃搜索微按钮（[🔍] Spotlight 即时过滤）+ 轻量窗口计数徽标
    if (!quickSearchRect.isEmpty()) {
        const bool hovered = (hoveredQuickBtn == 3);
        const bool active = searchMode;
        QColor fill = cachedIsDark ? QColor(255, 255, 255, 20) : QColor(0, 0, 0, 12);
        QColor stroke = cachedIsDark ? QColor(255, 255, 255, 38) : QColor(0, 0, 0, 22);
        QColor glyph = cachedIsDark ? QColor(245, 245, 248, 205) : QColor(42, 42, 46, 205);
        if (active || hovered) {
            fill = QColor(0x0A, 0x84, 0xFF, active ? 220 : 185);
            stroke = QColor(255, 255, 255, 95);
            glyph = Qt::white;
        }
        painter.setPen(QPen(stroke, 1.0));
        painter.setBrush(fill);
        painter.drawEllipse(quickSearchRect);

        painter.setPen(QPen(glyph, 1.5, Qt::SolidLine, Qt::RoundCap));
        painter.setBrush(Qt::NoBrush);
        const QPointF c = quickSearchRect.center();
        painter.drawEllipse(QPointF(c.x() - 1.2, c.y() - 1.2), 3.6, 3.6);
        painter.drawLine(QPointF(c.x() + 1.5, c.y() + 1.5), QPointF(c.x() + 4.3, c.y() + 4.3));

        if (!allWindows.isEmpty() && ui && ui->label && lw) {
            const QString countText = searchMode
                ? QStringLiteral("%1/%2").arg(lw->count()).arg(allWindows.size())
                : QString::number(allWindows.size());
            QFont countFont = painter.font();
            countFont.setFamilies({QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas"), QStringLiteral("Segoe UI Variable Text")});
            countFont.setPixelSize(11);
            countFont.setWeight(QFont::Medium);
            painter.setFont(countFont);
            const QFontMetrics countFm(countFont);
            const qreal pillW = qMax<qreal>(22.0, countFm.horizontalAdvance(countText) + 12.0);
            const QRectF pillRect(quickSearchRect.right() + 6.0, quickSearchRect.center().y() - 10.0, pillW, 20.0);
            if (ui->label->text().isEmpty() || pillRect.right() + 10.0 < ui->label->geometry().left()) {
                const QPainterPath pillPath = Util::continuousRoundedRectPath(pillRect, 10.0);
                painter.setPen(QPen(cachedIsDark ? QColor(255, 255, 255, 34) : QColor(0, 0, 0, 20), 1.0));
                painter.setBrush(cachedIsDark ? QColor(255, 255, 255, 16) : QColor(0, 0, 0, 10));
                painter.drawPath(pillPath);
                painter.setPen(cachedIsDark ? QColor(240, 240, 248, 195) : QColor(48, 48, 56, 195));
                painter.drawText(pillRect, Qt::AlignCenter, countText);
            }
        }
    }

    // 面板右下角 macOS 风格圆形玻璃微操作按钮（[−] 最小化/还原、[×] 关闭）
    if (!quickMinRect.isEmpty() && !quickCloseRect.isEmpty()) {
        auto paintQuickBtn = [&](const QRectF& r, int btnId, bool isClose) {
            const bool hovered = (hoveredQuickBtn == btnId);
            QColor fill = cachedIsDark ? QColor(255, 255, 255, 20) : QColor(0, 0, 0, 12);
            QColor stroke = cachedIsDark ? QColor(255, 255, 255, 38) : QColor(0, 0, 0, 22);
            QColor glyph = cachedIsDark ? QColor(245, 245, 248, 200) : QColor(42, 42, 46, 200);
            if (hovered) {
                if (isClose) {
                    fill = QColor(0xFF, 0x45, 0x3A, 220);
                    stroke = QColor(255, 255, 255, 90);
                    glyph = Qt::white;
                } else {
                    fill = QColor(0xFF, 0x9F, 0x0A, 215);
                    stroke = QColor(255, 255, 255, 90);
                    glyph = Qt::white;
                }
            }
            painter.setPen(QPen(stroke, 1.0));
            painter.setBrush(fill);
            painter.drawEllipse(r);

            painter.setPen(QPen(glyph, 1.5, Qt::SolidLine, Qt::RoundCap));
            const QPointF c = r.center();
            if (isClose) {
                painter.drawLine(QPointF(c.x() - 3.6, c.y() - 3.6), QPointF(c.x() + 3.6, c.y() + 3.6));
                painter.drawLine(QPointF(c.x() + 3.6, c.y() - 3.6), QPointF(c.x() - 3.6, c.y() + 3.6));
            } else {
                painter.drawLine(QPointF(c.x() - 4.0, c.y()), QPointF(c.x() + 4.0, c.y()));
            }
        };
        paintQuickBtn(quickMinRect, 1, false);
        paintQuickBtn(quickCloseRect, 2, true);
    }

    // 网格模式下在底栏显示状态胶囊（紧凑列表模式已在行尾自带胶囊，避免重复）
    if (lw && cachedLayout == LayoutGrid) {
        if (auto* cur = lw->currentItem()) {
            const auto info = cur->data(Qt::UserRole).value<WindowInfo>();
            qreal rightAnchor = !quickMinRect.isEmpty() ? (quickMinRect.left() - 8.0) : (width() - 22.0);
            auto paintFooterBadge = [&](const QString& labelText, qreal badgeW, bool blueAccent) {
                if (!ui || !ui->label) return;
                const QRectF badgeRect(rightAnchor - badgeW, ui->label->y() + (ui->label->height() - 22.0) * 0.5, badgeW, 22.0);
                if (badgeRect.left() <= ui->label->geometry().right() + 8) return;
                const QPainterPath badgePath = Util::continuousRoundedRectPath(badgeRect, 11.0);
                if (blueAccent) {
                    painter.setPen(QPen(cachedIsDark ? QColor(10, 132, 255, 130) : QColor(0, 122, 255, 100), 1.0));
                    painter.setBrush(cachedIsDark ? QColor(10, 132, 255, 62) : QColor(0, 122, 255, 28));
                } else {
                    painter.setPen(QPen(cachedIsDark ? QColor(255, 255, 255, 44) : QColor(0, 0, 0, 24), 1.0));
                    painter.setBrush(cachedIsDark ? QColor(255, 255, 255, 22) : QColor(0, 0, 0, 14));
                }
                painter.drawPath(badgePath);
                painter.setPen(blueAccent
                    ? (cachedIsDark ? QColor(175, 218, 255, 240) : QColor(0, 96, 215, 235))
                    : (cachedIsDark ? QColor(245, 245, 248, 215) : QColor(42, 42, 46, 210)));
                QFont badgeFont = painter.font();
                badgeFont.setPixelSize(11);
                badgeFont.setWeight(QFont::Medium);
                painter.setFont(badgeFont);
                painter.drawText(badgeRect, Qt::AlignCenter, labelText);
                rightAnchor = badgeRect.left() - 6.0;
            };
            if (info.isMinimized)
                paintFooterBadge(QStringLiteral("已最小化"), 64.0, false);
            if (info.isOnOtherDesktop)
                paintFooterBadge(QStringLiteral("跨桌面"), 56.0, true);
        }
    }

    // 搜索无匹配空状态
    if (searchMode && lw && lw->count() == 0) {
        painter.setPen(Theme::stageEmptyText(cachedIsDark));
        QFont emptyFont = painter.font();
        emptyFont.setPixelSize(13);
        emptyFont.setWeight(QFont::Medium);
        painter.setFont(emptyFont);
        painter.drawText(lw->geometry(), Qt::AlignCenter, QStringLiteral("未找到匹配的窗口 · 按 Esc 清空搜索"));
    }

    // macOS 26 Liquid Glass 平滑滑动选中聚光透镜（三态专属美学：婴儿蓝超椭圆 / 冷蓝胶囊+锚点 / 同心聚焦卡片光环）
    if (!lensCurrentRect.isEmpty() && lw) {
        painter.save();
        painter.setClipRect(lw->geometry());
        if (cachedLayout == LayoutThumbCards) {
            const QRectF lensRect = lensCurrentRect.adjusted(5.0, 5.0, -5.0, -5.0);
            const QPainterPath lensPath = Util::continuousRoundedRectPath(lensRect, 12.0);
            QLinearGradient fillGrad(lensRect.topLeft(), lensRect.bottomLeft());
            fillGrad.setColorAt(0.0, Theme::listSelectionFillTop());
            fillGrad.setColorAt(1.0, Theme::listSelectionFillBottom());
            painter.setPen(Qt::NoPen);
            painter.setBrush(fillGrad);
            painter.drawPath(lensPath);

            const QColor innerHi = Theme::listSelectionInnerHighlight();
            if (innerHi.alpha() > 0) {
                const QRectF innerRect = lensRect.adjusted(1.0, 1.0, -1.0, -1.0);
                const QPainterPath innerPath = Util::continuousRoundedRectPath(innerRect, 11.0);
                QLinearGradient highlightGrad(innerRect.topLeft(), QPointF(innerRect.left(), innerRect.top() + innerRect.height() * 0.25));
                highlightGrad.setColorAt(0.0, innerHi);
                highlightGrad.setColorAt(1.0, Qt::transparent);
                painter.setPen(QPen(QBrush(highlightGrad), 1.2));
                painter.setBrush(Qt::NoBrush);
                painter.drawPath(innerPath);
            }

            painter.setPen(QPen(Theme::listSelectionAccentBar(), 1.6));
            painter.setBrush(Qt::NoBrush);
            painter.drawPath(lensPath);
        } else {
            const bool isPill = (cachedLayout == LayoutPillCards);
            const QRectF lensRect = isPill
                ? lensCurrentRect.adjusted(3.0, 2.5, -3.0, -2.5)
                : lensCurrentRect.adjusted(1.5, 1.5, -1.5, -1.5);
            const qreal pillR = (lensRect.height() <= 32.0) ? 7.0 : 10.0;
            const QPainterPath lensPath = isPill
                ? Util::continuousRoundedRectPath(lensRect, pillR)
                : Util::squirclePath(lensRect);

            QLinearGradient fillGrad(lensRect.topLeft(), lensRect.bottomLeft());
            fillGrad.setColorAt(0.0, isPill ? Theme::listSelectionFillTop() : Theme::selectionFillTop());
            fillGrad.setColorAt(1.0, isPill ? Theme::listSelectionFillBottom() : Theme::selectionFillBottom());
            painter.setPen(Qt::NoPen);
            painter.setBrush(fillGrad);
            painter.drawPath(lensPath);

            const QColor innerHi = isPill ? Theme::listSelectionInnerHighlight() : Theme::selectionInnerHighlight();
            if (innerHi.alpha() > 0) {
                const QRectF innerRect = lensRect.adjusted(1.0, 1.0, -1.0, -1.0);
                const QPainterPath innerPath = isPill
                    ? Util::continuousRoundedRectPath(innerRect, qMax<qreal>(4.0, pillR - 1.0))
                    : Util::squirclePath(innerRect);
                QLinearGradient highlightGrad(innerRect.topLeft(), QPointF(innerRect.left(), innerRect.top() + innerRect.height() * 0.42));
                highlightGrad.setColorAt(0.0, innerHi);
                highlightGrad.setColorAt(1.0, Qt::transparent);
                painter.setPen(QPen(QBrush(highlightGrad), 1.2));
                painter.setBrush(Qt::NoBrush);
                painter.drawPath(innerPath);
            }

            const QColor strokeCol = isPill ? Theme::listSelectionStroke() : Theme::selectionStroke();
            if (strokeCol.alpha() > 0) {
                painter.setPen(QPen(strokeCol, 1.0));
                painter.setBrush(Qt::NoBrush);
                painter.drawPath(lensPath);
            }

            if (isPill) {
                const qreal barH = qBound<qreal>(10.0, lensRect.height() - 12.0, 18.0);
                const QRectF barRect(lensRect.left() + 3.5, lensRect.center().y() - barH * 0.5, 3.0, barH);
                painter.setPen(Qt::NoPen);
                painter.setBrush(Theme::listSelectionAccentBar());
                painter.drawRoundedRect(barRect, 1.5, 1.5);
            }
        }
        painter.restore();
    }
}

/// 通知前台窗口变化
/// @param hwnd 前台窗口句柄
/// @param source 通知来源, for debug, @b Optional
void Widget::notifyForegroundChanged(HWND hwnd, ForegroundChangeSource source) { // TODO isVisible or AltDown时，关闭前台更新通知
    if (hwnd == this->hWnd()) return;
    // （其实监听前台变化只是为了排序，不需要太精确，可以放松限制）
    // 通过`EVENT_SYSTEM_FOREGROUND`触发时忽略`IsWindowVisible`，因为窗口在创建瞬间可能不可见
    QString path;
    // 单趟复用：过滤通过时已解析出进程路径（pathOut 仅在通过分支写入），不再二次查询（每次前台变化都走这里）
    if (!Util::isWindowAcceptable(hwnd, source == WinEvent, &path)) return;
    // 注：winActiveOrder 的失效清理在 prepareWindowList（每次弹窗时执行，防止无限增长与句柄复用错乱）
    winActiveOrder[path].insert(hwnd, QDateTime::currentDateTime());
    if (!winFirstSeenOrder.contains(hwnd)) {
        winFirstSeenOrder.insert(hwnd, nextSeenSeq++);
    }

    auto sourceStr = QMetaEnum::fromType<ForegroundChangeSource>().valueToKey(source);
    // 注意：不为日志同步求值 getFileDescription——那是 Shell 属性慢查询，而本函数是每次前台变化都会路过
    qDebug() << qUtf8Printable(QString("*ForeWin changed (%1):").arg(sourceStr)) // qUtf8Printable removes quotes ""
            << Util::getWindowTitle(hwnd) << Util::getClassName(hwnd) << path;
} // TODO 控制面板 和 资源管理器 exe是同一个，如何区分图标

/// 通知前台窗口变化（已知进程路径的捷径）：跳过滤镜与进程路径查询——调用点（弹窗条目）已在枚举时过滤并解析过
void Widget::notifyForegroundChanged(HWND hwnd, const QString& knownPath, ForegroundChangeSource source) {
    if (hwnd == this->hWnd()) return;
    if (knownPath.isEmpty()) return; // 与滤镜“空路径窗口不入列表”的语义一致
    winActiveOrder[knownPath].insert(hwnd, QDateTime::currentDateTime());
    if (!winFirstSeenOrder.contains(hwnd)) {
        winFirstSeenOrder.insert(hwnd, nextSeenSeq++);
    }

    auto sourceStr = QMetaEnum::fromType<ForegroundChangeSource>().valueToKey(source);
    qDebug() << qUtf8Printable(QString("*ForeWin changed (%1):").arg(sourceStr))
            << Util::getWindowTitle(hwnd) << Util::getClassName(hwnd) << knownPath;
}

/// 窗口显示事件通知：实时登记首次出现的顶级窗口顺序，使同软件多窗口顺序与任务栏缩略图保持一致
void Widget::notifyWindowShown(HWND hwnd) {
    if (!hwnd || hwnd == this->hWnd() || winFirstSeenOrder.contains(hwnd))
        return;
    if (!IsWindow(hwnd) || GetWindowTextLengthW(hwnd) <= 0)
        return;
    const LONG exStyle = GetWindowLongW(hwnd, GWL_EXSTYLE);
    if (exStyle & WS_EX_TOOLWINDOW)
        return;
    if (GetWindow(hwnd, GW_OWNER) && !(exStyle & WS_EX_APPWINDOW))
        return;
    if (!Util::isWindowAcceptable(hwnd, false))
        return;
    winFirstSeenOrder.insert(hwnd, nextSeenSeq++);
    Util::requestTaskbarOrderRefreshAsync();
}

/// 窗口销毁事件通知：立即清理失效活跃序与同组顺序，若处于弹窗显示状态则实时移除条目
void Widget::notifyWindowDestroyed(HWND hwnd) {
    if (!hwnd || hwnd == this->hWnd()) return;

    for (auto it = winActiveOrder.begin(); it != winActiveOrder.end();) {
        it.value().remove(hwnd);
        if (it.value().isEmpty())
            it = winActiveOrder.erase(it);
        else
            ++it;
    }
    groupWindowOrder.removeAll(hwnd);
    winFirstSeenOrder.remove(hwnd);
    allWindows.erase(std::remove_if(allWindows.begin(), allWindows.end(), [hwnd](const WindowInfo& info) {
        return info.hwnd == hwnd;
    }), allWindows.end());

    // 如果处于显示状态且拥有列表，实时剔除被关闭的窗口项
    if (this->isVisible() && lw) {
        QSignalBlocker blocker(lw);
        bool removed = false;
        for (int i = 0; i < lw->count(); ++i) {
            auto* item = lw->item(i);
            if (item && item->data(Qt::UserRole).value<WindowInfo>().hwnd == hwnd) {
                delete lw->takeItem(i);
                removed = true;
                break;
            }
        }
        blocker.unblock();
        if (removed) {
            if (allWindows.isEmpty()) {
                pinned = false;
                hide();
            } else if (lw->count() == 0) {
                if (searchMode) {
                    ui->label->clear();
                    hideThumbnails();
                    relayoutGeometry();
                    updateSelectionLens(false);
                    update();
                } else {
                    pinned = false;
                    hide();
                }
            } else {
                annotateAppGroups(allWindows);
                reannotateListWidgetGroups(lw);
                relayoutGeometry();
                if (auto* cur = lw->currentItem()) {
                    showLabelForItem(cur);
                    updateSelectionLens(false);
                    if (cachedLayout != LayoutThumbCards)
                        updateThumbnailForCurrentItem();
                }
            }
        }
    }
}

bool Widget::shouldUseTaskbarOrder() const {
    const auto order = CFG.getWindowOrder();
    return (order == OrderTaskbar) || (order == OrderAuto && CFG.getSwitcherLayout() == LayoutThumbCards);
}

/// collect, filter, sort Windows for presentation（支持任务栏固定顺序 + 同软件聚拢，或最近使用 MRU）
QList<WindowInfo> Widget::prepareWindowList() {
    QHash<HWND, QString> pathMap; // 枚举时顺带解析进程路径（单趟完成，避免逐窗口重复查询）
    QHash<HWND, QString> classMap; // 枚举时顺带带回类名（省去逐窗口再次 GetClassName）
    QHash<HWND, bool> otherDesktopMap;
    const bool allDesktops = (CFG.getVirtualDesktopScope() == AllDesktops);
    const auto list = Util::listValidWindows(&pathMap, &classMap, allDesktops, allDesktops ? &otherDesktopMap : nullptr);
    QSet<HWND> validHwnds(list.begin(), list.end());
    // 清理 winActiveOrder 中已失效的 HWND（防无限增长与句柄复用错乱），顺带构建 winOrder（同一趟完成）
    QHash<HWND, QDateTime> winOrder;
    for (auto it = winActiveOrder.begin(); it != winActiveOrder.end();) {
        auto& hwndMap = it.value();
        for (auto hIt = hwndMap.begin(); hIt != hwndMap.end();) {
            if (!validHwnds.contains(hIt.key()))
                hIt = hwndMap.erase(hIt);
            else {
                winOrder.insert(hIt.key(), hIt.value());
                ++hIt;
            }
        }
        if (hwndMap.isEmpty())
            it = winActiveOrder.erase(it);
        else
            ++it;
    }

    for (auto it = winFirstSeenOrder.begin(); it != winFirstSeenOrder.end();) {
        if (!validHwnds.contains(it.key()))
            it = winFirstSeenOrder.erase(it);
        else
            ++it;
    }

    // 记录当前最活跃的前两个有效窗口，供固定排序模式下智能落位光标
    lastMruTopHwnd = nullptr;
    lastMruSecondHwnd = nullptr;
    {
        QList<QPair<QDateTime, HWND>> mruPairs;
        mruPairs.reserve(winOrder.size());
        for (auto it = winOrder.begin(); it != winOrder.end(); ++it) {
            if (it.key() != this->hWnd() && it.value().isValid())
                mruPairs.append({it.value(), it.key()});
        }
        std::sort(mruPairs.begin(), mruPairs.end(), [](const auto& a, const auto& b) {
            return a.first > b.first;
        });
        if (!mruPairs.isEmpty()) lastMruTopHwnd = mruPairs.at(0).second;
        if (mruPairs.size() >= 2) lastMruSecondHwnd = mruPairs.at(1).second;
    }

    const bool useTaskbar = shouldUseTaskbarOrder();
    if (useTaskbar) {
        Util::requestTaskbarOrderRefreshAsync();
    }

    QList<WindowInfo> winList;
    winList.reserve(list.size());
    QSet<QString> activeGroupKeys;
    for (auto hwnd: list) {
        if (hwnd == this->hWnd()) continue; // skip self
        const auto path = pathMap.value(hwnd); // 路径已在枚举（过滤）时解析，不再重复查询
        if (path.isEmpty()) continue; // TODO 可能需要管理员权限
        WindowInfo info;
        info.title = Util::getWindowTitle(hwnd);
        info.className = classMap.value(hwnd);
        info.hwnd = hwnd;
        info.exePath = path;
        info.appName = CoreLogic::extractExeBaseName(path);
        if (useTaskbar) {
            info.aumid = Util::getWindowAumid(hwnd);
        }
        info.isMinimized = static_cast<bool>(IsIconic(hwnd));
        info.isOnOtherDesktop = otherDesktopMap.value(hwnd, false);
        activeGroupKeys.insert(!info.aumid.isEmpty() ? info.aumid.toLower() : info.exePath.toLower());
        winList.append(std::move(info));
    }

    // 冷启动/漏网窗口按真实创建时间（UI 线程/进程创建时刻升序 → 同线程按逆序 Z-order 深层优先）补录首次出现序
    // 无论当前布局如何均提前登记，确保切到缩略图卡片时顺序立刻与任务栏缩略图一致
    {
        struct UnseenItem {
            int enumIdx = 0;
            HWND hwnd = nullptr;
            quint64 ts = 0;
        };
        QList<UnseenItem> unseen;
        for (int i = 0; i < winList.size(); ++i) {
            const HWND hwnd = winList.at(i).hwnd;
            if (!winFirstSeenOrder.contains(hwnd)) {
                unseen.append(UnseenItem{i, hwnd, Util::getWindowCreationTimestamp(hwnd)});
            }
        }
        if (!unseen.isEmpty()) {
            std::sort(unseen.begin(), unseen.end(), [](const UnseenItem& a, const UnseenItem& b) {
                if (a.ts > 0 && b.ts > 0) {
                    const quint64 diff = (a.ts < b.ts) ? (b.ts - a.ts) : (a.ts - b.ts);
                    if (diff > 10000ULL) // 超过 1ms 才认为存在可靠先后差，避免同线程噪声
                        return a.ts < b.ts;
                }
                return a.enumIdx > b.enumIdx; // 同线程/未知时间戳：逆序 Z-order（最先打开沉在底层优先）
            });
            for (const auto& u : unseen) {
                winFirstSeenOrder.insert(u.hwnd, nextSeenSeq++);
            }
        }
    }

    if (useTaskbar) {
        for (auto it = appFirstSeenOrder.begin(); it != appFirstSeenOrder.end();) {
            if (!activeGroupKeys.contains(it.key()))
                it = appFirstSeenOrder.erase(it);
            else
                ++it;
        }
        const auto taskbarEntries = Util::getCachedTaskbarOrder();
        QList<CoreLogic::WindowSortKey> keys;
        keys.reserve(winList.size());
        for (int i = 0; i < winList.size(); ++i) {
            const auto& info = winList.at(i);
            const QString gKey = !info.aumid.isEmpty() ? info.aumid.toLower() : info.exePath.toLower();
            if (!appFirstSeenOrder.contains(gKey))
                appFirstSeenOrder.insert(gKey, nextSeenSeq++);

            CoreLogic::WindowSortKey k;
            k.originalIndex = i;
            k.groupKey = gKey;
            k.taskbarRank = CoreLogic::matchTaskbarRank(taskbarEntries, info.aumid, info.exePath, info.appName, info.title);
            k.appFirstSeen = appFirstSeenOrder.value(gKey);
            k.winFirstSeen = winFirstSeenOrder.value(info.hwnd);
            keys.append(std::move(k));
        }

        const auto sortedIdx = CoreLogic::sortIndicesTaskbarOrder(keys);
        QList<WindowInfo> ordered;
        ordered.reserve(winList.size());
        for (int idx : sortedIdx)
            ordered.append(winList.at(idx));
        winList = std::move(ordered);
    } else {
        // 按窗口自身最近活跃时间排序（最新在前；无记录者排后，保持枚举序）
        std::stable_sort(winList.begin(), winList.end(), [&winOrder](const WindowInfo& a, const WindowInfo& b) {
            auto timeA = winOrder.value(a.hwnd);
            auto timeB = winOrder.value(b.hwnd);
            if (timeA.isNull() && timeB.isNull()) return false;
            if (timeA.isValid() && timeB.isValid()) return timeA > timeB;
            return timeA.isValid();
        });
    }

    annotateAppGroups(winList);

    return winList;
}

/// 按当前窗口数与屏幕可用区动态计算自适应网格（支持多行 38% 舞台让渡真正回馈单元格高度，以及关窗后自动舒展复原）
void Widget::recomputeAdaptiveGrid(QScreen* screen, int count) {
    if (!screen || count <= 0 || !lw) return;

    const auto avail = screen->availableGeometry();
    const bool isIntegrated = (CFG.getThumbnailMode() == ThumbnailIntegrated);
    const auto metrics = CoreLogic::computeAdaptiveGridMetrics(
        avail.width(), avail.height(), count, isIntegrated,
        ListWidgetMargin.left(), ListWidgetMargin.top(), kCellLabelGap
    );

    itemsPerRow = metrics.perRow;
    if (iconDelegate)
        iconDelegate->setGridCellSize(metrics.cell);
    const QSize newGrid(metrics.cell, metrics.cell);
    const bool gridChanged = (lw->gridSize() != newGrid);
    lw->setGridSize(newGrid);
    lw->setIconSize({metrics.icon, metrics.icon});
    lw->setFixedHeight(metrics.rows * metrics.cell);
    lw->setWrapping(metrics.rows > 1); // 单行时关闭换行，避免尺寸抖动导致意外折行

    if (gridChanged) {
        for (int i = 0; i < lw->count(); ++i) {
            if (auto* item = lw->item(i))
                item->setSizeHint(newGrid);
        }
    }

    if (metrics.cell < 80 || metrics.rows > 1)
        qInfo() << "Adaptive layout:" << count << "windows -> rows" << metrics.rows << ", perRow" << metrics.perRow
                << ", cell" << metrics.cell << ", icon" << metrics.icon;
}

void Widget::populateListFromWindows(const QList<WindowInfo>& windows, QScreen* screen, int preferredRow, bool relayout) {
    if (!lw) return;

    cachedLayout = CFG.getSwitcherLayout();
    applyLayoutModeToListWidget();

    if (cachedLayout == LayoutGrid && !windows.isEmpty() && screen) {
        recomputeAdaptiveGrid(screen, windows.size());
    }

    const QSize curGrid = lw->gridSize();
    const QSize targetItemSize = (cachedLayout == LayoutPillCards)
        ? (curGrid.isValid() ? curGrid : QSize(228, 44))
        : (cachedLayout == LayoutThumbCards
            ? (curGrid.isValid() ? curGrid : QSize(320, 220))
            : (curGrid.isValid() ? curGrid : QSize(80, 80)));

    auto resolveIcon = [&](const WindowInfo& info) -> QIcon {
        QIcon icon;
        if (USE_WINDOW_ICON) {
            auto pm = Util::getWindowIcon(info.hwnd);
            if (!pm.isNull())
                icon = QIcon(pm);
        }
        if (icon.isNull()) {
            icon = Util::getCachedIcon(info.exePath, info.hwnd);
            // QQ：在应用图标右下角叠加"当前聊天对象头像"角标（同应用多窗口仍可区分）
            if (info.exePath.endsWith("QQ\\bin\\QQ.exe", Qt::CaseInsensitive)) {
                auto overlay = Util::getWindowIcon(info.hwnd);
                if (!overlay.isNull()) {
                    const auto iSize = lw->iconSize();
                    icon = Util::overlayIcon(icon.pixmap(iSize), overlay, {{iSize.width() / 2, iSize.height() / 2}, iSize / 2});
                }
            }
        }
        return icon;
    };

    lw->setUpdatesEnabled(false); // 批量装配期间关闭视图重绘，消除多余布局计算与刷新开销
    {
        QSignalBlocker blocker(lw);
        const int newCount = windows.size();
        const int oldCount = lw->count();

        // 1. 缩减多余项
        while (lw->count() > newCount) {
            delete lw->takeItem(lw->count() - 1);
        }

        // 2. 复用并就地更新已有项（消除 blind clear 造成的频繁销毁与对象重分配）
        for (int i = 0; i < qMin(oldCount, newCount); ++i) {
            auto* item = lw->item(i);
            const auto oldInfo = item->data(Qt::UserRole).value<WindowInfo>();
            WindowInfo newInfo = windows.at(i);

            const bool sameWindow = (oldInfo.hwnd == newInfo.hwnd);
            const bool samePath = (oldInfo.exePath == newInfo.exePath);
            const bool sameTitle = (oldInfo.title == newInfo.title);
            const bool sameAppName = (oldInfo.appName == newInfo.appName);
            const bool sameAumid = (oldInfo.aumid == newInfo.aumid);
            const bool sameGroup = (oldInfo.isGroupStart == newInfo.isGroupStart && oldInfo.groupSize == newInfo.groupSize);
            const bool sameMin = (oldInfo.isMinimized == newInfo.isMinimized);
            const bool sameDesktop = (oldInfo.isOnOtherDesktop == newInfo.isOnOtherDesktop);
            const bool sameGrid = (item->sizeHint() == targetItemSize);

            if (sameWindow && samePath && sameTitle && sameAppName && sameAumid && sameGroup && sameMin && sameDesktop && sameGrid && oldInfo.appAccent.isValid()) {
                continue;
            }

            if (sameWindow && samePath) {
                if (oldInfo.appAccent.isValid() && sameAumid) {
                    newInfo.appAccent = oldInfo.appAccent;
                } else {
                    const QString accentKey = !newInfo.aumid.isEmpty() ? newInfo.aumid : newInfo.exePath;
                    newInfo.appAccent = Util::getAppAccentColor(accentKey, item->icon());
                }
                item->setData(Qt::UserRole, QVariant::fromValue(newInfo));
                if (!sameGrid)
                    item->setSizeHint(targetItemSize);
                continue;
            }

            const QIcon icon = resolveIcon(newInfo);
            const QString accentKey = !newInfo.aumid.isEmpty() ? newInfo.aumid : newInfo.exePath;
            newInfo.appAccent = Util::getAppAccentColor(accentKey, icon);
            item->setIcon(icon);
            item->setData(Qt::UserRole, QVariant::fromValue(newInfo));
            item->setSizeHint(targetItemSize);
        }

        // 3. 追加新增项
        for (int i = oldCount; i < newCount; ++i) {
            WindowInfo newInfo = windows.at(i);
            const QIcon icon = resolveIcon(newInfo);
            const QString accentKey = !newInfo.aumid.isEmpty() ? newInfo.aumid : newInfo.exePath;
            newInfo.appAccent = Util::getAppAccentColor(accentKey, icon);
            auto* item = new QListWidgetItem(icon, {});
            item->setData(Qt::UserRole, QVariant::fromValue(newInfo));
            item->setSizeHint(targetItemSize);
            lw->addItem(item);
        }
    }
    lw->setUpdatesEnabled(true);

    if (relayout && (lw->count() > 0 || searchMode)) {
        relayoutGeometry(screen);
    }

    if (lw->count() >= 1) {
        const int targetRow = (preferredRow >= 0 && preferredRow < lw->count()) ? preferredRow : 0;
        lw->setCurrentRow(targetRow);
    } else {
        lw->setCurrentRow(-1);
    }
}

bool Widget::prepareListWidget() {
    // 新一轮弹窗交互开始：解除上一轮遗留的"双击屏蔽"（若有），避免其吞掉本轮在同一位置的第一次点击
    Util::disarmClickShield();
    searchMode = false;
    KeyboardHooker::s_searchActive.store(false, std::memory_order_release);
    if (iconDelegate) iconDelegate->setSearchQuery({});
    if (searchEdit) {
        QSignalBlocker b(searchEdit);
        searchEdit->clear();
        searchEdit->hide();
    }

    QElapsedTimer timing;
    if (kTimingEnabled) timing.start();
    auto winList = prepareWindowList();
    allWindows = winList;
    const qint64 tEnum = kTimingEnabled ? timing.restart() : 0;

    // get screen（窗口定位与自适应都需要，提前获取）
    bool displayOnPrimary = (CFG.getDisplayMonitor() == PrimaryMonitor);
    auto screen = displayOnPrimary ?
                  QGuiApplication::primaryScreen() :
                  QGuiApplication::screenAt(QCursor::pos()); // multi-screen support
    if (!screen && !displayOnPrimary) { // fallback to primary screen
        qWarning() << "Cursor Screen nullptr! Fallback to primary";
        screen = QApplication::primaryScreen();
    }
    if (!screen) {
        qWarning() << "Screen nullptr!";
        MacToast::showToast("SwitchTask", "未检测到可用显示器屏幕", MacToast::Type::Warning);
        pinned = false;
        hide(); // 列表不可用 ⇒ 弹窗不驻留（否则空面板会留在屏幕上）
        return false;
    }

    if (winList.isEmpty()) {
        // 无可切换窗口：确保弹窗不驻留（清空后的空面板不能留在屏幕上）
        pinned = false;
        hide();
        return false;
    }

    // 初始选中行：固定任务栏序下卡片不动、选中框自动落到“上一个活跃窗口”；MRU 模式下沿用次席策略
    int initialRow = 0;
    if (shouldUseTaskbarOrder()) {
        QList<quintptr> hwnds;
        hwnds.reserve(winList.size());
        for (const auto& info : winList)
            hwnds.append(reinterpret_cast<quintptr>(info.hwnd));
        initialRow = CoreLogic::pickInitialFocusRow(
            hwnds,
            reinterpret_cast<quintptr>(GetForegroundWindow()),
            reinterpret_cast<quintptr>(lastMruTopHwnd),
            reinterpret_cast<quintptr>(lastMruSecondHwnd)
        );
    } else {
        initialRow = (winList.size() >= 2 && winList.at(0).hwnd == GetForegroundWindow()) ? 1 : 0;
    }
    populateListFromWindows(winList, screen, initialRow, true);
    const qint64 tRest = kTimingEnabled ? timing.restart() : 0;

    if (kTimingEnabled)
        qInfo().nospace() << "[timing] prepareListWidget windows=" << winList.size()
                          << " enum=" << tEnum << "ms populate+layout=" << tRest
                          << "ms total=" << (tEnum + tRest) << "ms";

    return true;
}

/// 重新计算面板几何尺寸与居中位置（条目增减、布局切换或搜索展开时维持 macOS 风格绝对对称）
void Widget::relayoutGeometry(QScreen* targetScreen) {
    if (!lw || (lw->count() == 0 && !searchMode)) return;
    auto* screen = targetScreen;
    if (!screen) {
        screen = QGuiApplication::screenAt(this->geometry().center());
    }
    if (!screen) {
        const bool displayOnPrimary = (CFG.getDisplayMonitor() == PrimaryMonitor);
        screen = displayOnPrimary ?
                      QGuiApplication::primaryScreen() :
                      QGuiApplication::screenAt(QCursor::pos());
    }
    if (!screen) screen = QApplication::primaryScreen();
    if (!screen) return;

    cachedLayout = CFG.getSwitcherLayout();
    applyLayoutModeToListWidget();
    const auto availGeo = screen->availableGeometry();
    const auto thumbMode = CFG.getThumbnailMode();
    cachedThumbMode = thumbMode;
    const bool isIntegrated = (thumbMode == ThumbnailIntegrated);
    const int searchOffset = searchMode ? 42 : 0;

    if (cachedLayout == LayoutPillCards) {
        unregisterAllCardThumbnails();
        const int layoutCount = lw->count();
        const auto m = CoreLogic::computePillCardMetrics(
            availGeo.width(), availGeo.height(), layoutCount, isIntegrated,
            ListWidgetMargin.left(), ListWidgetMargin.top(), kCellLabelGap, searchMode
        );
        cardCols = m.cols;
        cardRows = m.rows;
        itemsPerRow = m.cols;

        if (iconDelegate)
            iconDelegate->setPillCardMetrics(m.cardW, m.cardH, m.iconSize);
        lw->setIconSize({m.iconSize, m.iconSize});

        const QSize cellSize(m.cardW, m.cardH);
        lw->setWrapping(m.rows > 1);
        lw->setGridSize(cellSize);
        for (int i = 0; i < lw->count(); ++i) {
            if (auto* item = lw->item(i))
                item->setSizeHint(cellSize);
        }
        lw->setFixedSize(m.listW + 2, m.listH + 2);

        QRect thisRect(0, 0, m.panelW, m.panelH);
        QPoint opticalCenter = availGeo.center();
        opticalCenter.setY(opticalCenter.y() - qRound(availGeo.height() * 0.045));
        thisRect.moveCenter(opticalCenter);
        if (thisRect.left() < availGeo.left()) thisRect.moveLeft(availGeo.left());
        else if (thisRect.right() > availGeo.right()) thisRect.moveRight(availGeo.right());
        if (thisRect.top() < availGeo.top()) thisRect.moveTop(availGeo.top());
        else if (thisRect.bottom() > availGeo.bottom()) thisRect.moveBottom(availGeo.bottom());

        this->setGeometry(thisRect);
        applyWindowContinuousRegion(hWnd(), QRectF(rect()), 24.0, devicePixelRatioF(), cachedTransparent);

        if (searchEdit && searchMode) {
            const int searchW = qBound(220, this->width() - 48, 420);
            searchEdit->setGeometry((this->width() - searchW) / 2, ListWidgetMargin.top() - 4, searchW, 32);
            searchEdit->show();
        }

        const int stageGap = (isIntegrated && m.stageH > 0) ? (m.stageH + 16) : 0;
        if (isIntegrated && m.stageH > 0) {
            const int stageX = (this->width() - m.stageW) / 2;
            stageRect = QRect(stageX, ListWidgetMargin.top() + searchOffset, m.stageW, m.stageH);
            updateStageThumbnailProperties();
        } else {
            if (stageThumbnail) {
                DwmUnregisterThumbnail(stageThumbnail);
                stageThumbnail = nullptr;
            }
            stageRect = QRect();
        }

        lw->move((this->width() - lw->width()) / 2, ListWidgetMargin.top() + searchOffset + stageGap);
        lw->doItemsLayout();
        showLabelForItem(lw->currentItem());
        updateSelectionLens(false);
        lw->viewport()->update();
        if (this->isVisible() && lw->currentItem())
            updateThumbnailForCurrentItem();
        update();
        return;
    }

    if (cachedLayout == LayoutThumbCards) {
        if (stageThumbnail) {
            DwmUnregisterThumbnail(stageThumbnail);
            stageThumbnail = nullptr;
        }
        stageTargetHwnd = nullptr;
        stageRect = QRect();
        if (popupWidget)
            popupWidget->hidePopup();

        const int layoutCount = lw->count();
        const auto m = CoreLogic::computeThumbCardMetrics(
            availGeo.width(), availGeo.height(), layoutCount,
            ListWidgetMargin.left(), ListWidgetMargin.top(), kCellLabelGap, searchMode
        );
        cardCols = m.cols;
        cardRows = m.rows;
        thumbCardHeaderH = m.headerH;
        itemsPerRow = m.cols;

        if (iconDelegate)
            iconDelegate->setThumbCardMetrics(m.cardW, m.cardH, m.headerH, cachedThumbMode != ThumbnailDisabled);
        lw->setIconSize({44, 44});

        const QSize cellSize(m.cardW, m.cardH);
        lw->setWrapping(m.rows > 1);
        lw->setGridSize(cellSize);
        for (int i = 0; i < lw->count(); ++i) {
            if (auto* item = lw->item(i))
                item->setSizeHint(cellSize);
        }
        lw->setFixedSize(m.listW + 2, m.listH + 2);
        if (centeredLw) {
            centeredLw->setCenteredGrid(true, m.cols, m.cardW, m.cardH);
        }

        QRect thisRect(0, 0, m.panelW, m.panelH);
        QPoint opticalCenter = availGeo.center();
        opticalCenter.setY(opticalCenter.y() - qRound(availGeo.height() * 0.045));
        thisRect.moveCenter(opticalCenter);
        if (thisRect.left() < availGeo.left()) thisRect.moveLeft(availGeo.left());
        else if (thisRect.right() > availGeo.right()) thisRect.moveRight(availGeo.right());
        if (thisRect.top() < availGeo.top()) thisRect.moveTop(availGeo.top());
        else if (thisRect.bottom() > availGeo.bottom()) thisRect.moveBottom(availGeo.bottom());

        this->setGeometry(thisRect);
        applyWindowContinuousRegion(hWnd(), QRectF(rect()), 24.0, devicePixelRatioF(), cachedTransparent);

        if (searchEdit && searchMode) {
            const int searchW = qBound(220, this->width() - 48, 420);
            searchEdit->setGeometry((this->width() - searchW) / 2, ListWidgetMargin.top() - 4, searchW, 32);
            searchEdit->show();
        }

        lw->move((this->width() - lw->width()) / 2, ListWidgetMargin.top() + searchOffset);
        lw->doItemsLayout();
        showLabelForItem(lw->currentItem());
        updateSelectionLens(false);
        lw->viewport()->update();
        if (this->isVisible())
            syncCardThumbnails();
        update();
        return;
    }

    // --- 经典图标网格模式 (LayoutGrid) ---
    unregisterAllCardThumbnails();
    cardCols = 1;
    cardRows = 1;
    const int gridCount = (lw->count() > 0) ? lw->count() : qMax(1, allWindows.size());
    recomputeAdaptiveGrid(screen, gridCount);

    const int cols = itemsPerRow > 0 ? qMin(gridCount, itemsPerRow) : gridCount;
    const int firstOffset = (lw->count() > 0) ? (lw->visualItemRect(lw->item(0)).x() - lw->frameWidth()) : 0;
    int width = lw->gridSize().width() * cols + firstOffset;
    const int maxListW = availGeo.width() - ListWidgetMargin.left() - ListWidgetMargin.right();
    if (width > maxListW) {
        qWarning() << "Panel width clamped:" << width << "->" << maxListW;
        width = maxListW;
    }
    lw->setFixedWidth(qMax(lw->gridSize().width(), width));

    auto lwRect = lw->rect();
    auto thisRect = lwRect.marginsAdded(ListWidgetMargin);

    // macOS 风格：面板宽度至少容纳“当前全部任务标题”的最大宽度（随分辨率动态延展，最大适配 8K）
    {
        const int kLabelTextCap = qMax(1020, qRound(availGeo.width() * 0.60));
        const QFontMetrics fm(ui->label->font());
        int maxTitleW = 0;
        const int titleSource = lw->count();
        for (int i = 0; i < titleSource; ++i) {
            if (auto* item = lw->item(i)) {
                auto info = item->data(Qt::UserRole).value<WindowInfo>();
                QString text = info.title;
                if (text.isEmpty())
                    text = Util::getFileDescription(info.exePath);
                maxTitleW = qMax(maxTitleW, fm.horizontalAdvance(text));
            }
        }
        if (maxTitleW == 0 && searchMode) {
            maxTitleW = 340;
        }
        if (maxTitleW > 0) {
            const int wantW = qMin(maxTitleW, kLabelTextCap) + 32; // 与 showLabelForItem 的 width()-32 严格对齐
            const int maxW = qMax(240, availGeo.width() - 64);
            thisRect.setWidth(qMax(thisRect.width(), qMin(wantW, maxW)));
        }
    }

    // 50% 巨幕响应式：高度随工作区可用高度 50% 动态计算（竖屏/窄屏按 maxStageWLimit/1.78 钳制，绝不触发 qBound 崩溃或出屏）
    const int rows = (itemsPerRow > 0 && gridCount > 0) ? ((gridCount + itemsPerRow - 1) / itemsPerRow) : 1;
    const double stageRatio = (rows > 1) ? 0.38 : 0.50;
    const int maxStageWLimit = qMax(240, availGeo.width() - 64);
    const int rawStageH = isIntegrated ? qMax(200, qRound(availGeo.height() * stageRatio)) : 0;
    const int maxStageHByWidth = isIntegrated ? qMax(180, qRound(maxStageWLimit / 1.78)) : 0;
    const int dynamicStageH = isIntegrated ? qMin(rawStageH, maxStageHByWidth) : 0;
    const int stageHeightWithGap = dynamicStageH > 0 ? (dynamicStageH + 16) : 0;

    if (isIntegrated) {
        const int minStageW = qMin(qRound(dynamicStageH * 1.78), maxStageWLimit);
        const int minIntegratedW = qMin(availGeo.width(), minStageW + ListWidgetMargin.left() + ListWidgetMargin.right());
        thisRect.setWidth(qMax(thisRect.width(), minIntegratedW));
    } else {
        if (stageThumbnail) {
            DwmUnregisterThumbnail(stageThumbnail);
            stageThumbnail = nullptr;
        }
        stageRect = QRect();
    }
    if (thisRect.width() > availGeo.width()) {
        thisRect.setWidth(availGeo.width());
    }

    // macOS 风格：垂直留白近似对称
    {
        const auto fm = QFontMetrics(ui->label->font());
        const int iconInset = (lw->gridSize().width() - lw->iconSize().width()) / 2;
        const int gapBelowText = ListWidgetMargin.top() + iconInset;
        constexpr int kBottomPadTrim = 6;
        const int bottomPad = qMax(0, gapBelowText - fm.descent() - kBottomPadTrim);
        thisRect.setHeight(qMin(availGeo.height(), ListWidgetMargin.top() + searchOffset + stageHeightWithGap + lw->height() + kCellLabelGap + fm.height() + bottomPad));
    }

    QPoint opticalCenter = availGeo.center();
    const int upwardOffset = qRound(availGeo.height() * 0.045);
    opticalCenter.setY(opticalCenter.y() - upwardOffset);
    thisRect.moveCenter(opticalCenter);

    if (thisRect.left() < availGeo.left())
        thisRect.moveLeft(availGeo.left());
    else if (thisRect.right() > availGeo.right())
        thisRect.moveRight(availGeo.right());
    if (thisRect.top() < availGeo.top())
        thisRect.moveTop(availGeo.top());
    else if (thisRect.bottom() > availGeo.bottom())
        thisRect.moveBottom(availGeo.bottom());

    this->setGeometry(thisRect);
    applyWindowContinuousRegion(hWnd(), QRectF(rect()), 24.0, devicePixelRatioF(), cachedTransparent);

    if (searchEdit && searchMode) {
        const int searchW = qBound(220, this->width() - 48, 420);
        searchEdit->setGeometry((this->width() - searchW) / 2, ListWidgetMargin.top() - 4, searchW, 32);
        searchEdit->show();
    }

    if (isIntegrated) {
        const int maxStageW = qBound(240, qMin(availGeo.width() - 64, qRound(dynamicStageH * 2.4)), qMax(240, this->width() - 48));
        const int minStageW = qMin(qRound(dynamicStageH * 1.78), maxStageW);
        const int actualStageW = qBound(minStageW, this->width() - 48, maxStageW);
        const int stageX = (this->width() - actualStageW) / 2;
        stageRect = QRect(stageX, ListWidgetMargin.top() + searchOffset, actualStageW, dynamicStageH);
        updateStageThumbnailProperties();
    }

    lwRect.moveLeft((this->width() - lwRect.width()) / 2); // 水平居中
    lwRect.moveTop(ListWidgetMargin.top() + searchOffset + stageHeightWithGap); // 舞台下方放置列表
    lw->move(lwRect.topLeft());

    showLabelForItem(lw->currentItem());
    updateSelectionLens(false);
    if (this->isVisible() && lw->currentItem())
        updateThumbnailForCurrentItem();
    update(); // 触发面板 Liquid Glass 圆角底色与折光描边重绘
}

bool Widget::requestShow() { // TODO 当前台是开始菜单（Win）时，会导致显示 但无法操控
    // 已显示时只抢前台，不重建列表：WinEvent 兜底路径会在 60ms 内连续调用 4 次，
    // 每次都全量重枚举 + 重建 + 重注册缩略图，纯属浪费（也白占一次钩子时间预算）
    if (isVisible() && !isMinimized()) {
        forceShow();
        return true;
    }
    pinned = false;
    return prepareListWidget() && forceShow();
}

/// pinned 模式呼出：松开按键后保持显示，不随 Alt 释放而切换/隐藏
/// 期间可用 Tab/`/方向键/Vim 键选择，Enter/空格/点击 确认切换，Esc 取消
/// 方案A：Alt+Tab 与 Ctrl+Alt+Tab 均走此路径
void Widget::requestShowPinned() {
    if (pinned && this->isVisible() && !this->isMinimized()) {
        // 已在 pinned 显示中：重复触发不确认（钩子已对自动重复去重，这里防御），
        // 刷新列表继续选择；若被其他窗口抢走了焦点/前台，重新置前（不刷新则可能被压到后面）
        if (!prepareListWidget()) {
            pinned = false;
            return;
        }
        if (!isForeground())
            forceShow(); // 抢回前台（showMinimized/showNormal 组合）
        return;
    }
    pinned = true;
    if (!prepareListWidget()) {
        pinned = false;
        return;
    }
    forceShow();
}

void Widget::requestClose() {
    if (!isVisible())
        return;
    pinned = false;
    hide();
}

/// 单击图标：选中目标并立即切换（鼠标确认路径；事件过滤器与 pressed 信号兜底共用）
void Widget::handleIconClick(QListWidgetItem* item) {
    if (!this->isVisible()) return;
    if (lw->currentItem() != item)
        lw->setCurrentItem(item); // 供 switchToCurrentItem 取目标
    Util::armClickShield(QGuiApplication::styleHints()->mouseDoubleClickInterval() + 100);
    qInfo() << "Click switch -> row" << lw->row(item);
    switchToCurrentItem(); // 立即切换并隐藏
}

/// 中键单击图标：关闭该窗口并移除条目（弹窗保持显示，可连续关闭多个；全部关完自动收起）
void Widget::closeWindowItem(QListWidgetItem* item) {
    if (lw->row(item) < 0) return; // 防御：条目已移除（兜底路径与过滤器竞态时不重复处理）
    auto info = item->data(Qt::UserRole).value<WindowInfo>();
    if (info.hwnd) {
        qInfo() << "Middle-click close ->" << info;
        PostMessage(info.hwnd, WM_CLOSE, 0, 0); // 优雅关闭请求：应用可正常弹保存确认；对更高权限窗口可能被系统拦截
        allWindows.erase(std::remove_if(allWindows.begin(), allWindows.end(), [&](const WindowInfo& w) {
            return w.hwnd == info.hwnd;
        }), allWindows.end());
    }
    {
        QSignalBlocker blocker(lw);
        delete lw->takeItem(lw->row(item)); // 立即移出图标
    }
    if (allWindows.isEmpty()) { // 已无可切换窗口：整体收起
        pinned = false;
        hide();
        return;
    }
    if (lw->count() == 0) {
        if (searchMode) {
            ui->label->clear();
            hideThumbnails();
            relayoutGeometry();
            updateSelectionLens(false);
            update();
            return;
        }
        pinned = false;
        hide();
        return;
    }
    // 实时重算同软件组首标记并重新排版居中，保持对称外观与品牌色锚点一致
    annotateAppGroups(allWindows);
    reannotateListWidgetGroups(lw);
    relayoutGeometry();
    if (auto* cur = lw->currentItem()) {
        showLabelForItem(cur);
        updateSelectionLens(false);
        if (cachedLayout != LayoutThumbCards)
            updateThumbnailForCurrentItem();
    }
}

/// 按 HWND 关闭指定窗口条目（悬浮卡片中键关闭精准匹配）
void Widget::closeWindowByHwnd(HWND hwnd) {
    if (!hwnd || !lw) return;
    for (int i = 0; i < lw->count(); ++i) {
        if (auto* item = lw->item(i); item && item->data(Qt::UserRole).value<WindowInfo>().hwnd == hwnd) {
            closeWindowItem(item);
            return;
        }
    }
}

/// Ctrl+W：关闭当前选中项对应的窗口（无选中时无操作；行为与鼠标中键一致）
void Widget::closeCurrentItem() {
    if (auto* item = lw->currentItem())
        closeWindowItem(item);
}

/// 右下角 [−] 微按钮：最小化/还原当前选中窗口（切换器保持显示，实时更新最小化标识）
void Widget::toggleMinimizeCurrentItem() {
    if (!lw) return;
    auto* item = lw->currentItem();
    if (!item) return;
    auto info = item->data(Qt::UserRole).value<WindowInfo>();
    if (!info.hwnd || !IsWindow(info.hwnd)) return;

    if (IsIconic(info.hwnd)) {
        ShowWindow(info.hwnd, SW_SHOWNOACTIVATE);
        info.isMinimized = false;
    } else {
        ShowWindow(info.hwnd, SW_SHOWMINNOACTIVE);
        info.isMinimized = true;
    }
    item->setData(Qt::UserRole, QVariant::fromValue(info));
    for (auto& w : allWindows) {
        if (w.hwnd == info.hwnd) {
            w.isMinimized = info.isMinimized;
            break;
        }
    }
    lw->viewport()->update();
    if (cachedLayout == LayoutThumbCards)
        syncCardThumbnails();
    else
        updateThumbnailForCurrentItem();
    update();
}

/// 切换到当前选中项对应的窗口并隐藏（Alt 释放与 pinned 确认共用路径）
void Widget::switchToCurrentItem() {
    if (auto item = lw->currentItem()) {
        auto info = item->data(Qt::UserRole).value<WindowInfo>();
        if (info.hwnd) {
            Util::switchToWindow(info.hwnd);
            qInfo() << "Switch to" << info;
        }
    }
    pinned = false; // 已离开 pinned 状态（确认切换后）
    hide(); //! must hide after active target window, or focus may fallback to prev foreground window (like 网易云音乐)
}

/// 循环选择（forward=true 下一个 / false 上一个）——供 keyPressEvent 与 eventFilter 共用，
/// 不依赖列表控件的原生键盘处理（钩子转发的合成事件与被控件消费的按键都从这里走）
void Widget::cycleSelection(bool forward) {
    const int N = lw->count();
    if (N == 0) return;
    int i = lw->currentRow();
    if (i < 0) i = forward ? -1 : 0; // 无选中时：下一个 → 首项；上一个 → 末项
    lw->setCurrentRow((i + (forward ? 1 : -1) + N) % N);
}

void Widget::selectAndSwitchRow(int row) {
    if (!this->isVisible() || !lw || row < 0 || row >= lw->count()) return;
    lw->setCurrentRow(row);
    switchToCurrentItem();
}

/// sort Windows of [Group specified by exePath], by active order (latest first)
void Widget::sortGroupWindows(QList<HWND>& windows, const QString& exePath) {
    auto activeOrdMap = winActiveOrder.value(exePath);
    if (activeOrdMap.isEmpty()) return;
    // sort by active order（stable：无记录者保持既有次序）
    std::stable_sort(windows.begin(), windows.end(), [&activeOrdMap](HWND a, HWND b) {
        return activeOrdMap.value(a) > activeOrdMap.value(b); // default value if not found
    }); // 失效 HWND 的剔除由 prepareWindowList 统一执行（此处排序容忍映射中存在失效项）
}

/// group by exePath, sort by active order (last active first)
QList<HWND> Widget::buildGroupWindowOrder(const QString& exePath) {
    auto windows = Util::listValidWindows(exePath); // filter by path
    sortGroupWindows(windows, exePath);
    return windows;
}

bool Widget::eventFilter(QObject* watched, QEvent* event) {
    if (watched == lw->viewport() && event->type() == QEvent::Resize) {
        updateSelectionLens(false);
        return false;
    }
    if (watched == searchEdit && event->type() == QEvent::KeyPress) {
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        const auto key = keyEvent->key();
        if ((keyEvent->modifiers() & Qt::AltModifier) && key >= Qt::Key_1 && key <= Qt::Key_9) {
            selectAndSwitchRow(key - Qt::Key_1);
            return true;
        }
        if (key == Qt::Key_Escape) {
            setSearchMode(false);
            return true;
        }
        if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            if (lw && lw->currentItem())
                switchToCurrentItem();
            return true;
        }
        if (key == Qt::Key_Tab || key == Qt::Key_Backtab) {
            const bool isShiftPressed = (keyEvent->modifiers() & Qt::ShiftModifier) || key == Qt::Key_Backtab;
            cycleSelection(!isShiftPressed);
            return true;
        }
        if (key == Qt::Key_Up || key == Qt::Key_Down) {
            cycleSelection(key == Qt::Key_Down);
            return true;
        }
        if (key == Qt::Key_W && keyEvent->modifiers() == Qt::ControlModifier) {
            closeCurrentItem();
            return true;
        }
        return false; // 其余字符、退格、方向左右、空格与 IME 输入交由 QLineEdit 原生处理
    }
    if (watched == ui->label && event->type() == QEvent::MouseButtonPress) {
        auto* me = static_cast<QMouseEvent*>(event);
        if (this->isVisible()) {
            if (me->button() == Qt::LeftButton) {
                Util::armClickShield(QGuiApplication::styleHints()->mouseDoubleClickInterval() + 100);
                qInfo() << "Label clicked -> switch to current window";
                switchToCurrentItem();
                return true;
            } else if (me->button() == Qt::MiddleButton) {
                qInfo() << "Label middle-clicked -> close current window";
                closeCurrentItem();
                return true;
            }
        }
    }
    if ((watched == lw || watched == lw->viewport()) && event->type() == QEvent::MouseButtonPress) {
        // 单击=直接切换（用户裁决；双击效果已废除）：左键点在图标上即切换并隐藏。
        // 接收者可能是 listWidget 或其 viewport（鼠标事件的实际接收者是后者）；
        // 坐标统一用屏幕坐标映射回 viewport 坐标系，不依赖事件来自哪个对象
        // 双击的第二下由"点击屏蔽"吞掉（Util::armClickShield），避免其落到切换后的窗口上造成误触
        // 中键（滚轮中键）单击图标 = 关闭该窗口（优雅关闭；不切换、不隐藏弹窗）
        auto* me = static_cast<QMouseEvent*>(event);
        if (this->isVisible() && (me->button() == Qt::LeftButton || me->button() == Qt::MiddleButton)) {
            if (auto* item = lw->itemAt(lw->viewport()->mapFromGlobal(me->globalPosition().toPoint()))) {
                if (me->button() == Qt::MiddleButton)
                    closeWindowItem(item);
                else
                    handleIconClick(item);
                return true; // 消费本次按下
            }
        }
    }
    if ((watched == lw || watched == lw->viewport()) && event->type() == QEvent::MouseMove) {
        // 悬停实时选中：经典图标网格与胶囊卡片模式跟随鼠标预览；缩略图卡片模式保留键盘选中态不被悬停抢占
        if (this->isVisible() && cachedLayout != LayoutThumbCards) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (auto* item = lw->itemAt(lw->viewport()->mapFromGlobal(me->globalPosition().toPoint()))) {
                if (lw->currentItem() != item)
                    lw->setCurrentItem(item);
            }
        }
        return false; // 不消费：保持原生悬停/绘制行为
    }
    if (watched == lw && event->type() == QEvent::KeyPress) {
        // 焦点在列表控件时，确认/取消键不会冒泡到 Widget::keyPressEvent，在此拦截
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        const auto key = keyEvent->key();
        if (this->isVisible() && (key == Qt::Key_Return || key == Qt::Key_Enter || (key == Qt::Key_Space && !searchMode))) {
            if (lw->currentItem())
                switchToCurrentItem();
            return true; // 不再传给列表（空格默认会触发 item 激活/选中变化）
        }
        if (this->isVisible() && key == Qt::Key_Escape) {
            if (searchMode) {
                setSearchMode(false);
                return true;
            }
            pinned = false;
            hide();
            return true;
        }
        if (this->isVisible() && key == Qt::Key_W && keyEvent->modifiers() == Qt::ControlModifier) {
            // Ctrl+W：关闭当前选中的窗口（与鼠标中键等效）
            closeCurrentItem();
            return true;
        }
        // 兜底：焦点在列表控件时，Tab/Backtab/` 会被控件消费（焦点导航/键盘搜索），
        // 不会冒泡到 Widget::keyPressEvent——在此直接执行循环选择（直调比重发事件可靠，
        // 避免被 QWidget::event 的 Tab 焦点切换逻辑二次拦截；正常路径由键盘钩子直接投递）
        if (this->isVisible() && !(keyEvent->modifiers() & Qt::ControlModifier) &&
            (key == Qt::Key_Tab || key == Qt::Key_Backtab || key == Qt::Key_QuoteLeft)) {
            const bool isShiftPressed = (keyEvent->modifiers() & Qt::ShiftModifier) || key == Qt::Key_Backtab;
            cycleSelection(key == Qt::Key_QuoteLeft ? isShiftPressed : !isShiftPressed);
            return true;
        }
    }
    if (watched == lw && event->type() == QEvent::Wheel) {
        auto* wheelEvent = static_cast<QWheelEvent*>(event);
        if (cachedLayout == LayoutPillCards || cachedLayout == LayoutThumbCards) {
            // 零滚动卡片模式：滚轮顺滑切换选中卡片
            const int dy = wheelEvent->angleDelta().y() != 0 ? wheelEvent->angleDelta().y() : wheelEvent->angleDelta().x();
            if (dy != 0)
                cycleSelection(dy < 0);
            return true;
        }
        // 命中判定用 viewport 坐标（与点击路径同一纪律）：滚轮事件可能以 lw 为接收者，
        // 其 position() 为 lw 坐标，与 itemAt() 所需 viewport 坐标相差一个 frameWidth
        auto cursorPos = lw->viewport()->mapFromGlobal(wheelEvent->globalPosition().toPoint());
        if (auto item = lw->itemAt(cursorPos)) {
            if (lw->currentItem() != item)
                lw->setCurrentItem(item);
            auto info = item->data(Qt::UserRole).value<WindowInfo>();
            if (!info.hwnd || !IsWindow(info.hwnd)) return false; // 防御：列表构建后窗口可能已关闭（死句柄的 IsIconic 未定义）

            // 滚轮语义：↑=该窗口置顶预览（不激活）；↓=最小化该窗口（原"同应用窗口轮换"随合并移除）
            bool isRollUp = wheelEvent->angleDelta().x() > 0; // ListWidget的方向改成了从左到右，所以滚轮方向从y()变成x()了；伪造的 keyPress 事件（keyPressEvent 的 Up/Down 分支）同样使用 x 分量，与真实滚轮保持一致
            if (isRollUp) {
                Util::bringWindowToTop(info.hwnd, this->hWnd()); // without activate
                notifyForegroundChanged(info.hwnd, info.exePath, Inner); // 记录为最近使用（与旧滚轮行为一致；路径取自条目，免二次查询）
            } else if (!IsIconic(info.hwnd)) {
                ShowWindow(info.hwnd, SW_SHOWMINNOACTIVE); // minimize
            }
            qDebug() << "Wheel" << isRollUp << info.title << info.hwnd;

            return true; // stop propagation
        }
    }
    return false;
}

/// `forward`: true for restore, false for minimize
void Widget::rotateTaskbarWindowInGroup(const QString& exePath, bool forward, int windows) {
    static constexpr auto mouseEvent = [](DWORD flag) { // 文件内共享：timer 回调 lambda 也要用，不能是块作用域
        // 已迁移至 SendInput（mouse_event 为 legacy API）；不设 MOVE 标志 = 于当前光标位置注入按钮事件，语义与原来一致
        INPUT input = {.type = INPUT_MOUSE};
        input.mi.dwFlags = flag;
        SendInput(1, &input, sizeof(INPUT));
    };
    qDebug() << "(Taskbar)Wheel on:" << exePath << forward << windows;
    if (exePath.isEmpty()) return;
    if (!windows) { // 程序没有打开的窗口，处于关闭状态; 若不拦截，可能造成错误窗口被触发：explorer.exe -> msedge.exe
        qDebug() << "No window for this app";
        return;
    }

    // 原函数内 static 状态已改为成员变量（taskbarLastPath/taskbarLastHwnd/isLastTaskbarForward），避免悬垂句柄污染
    if (taskbarLastPath != exePath) {
        taskbarLastPath = exePath;
        groupWindowOrder.clear();
    }
    if (groupWindowOrder.isEmpty()) {
        groupWindowOrder = buildGroupWindowOrder(exePath);
        taskbarLastHwnd = nullptr;
    }

    if (groupWindowOrder.isEmpty()) {
        qCritical() << "No window in group!" << exePath;
        // 有些软件的窗口是由子进程创建的，如 steam.exe -> steamwebhelper.exe (持有窗口)
        // 但是在任务栏只能获取到父进程steam.exe
        // 这种情况下，需要查找其子进程的路径
        auto childPaths = Util::getChildProcessPaths(exePath);
        if (childPaths.isEmpty()) return;
        if (childPaths.size() == 1) {
            qDebug() << "Try to switch to child process:" << childPaths.first();
            groupWindowOrder = buildGroupWindowOrder(childPaths.first());
        } else {
            // 如果有多个子进程路径，就根据validWindows过滤
            qWarning() << "!Multiple child processes:" << childPaths;
            QSet<QString> validPaths;
            QHash<HWND, QString> pathMap; // 枚举时已解析路径
            // If range-initializer returns a temporary, its lifetime is extended until the end of the loop
            for (auto hwnd: Util::listValidWindows(&pathMap)) {
                if (auto path = pathMap.value(hwnd); !path.isEmpty())
                    validPaths.insert(path.toLower());
            }
            for (auto& path: childPaths) {
                if (validPaths.contains(path.toLower())) {
                    qDebug() << "Try to switch to valid child process:" << path;
                    groupWindowOrder = buildGroupWindowOrder(path);
                    break;
                }
            }
        }
        // TODO 有可能a进程开启b进程之后，a就关闭了，他俩也没有真的父子关系
        //  例如：ksolaunch.exe -> wps.exe
        //  此时只能通过File Description来匹配，均为“WPS Office”
        if (groupWindowOrder.isEmpty()) { // 无力回天
            qWarning() << "No valid window found for" << exePath << "and its child processes"; // 原日语吐槽改为统一日志级别
            return;
        }
    }

    HWND hwnd = nullptr;
    if (!taskbarLastHwnd) {
        hwnd = groupWindowOrder.first();
        if (forward && hwnd == GetForegroundWindow()) // 如果first是前台窗口且forward，则轮换下一个
            hwnd = rotateWindowInGroup(groupWindowOrder, hwnd, true);
    } else {
        if (isLastTaskbarForward == forward)
            hwnd = rotateWindowInGroup(groupWindowOrder, taskbarLastHwnd, forward);
        else
            hwnd = taskbarLastHwnd;
    }
    isLastTaskbarForward = forward;

    // 使用前校验句柄有效性，避免对已关闭窗口操作
    if (hwnd && !IsWindow(hwnd))
        hwnd = nullptr;
    if (!hwnd) {
        taskbarLastHwnd = nullptr;
        return;
    }

    if (forward) {
        if (windows == 1) { // 由于过滤的存在，groupWindowOrder.size() 不一定等于 windows(真实窗口数量)
            // 单窗口情况下，模拟点击呼出，是最保险的
            if ((hwnd != GetForegroundWindow() || IsIconic(hwnd))) { // 若采用SW_SHOWMINNOACTIVE, 则前台窗口不会变化，可能为刚刚最小化的窗口
                // 注入前复核光标仍在任务栏上：本流程含排队/延时（20ms~200ms），光标若已移开，
                // 合成点击会落到其它窗口或桌面上
                if (Util::isTaskbarWindow(Util::topWindowFromPoint(Util::getCursorPos()))) {
                    mouseEvent(MOUSEEVENTF_LEFTDOWN);
                    mouseEvent(MOUSEEVENTF_LEFTUP);
                    qDebug() << "(Taskbar)Switch by click";
                } else {
                    qDebug() << "(Taskbar)Switch skipped: cursor no longer on taskbar";
                }
            }
        } else {
            // 在TaskListThumbnailWnd显示的情况下restore window会导致预览实时刷新，导致卡顿和闪烁
            // 隐藏TaskListThumbnailWnd也无效，会自动show
            // DwmSetWindowAttribute[DWMWA_FORCE_ICONIC_REPRESENTATION, DWMWA_DISALLOW_PEEK], 效果都不好，还是会刷新闪烁

            // 只能采用偷鸡hack，按住左键的情况下，预览窗口会消失
            if (HWND thumbnail = Util::getCurrentTaskListThumbnailWnd(); IsWindowVisible(thumbnail)) {
                qDebug() << "(Taskbar)#Press LButton";
                mouseEvent(MOUSEEVENTF_LEFTDOWN);
                taskbarLeftHeld = true;
                // 由于本程序hook了mouse，所以必须处理全局鼠标事件（in事件循环）
                QTimer::singleShot(20, this, [hwnd]() {
                    if (IsWindow(hwnd))
                        Util::switchToWindow(hwnd, true);
                });

                if (!taskbarReleaseTimer) {
                    taskbarReleaseTimer = new QTimer(this);
                    taskbarReleaseTimer->setSingleShot(true);
                    // 缩短至 35ms（原 200ms），即时释放左键按压，杜绝光标移动时触发系统全局文件/窗口拖拽
                    taskbarReleaseTimer->setInterval(35);
                    taskbarReleaseTimer->callOnTimeout(this, [this]() {
                        if (taskbarLeftHeld) {
                            taskbarLeftHeld = false;
                            mouseEvent(MOUSEEVENTF_LEFTUP);
                            qDebug() << "(Taskbar)#Release LButton";
                        }

                        // 鼠标点击thumbnail之后，其获取焦点，此时若焦点在其窗口组成员中，thumbnail就不会隐藏，这是Windows机制
                        // 只能通过将焦点转移到Taskbar使其隐藏
                        // 直接 HIDE thumbnail 不太行，会导致之后restore窗口时 thumbnail刷新 + 窗口闪烁，闪瞎了
                        QTimer::singleShot(100, this, []() {
                            // 等待thumbnail显示
                            if (HWND thumbnail = Util::getCurrentTaskListThumbnailWnd(); IsWindowVisible(thumbnail)) {
                                if (HWND taskbar = FindWindow(L"Shell_TrayWnd", nullptr))
                                    Util::switchToWindow(taskbar, true);
                            }
                        });
                    });
                }
                taskbarReleaseTimer->stop();
                taskbarReleaseTimer->start();
            } else {
                Util::switchToWindow(hwnd, true);
            }
        }
        qDebug() << "(Taskbar)Switch to" << hwnd << Util::getWindowTitle(hwnd) << Util::getClassName(hwnd);
    } else {
        if (auto normal = rotateNormalWindowInGroup(groupWindowOrder, hwnd, false)) { // skip minimized
            if (normal != hwnd)
                qDebug() << "(Taskbar)Skip minimized" << hwnd << "->" << normal;
            hwnd = normal;
            ShowWindow(hwnd, SW_MINIMIZE); // SW_MINIMIZE 会让焦点自动回落到下一个窗口
            // 当所有窗口隐藏后，getElementUnderMouse() 会变成"CEF-OSC-WIDGET"，但是焦点和前台窗口并不是他，离谱
            // 此时Automation对鼠标下任务栏Element的判定会出错，solution为手动变焦到任务栏（见TaskbarWheelHooker.cpp）
            // SW_SHOWMINNOACTIVE不会切换焦点，即便本窗口已经最小化，但仍然持有焦点；但这不是合理的行为，同时会让QQ Follower反复弹出
            qDebug() << "(Taskbar)Minimize" << hwnd << Util::getWindowTitle(hwnd) << Util::getClassName(hwnd);
        }
    }

    taskbarLastHwnd = hwnd;
}

/// select next(forward)(older) or prev window in group<br>
/// Do nothing, but select HWND
HWND Widget::rotateWindowInGroup(const QList<HWND>& windows, HWND current, bool forward) {
    const auto N = windows.size();
    if (N == 0) return nullptr; // 空列表守卫，避免 first()/取模 UB
    if (N == 1) return windows.first();
    for (int i = 0; i < N; i++) {
        if (windows.at(i) == current) {
            auto next_i = forward ? (i + 1) : (i - 1);
            auto next = windows.at((next_i + N) % N);
            return next;
        }
    }
    return nullptr;
}

/// Select next (including `current`) normal (!minimized) window in group<br>
/// return nullptr if all minimized
HWND Widget::rotateNormalWindowInGroup(const QList<HWND>& windows, HWND current, bool forward) {
    if (windows.isEmpty()) return nullptr; // 空列表守卫
    if (current && !IsWindow(current)) current = nullptr; // 死句柄防御：IsIconic 对死句柄返回值未定义
    for (int i = 0; i < windows.size() && (!current || !IsWindow(current) || IsIconic(current)); ++i) {
        current = current ? rotateWindowInGroup(windows, current, forward) : windows.first();
    }
    return (current && IsWindow(current) && !IsIconic(current)) ? current : nullptr;
}

void Widget::clearGroupWindowOrder() {
    groupWindowOrder.clear();
}

void Widget::scheduleStageNudge(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return;
    Util::nudgeWindowRendering(hwnd);
    if (stageNudgeTimer) {
        stageNudgeStep = 0;
        stageNudgeTimer->start(50);
    }
}

void Widget::updateThumbnailForCurrentItem(bool coalesceHover) {
    if (!isVisible()) return;
    if (coalesceHover && thumbCoalesceTimer) {
        thumbCoalesceTimer->start();
        return;
    }
    if (thumbCoalesceTimer) thumbCoalesceTimer->stop();
    updateThumbnailForCurrentItemNow();
}

void Widget::updateThumbnailForCurrentItemNow() {
    // 仅在实际可见时注册与投射 DWM 缩略图，避免 prepareListWidget() 预选中阶段提前弹出悬浮卡片或重复 DWM IPC
    if (!isVisible()) return;
    const auto mode = CFG.getThumbnailMode();
    cachedThumbMode = mode;
    if (mode == ThumbnailDisabled) {
        hideThumbnails();
        return;
    }

    if (cachedLayout == LayoutThumbCards) {
        if (stageNudgeTimer) stageNudgeTimer->stop();
        if (stageThumbnail) {
            DwmUnregisterThumbnail(stageThumbnail);
            stageThumbnail = nullptr;
        }
        stageTargetHwnd = nullptr;
        if (popupWidget)
            popupWidget->hidePopup();
        syncCardThumbnails();
        update();
        return;
    }
    unregisterAllCardThumbnails();

    auto* item = lw->currentItem();
    if (!item) {
        hideThumbnails();
        return;
    }

    auto info = item->data(Qt::UserRole).value<WindowInfo>();
    if (!info.hwnd || !IsWindow(info.hwnd)) {
        hideThumbnails();
        return;
    }


    if (mode == ThumbnailPopup) {
        if (stageNudgeTimer) stageNudgeTimer->stop();
        if (stageThumbnail) {
            DwmUnregisterThumbnail(stageThumbnail);
            stageThumbnail = nullptr;
        }
        stageTargetHwnd = nullptr;
        if (!popupWidget) {
            popupWidget = new ThumbnailPopupWidget(nullptr);
            connect(popupWidget, &ThumbnailPopupWidget::windowActivated, this, [this](HWND hwnd) {
                if (this->isVisible()) {
                    Util::armClickShield(QGuiApplication::styleHints()->mouseDoubleClickInterval() + 100);
                    Util::switchToWindow(hwnd);
                    pinned = false;
                    hide();
                }
            });
            connect(popupWidget, &ThumbnailPopupWidget::windowCloseRequested, this, [this](HWND hwnd) {
                if (this->isVisible()) {
                    closeWindowByHwnd(hwnd);
                }
            });
        }
        const auto itemRect = lw->visualItemRect(item);
        const QRect globalRect(lw->mapToGlobal(itemRect.topLeft()), itemRect.size());
        auto* screen = QGuiApplication::screenAt(globalRect.center());
        if (!screen) screen = QGuiApplication::primaryScreen();
        popupWidget->showForWindow(info.hwnd, globalRect, screen);
    } else if (mode == ThumbnailIntegrated) {
        if (popupWidget) {
            popupWidget->hidePopup();
        }
        if (stageTargetHwnd != info.hwnd || !stageThumbnail) {
            if (stageNudgeTimer) stageNudgeTimer->stop();
            if (stageThumbnail) {
                DwmUnregisterThumbnail(stageThumbnail);
                stageThumbnail = nullptr;
            }
            stageTargetHwnd = info.hwnd;
            if (stageTargetHwnd && IsWindow(stageTargetHwnd)) {
                QElapsedTimer dwmTimer;
                if (kTimingEnabled) dwmTimer.start();
                HRESULT hr = DwmRegisterThumbnail(hWnd(), stageTargetHwnd, &stageThumbnail);
                if (kTimingEnabled)
                    qInfo().nospace() << "[timing] DwmRegisterThumbnail " << dwmTimer.elapsed() << "ms hr=" << Qt::hex << hr;
                qInfo() << "Stage DwmRegisterThumbnail:" << Qt::hex << hr << "dest:" << hWnd() << "src:" << stageTargetHwnd;
                scheduleStageNudge(stageTargetHwnd);
            }
        }
        if (stageThumbnail) {
            updateStageThumbnailProperties();
        }
        update();
    }
}

void Widget::updateStageThumbnailProperties() {
    if (!stageThumbnail || stageRect.isEmpty() || !stageTargetHwnd || !IsWindow(stageTargetHwnd)) return;

    SIZE srcSize = {0, 0};
    if (FAILED(DwmQueryThumbnailSourceSize(stageThumbnail, &srcSize)) || srcSize.cx <= 0 || srcSize.cy <= 0) {
        RECT rc;
        if (GetWindowRect(stageTargetHwnd, &rc)) {
            srcSize.cx = rc.right - rc.left;
            srcSize.cy = rc.bottom - rc.top;
        }
    }

    const RECT rcSource = Util::computeThumbnailSourceRect(stageTargetHwnd, srcSize);
    const LONG srcW = rcSource.right - rcSource.left;
    const LONG srcH = rcSource.bottom - rcSource.top;

    QRect contentRect = stageRect.adjusted(6, 6, -6, -6);
    QRect fitRect = contentRect;
    if (srcW > 0 && srcH > 0) {
        double aspect = static_cast<double>(srcW) / static_cast<double>(srcH);
        int targetW = contentRect.width();
        int targetH = qRound(targetW / aspect);
        if (targetH > contentRect.height()) {
            targetH = contentRect.height();
            targetW = qRound(targetH * aspect);
        }
        int x = contentRect.left() + (contentRect.width() - targetW) / 2;
        int y = contentRect.top() + (contentRect.height() - targetH) / 2;
        fitRect = QRect(x, y, targetW, targetH);
    }

    const qreal dpr = devicePixelRatioF();
    RECT rcDest;
    rcDest.left   = qRound(fitRect.left() * dpr);
    rcDest.top    = qRound(fitRect.top() * dpr);
    rcDest.right  = qRound((fitRect.left() + fitRect.width()) * dpr);
    rcDest.bottom = qRound((fitRect.top() + fitRect.height()) * dpr);

    if (rcDest.right <= rcDest.left || rcDest.bottom <= rcDest.top) return;

    DWM_THUMBNAIL_PROPERTIES props = {};
    props.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_OPACITY;
    props.rcDestination = rcDest;
    props.opacity = 255;
    props.fVisible = TRUE;
    if (srcW > 0 && srcH > 0) {
        props.dwFlags |= DWM_TNP_RECTSOURCE;
        props.rcSource = rcSource;
    }

    DwmUpdateThumbnailProperties(stageThumbnail, &props);
}

void Widget::syncCardThumbnails() {
    if (!isVisible() || cachedLayout != LayoutThumbCards || cachedThumbMode == ThumbnailDisabled || !lw)
        return;

    QSet<HWND> activeHwnds;
    activeHwnds.reserve(lw->count());
    for (int i = 0; i < lw->count(); ++i) {
        if (auto* item = lw->item(i)) {
            const auto info = item->data(Qt::UserRole).value<WindowInfo>();
            if (info.hwnd && IsWindow(info.hwnd))
                activeHwnds.insert(info.hwnd);
        }
    }

    // 清理已关闭或被搜索过滤掉的缩略图句柄，严格遵循微软 DWM 最佳实践
    for (auto it = cardThumbnails.begin(); it != cardThumbnails.end();) {
        if (!activeHwnds.contains(it.key()) || !IsWindow(it.key())) {
            if (it.value())
                DwmUnregisterThumbnail(it.value());
            it = cardThumbnails.erase(it);
        } else {
            ++it;
        }
    }

    const qreal dpr = devicePixelRatioF();
    QList<CardBadgeItem> badges;
    badges.reserve(lw->count());
    QSet<HWND> noThumbHwnds;
    auto* curItem = lw->currentItem();

    for (int i = 0; i < lw->count(); ++i) {
        auto* item = lw->item(i);
        if (!item) continue;
        const auto info = item->data(Qt::UserRole).value<WindowInfo>();
        if (!info.hwnd || !IsWindow(info.hwnd)) continue;

        HTHUMBNAIL hThumb = cardThumbnails.value(info.hwnd, nullptr);
        if (!hThumb) {
            if (SUCCEEDED(DwmRegisterThumbnail(hWnd(), info.hwnd, &hThumb)) && hThumb) {
                cardThumbnails.insert(info.hwnd, hThumb);
            } else {
                noThumbHwnds.insert(info.hwnd);
                continue;
            }
        }

        const QRect itemRect = lw->visualItemRect(item);
        if (!itemRect.isValid()) continue;
        const QRect cardRect(lw->viewport()->mapTo(this, itemRect.topLeft()), itemRect.size());
        const QRect thumbWell = cardRect.adjusted(10, 5 + thumbCardHeaderH + 2, -10, -10).adjusted(2, 2, -2, -2);
        if (thumbWell.width() <= 8 || thumbWell.height() <= 8) continue;

        // 先探测 DWM 显存缓存尺寸：Win+D 或常规最小化后 DWM 仍完整保留最后一帧画面，照常展示
        SIZE srcSize = {0, 0};
        const bool queried = SUCCEEDED(DwmQueryThumbnailSourceSize(hThumb, &srcSize));
        if (info.isMinimized) {
            if (!(queried && srcSize.cx > 48 && srcSize.cy > 48)) {
                noThumbHwnds.insert(info.hwnd);
                DWM_THUMBNAIL_PROPERTIES props = {};
                props.dwFlags = DWM_TNP_VISIBLE;
                props.fVisible = FALSE;
                DwmUpdateThumbnailProperties(hThumb, &props);
                continue;
            }
        } else if (!queried || srcSize.cx <= 0 || srcSize.cy <= 0) {
            RECT rc{};
            if (GetWindowRect(info.hwnd, &rc)) {
                srcSize.cx = rc.right - rc.left;
                srcSize.cy = rc.bottom - rc.top;
            }
        }

        // 收集左下角浮空毛玻璃应用角标（大卡 36px / 中卡 30px / 密集卡 22px，全档位统一保留）
        const int plinth = (thumbCardHeaderH >= 35) ? 36 : (thumbCardHeaderH >= 30 ? 30 : 22);
        const int inset = (thumbCardHeaderH >= 35) ? 7 : (thumbCardHeaderH >= 30 ? 5 : 4);
        if (thumbWell.width() >= plinth + inset * 2 + 6 &&
            thumbWell.height() >= plinth + inset * 2 + 6) {
            CardBadgeItem b;
            b.hwnd = info.hwnd;
            b.badgeRect = QRectF(
                thumbWell.left() + inset,
                thumbWell.bottom() - inset - plinth + 1,
                plinth,
                plinth
            );
            b.icon = item->icon();
            b.accent = info.appAccent;
            b.isSelected = (item == curItem);
            b.isOtherDesktop = info.isOnOtherDesktop;
            badges.append(std::move(b));
        }

        const RECT rcSource = Util::computeThumbnailSourceRect(info.hwnd, srcSize);
        const LONG srcW = rcSource.right - rcSource.left;
        const LONG srcH = rcSource.bottom - rcSource.top;

        QRect fitRect = thumbWell;
        if (srcW > 0 && srcH > 0) {
            const double aspect = static_cast<double>(srcW) / static_cast<double>(srcH);
            int targetW = thumbWell.width();
            int targetH = qRound(targetW / aspect);
            if (targetH > thumbWell.height()) {
                targetH = thumbWell.height();
                targetW = qRound(targetH * aspect);
            }
            const int x = thumbWell.left() + (thumbWell.width() - targetW) / 2;
            const int y = thumbWell.top() + (thumbWell.height() - targetH) / 2;
            fitRect = QRect(x, y, targetW, targetH);
        }

        RECT rcDest;
        rcDest.left   = qRound(fitRect.left() * dpr);
        rcDest.top    = qRound(fitRect.top() * dpr);
        rcDest.right  = qRound((fitRect.left() + fitRect.width()) * dpr);
        rcDest.bottom = qRound((fitRect.top() + fitRect.height()) * dpr);
        if (rcDest.right <= rcDest.left || rcDest.bottom <= rcDest.top) continue;

        DWM_THUMBNAIL_PROPERTIES props = {};
        props.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_OPACITY;
        props.rcDestination = rcDest;
        props.opacity = info.isOnOtherDesktop ? 215 : (info.isMinimized ? 235 : 255);
        props.fVisible = TRUE;
        if (srcW > 0 && srcH > 0) {
            props.dwFlags |= DWM_TNP_RECTSOURCE;
            props.rcSource = rcSource;
        }
        DwmUpdateThumbnailProperties(hThumb, &props);
    }

    if (iconDelegate && iconDelegate->noThumbHwnds() != noThumbHwnds) {
        iconDelegate->setNoThumbHwnds(noThumbHwnds);
        lw->viewport()->update();
    }

    if (cardBadgeOverlay) {
        cardBadgeOverlay->syncOver(this, badges, cachedIsDark, windowOpacity());
    }
}

void Widget::unregisterAllCardThumbnails() {
    for (auto it = cardThumbnails.begin(); it != cardThumbnails.end(); ++it) {
        if (it.value())
            DwmUnregisterThumbnail(it.value());
    }
    cardThumbnails.clear();
    if (iconDelegate && !iconDelegate->noThumbHwnds().isEmpty())
        iconDelegate->setNoThumbHwnds({});
    if (cardBadgeOverlay)
        cardBadgeOverlay->hide();
}

void Widget::hideThumbnails() {
    if (stageNudgeTimer) stageNudgeTimer->stop();
    if (thumbCoalesceTimer) thumbCoalesceTimer->stop();
    if (popupWidget) popupWidget->hidePopup();
    if (stageThumbnail) {
        DwmUnregisterThumbnail(stageThumbnail);
        stageThumbnail = nullptr;
    }
    stageTargetHwnd = nullptr;
    unregisterAllCardThumbnails();
}
