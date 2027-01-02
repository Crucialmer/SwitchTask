#ifndef WIN_SWITCHER_WIDGET_H
#define WIN_SWITCHER_WIDGET_H

#include <QWidget>
#include <Windows.h>
#include <dwmapi.h>
#include <QListWidget>
#include <QDebug>
#include <QDateTime>
#include <QColor>
#include <QRectF>
#include <QTimer>
#include "utils/ConfigManager.h"

struct WindowInfo {
    QString title;
    QString className;
    HWND hwnd = nullptr;
    QString exePath; // 所属进程路径（图标回退/标签兜底用）
    QString appName; // 预解析的可执行文件基础名（紧凑列表副标题，零磁盘 I/O）
    QString aumid;   // AppUserModelID（任务栏固定顺序匹配与同应用分组键）
    QColor appAccent; // 图标提取的主品牌色（缩略图卡片顶栏微光与分组锚点）
    bool isGroupStart = false; // 是否为同软件分组的第一张卡片
    int groupSize = 1;         // 所属连续分组的窗口数
    bool isMinimized = false;
    bool isOnOtherDesktop = false;
};

// C++17 inline: 防止重定义
inline QDebug operator<<(QDebug dbg, const WindowInfo& info) {
    dbg.nospace() << "WindowInfo(" << info.title << ", " << info.className << ", " << info.hwnd << ", " << info.exePath << ")";
    return dbg.space();
}

Q_DECLARE_METATYPE(WindowInfo) // for QVariant

QT_BEGIN_NAMESPACE

namespace Ui {
    class Widget;
}

QT_END_NAMESPACE

class IconOnlyDelegate;
class CenteredGridListWidget;
class QLineEdit;
class QVariantAnimation;
class ThumbnailPopupWidget;
class CardBadgeOverlay;

class Widget : public QWidget {
    Q_OBJECT

protected:
    bool event(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void moveEvent(QMoveEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

public:
    enum ForegroundChangeSource {
        WinEvent,
        Inner,
    };

    Q_ENUM(ForegroundChangeSource) // for QMetaEnum, to QString

public:
    explicit Widget(QWidget* parent = nullptr);
    QList<WindowInfo> prepareWindowList(); // 每个窗口独立一项
    bool prepareListWidget();
    Q_INVOKABLE bool requestShow();
    Q_INVOKABLE void requestShowPinned(); // Ctrl+Alt+Tab：松开按键后保持显示，Enter/点击确认，Esc 取消
    Q_INVOKABLE void requestClose();      // 呼出状态下再次按 Alt+Tab 关闭切换器
    void notifyForegroundChanged(HWND hwnd, ForegroundChangeSource source);
    /// 已知进程路径的捷径（如弹窗条目自带的 exePath）：跳过滤镜与路径查询，直接记录（条目已通过枚举过滤）
    void notifyForegroundChanged(HWND hwnd, const QString& knownPath, ForegroundChangeSource source);
    void notifyWindowShown(HWND hwnd);
    void notifyWindowDestroyed(HWND hwnd);

    HWND hWnd() { return (HWND) winId(); }

    bool isForeground() { return GetForegroundWindow() == hWnd(); }

    ~Widget() override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void rotateTaskbarWindowInGroup(const QString& exePath, bool forward, int windows);
    void clearGroupWindowOrder();

private:
    bool forceShow();
    /// 执行"切换到当前选中项"并隐藏（Alt释放与pinned确认共用）
    void switchToCurrentItem();
    /// 单击图标：选中并立即切换（鼠标确认路径；事件过滤器与 pressed 信号兜底共用）
    void handleIconClick(QListWidgetItem* item);
    /// 中键单击图标：关闭该窗口（WM_CLOSE 优雅关闭）并移除条目（事件过滤器与 pressed 信号兜底共用）
    void closeWindowItem(QListWidgetItem* item);
    /// 按 HWND 关闭指定窗口条目（悬浮卡片中键关闭精准匹配）
    void closeWindowByHwnd(HWND hwnd);
    /// Ctrl+W：关闭当前选中项对应的窗口（与中键单击等效）
    void closeCurrentItem();
    /// 最小化/还原当前选中项对应的窗口（右下角 [−] 微按钮）
    void toggleMinimizeCurrentItem();
    /// 循环选择（forward=true 下一个 / false 上一个）
    void cycleSelection(bool forward);
    /// 直接选中并切换到指定索引行（1-9 / Alt+1-9 瞬切）
    void selectAndSwitchRow(int row);
    /// 按窗口数与屏幕可用区动态计算自适应网格（支持多行让渡与关窗回弹恢复）
    void recomputeAdaptiveGrid(QScreen* screen, int count);
    /// 重新计算面板几何尺寸与居中位置（条目增减时维持 macOS 风格绝对对称）
    void relayoutGeometry(QScreen* targetScreen = nullptr);
    void showLabelForItem(QListWidgetItem* item);
    void setupLabelFont();
    void reloadLabelFont();
    void setStageHovered(bool hovered);
    void updateSelectionLens(bool animate);
    void updateQuickActionRects();
    void setSearchMode(bool active);
    void applySearchFilter();
    void populateListFromWindows(const QList<WindowInfo>& windows, QScreen* screen, int preferredRow = -1, bool relayout = true);
    void applyLayoutModeToListWidget();
    void updateSearchBarStyle();
    void updateThumbnailForCurrentItem(bool coalesceHover = false);
    void updateThumbnailForCurrentItemNow();
    void scheduleStageNudge(HWND hwnd);
    void hideThumbnails();
    /// 应用当前深浅色主题：底部标题颜色、选中/悬停/描边色、面板与列表重绘
    void applyTheme();
    bool shouldUseTaskbarOrder() const;
    void sortGroupWindows(QList<HWND>& windows, const QString& exePath);
    QList<HWND> buildGroupWindowOrder(const QString& exePath);
    static HWND rotateWindowInGroup(const QList<HWND>& windows, HWND current, bool forward = true);
    static HWND rotateNormalWindowInGroup(const QList<HWND>& windows, HWND current, bool forward = true);

private:
    Ui::Widget* ui;
    CenteredGridListWidget* centeredLw = nullptr;
    QListWidget* lw = nullptr;
    int itemsPerRow = 0; // 当前布局的每行条目数（0 = 单行，由 recomputeAdaptiveGrid 计算）
    IconOnlyDelegate* iconDelegate = nullptr; // 列表 delegate（自绘 macOS 26 Liquid Glass 聚光透镜与图标）
    const QMargins ListWidgetMargin{24, 24, 24, 24}; // 左/上/右参与布局；bottom 为 marginsAdded 占位（底边距由“文字等距”规则动态计算）
    /// exePath -> (HWND, time)
    QHash<QString, QHash<HWND, QDateTime>> winActiveOrder;
    QHash<QString, quint64> appFirstSeenOrder;
    QHash<HWND, quint64> winFirstSeenOrder;
    quint64 nextSeenSeq = 1;
    HWND lastMruTopHwnd = nullptr;
    HWND lastMruSecondHwnd = nullptr;
    QList<HWND> groupWindowOrder; // for Alt+` 同组窗口切换

    // --- Liquid Glass 主题、滑动透镜与舞台微光状态缓存（applyTheme 更新；paintEvent 零 QSettings 读取）---
    bool cachedIsDark = true;
    bool cachedTransparent = true;
    bool stageHovered = false;
    qreal stageHoverProgress = 0.0;
    QVariantAnimation* stageHoverAnim = nullptr;
    QRectF lensCurrentRect;
    QRectF lensStartRect;
    QRectF lensTargetRect;
    QVariantAnimation* lensAnim = nullptr;
    QRectF quickMinRect;
    QRectF quickCloseRect;
    QRectF quickSearchRect;
    int hoveredQuickBtn = 0; // 0=无, 1=最小化/还原, 2=关闭, 3=搜索

    // --- v4.4 三态中轴对称布局、实时多路缩略图卡片、即时搜索与入场淡入状态 ---
    SwitcherLayout cachedLayout = LayoutThumbCards;
    int cardCols = 1;
    int cardRows = 1;
    int thumbCardHeaderH = 36;
    QHash<HWND, HTHUMBNAIL> cardThumbnails;
    CardBadgeOverlay* cardBadgeOverlay = nullptr;
    QList<WindowInfo> allWindows;
    QLineEdit* searchEdit = nullptr;
    bool searchMode = false;
    QVariantAnimation* fadeAnim = nullptr;

    // --- 状态：替代原函数内 static（跨调用存活、存在悬垂/污染风险）---
    // rotateTaskbarWindowInGroup 状态
    QString taskbarLastPath;
    HWND taskbarLastHwnd = nullptr;
    bool isLastTaskbarForward = true;
    bool taskbarLeftHeld = false;
    QTimer* taskbarReleaseTimer = nullptr;
    // Ctrl+Alt+Tab pinned 模式：松开按键后保持显示，Enter/点击确认，Esc 取消
    bool pinned = false;

    // --- 实时窗口缩略图组件 ---
    ThumbnailMode cachedThumbMode = ThumbnailIntegrated;
    ThumbnailPopupWidget* popupWidget = nullptr; // 方案 1：macOS 26 悬浮微型卡片（按需懒加载）
    HTHUMBNAIL stageThumbnail = nullptr;         // 方案 2：macOS 26 舞台集成 DWM 缩略图
    HWND stageTargetHwnd = nullptr;
    QRect stageRect;
    QTimer* stageNudgeTimer = nullptr;
    int stageNudgeStep = 0;
    QTimer* thumbCoalesceTimer = nullptr;
    void updateStageThumbnailProperties();
    void syncCardThumbnails();
    void unregisterAllCardThumbnails();
};

#endif //WIN_SWITCHER_WIDGET_H
