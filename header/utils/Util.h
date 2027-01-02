#ifndef WIN_SWITCHER_UTIL_H
#define WIN_SWITCHER_UTIL_H

#include <Windows.h>
#include <QString>
#include <QHash>
#include <QIcon>
#include <QColor>
#include <QPainterPath>
#include <dwmapi.h>
#include <QElapsedTimer>
#include "utils/CoreLogic.h"

namespace Util {
    QString getWindowTitle(HWND hwnd);
    QString getClassName(HWND hwnd);
    bool isWindowElevated(HWND hwnd);
    /// @param knownClassName 已知的窗口类名（枚举等场景已取得时传入，省去一次 GetClassName 系统调用）
    QString getWindowProcessPath(HWND hwnd, const QString& knownClassName = {});
    QList<QString> getChildProcessPaths(const QString& exePath);
    QString getFileDescription(const QString& path);
    bool isTopMost(HWND hwnd);
    void switchToWindow(HWND hwnd, bool force = false);
    void bringWindowToTop(HWND hwnd, HWND hWndInsertAfter = HWND_TOPMOST);
    /// 获取 DWM_CLOAKED 标志位原因（DWM_CLOAKED_APP / DWM_CLOAKED_SHELL / DWM_CLOAKED_INHERITED；0 表示未隐藏）
    DWORD getWindowCloakedReason(HWND hwnd);
    /// @param pathOut 非空时输出窗口进程路径（枚举等场景已解析过时，调用方免去重复查询）
    /// @param classOut 非空时输出窗口类名（枚举时已取得，调用方免去再次查询）
    /// @param includeOtherDesktops 为 true 时保留位于其他有效虚拟桌面的窗口（DWM_CLOAKED_SHELL）
    /// @param isOnOtherDesktopOut 非空时输出该窗口是否位于其他虚拟桌面
    bool isWindowAcceptable(HWND hwnd,
                            bool skipVisibleCheck = false,
                            QString* pathOut = nullptr,
                            QString* classOut = nullptr,
                            bool includeOtherDesktops = false,
                            bool* isOnOtherDesktopOut = nullptr);
    /// @param pathMap 非空时填充 [hwnd] = 进程路径；@param classMap 非空时填充 [hwnd] = 类名（枚举时顺带取得）
    /// @param includeOtherDesktops 为 true 时枚举其他有效虚拟桌面上的窗口
    /// @param otherDesktopMap 非空时填充 [hwnd] = 是否位于其他虚拟桌面
    QList<HWND> enumWindows(QHash<HWND, QString>* pathMap = nullptr,
                            QHash<HWND, QString>* classMap = nullptr,
                            bool includeOtherDesktops = false,
                            QHash<HWND, bool>* otherDesktopMap = nullptr);
    QList<HWND> enumChildWindows(HWND hwnd);
    /// @param pathMap 非空时填充 [hwnd] = 进程路径；@param classMap 非空时填充 [hwnd] = 类名（同上）
    /// @param includeOtherDesktops 为 true 时包含其他有效虚拟桌面上的窗口
    /// @param otherDesktopMap 非空时填充 [hwnd] = 是否位于其他虚拟桌面
    QList<HWND> listValidWindows(QHash<HWND, QString>* pathMap = nullptr,
                                 QHash<HWND, QString>* classMap = nullptr,
                                 bool includeOtherDesktops = false,
                                 QHash<HWND, bool>* otherDesktopMap = nullptr);
    QList<HWND> listValidWindows(const QString& exePath);
    QList<HWND> findTopWindows(const QString& className, const QString& title = QString());
    QIcon getJumboIcon(const QString& filePath);
    QIcon getCachedIcon(const QString& path, HWND hwnd);
    void startIconPrefetch(); // 后台图标预取：工作线程提前提取图标，避免弹窗时首次同步等待
    /// 布防“双击屏蔽”：msecs 内吞掉与当前光标位置（物理坐标，±6px）同点的下一次鼠标左键按下/释放。
    /// 用于“单击即切换”后，废掉双击的第二下，避免其落到切换后的窗口上造成误触
    void armClickShield(int msecs);
    /// 解除“双击屏蔽”（弹窗每次打开时调用：新一轮交互的点击不得被上一轮的屏蔽误吞）
    void disarmClickShield();
    bool processClickShield(WPARAM wParam, LPARAM lParam);
    QPixmap getWindowIcon(HWND hwnd);
    bool setWindowRoundCorner(HWND hwnd, DWM_WINDOW_CORNER_PREFERENCE pvAttribute = DWMWCP_ROUND);
    bool isKeyPressed(int vkey);
    QIcon overlayIcon(const QPixmap& icon, const QPixmap& overlay, const QRect& overlayRect);
    HWND topWindowFromPoint(const POINT& pos);
    POINT getCursorPos();
    HWND getCurrentTaskListThumbnailWnd();
    bool isTaskbarWindow(HWND hwnd);
    /// 超椭圆（squircle）路径：连续曲率圆角，macOS 风格方圆角（用于选中底绘制；按尺寸归一化缓存）
    QPainterPath squirclePath(const QRectF& rect, qreal exponent = 5.0);
    /// macOS 26 连续曲率圆角矩形（CALayerCornerCurve.continuous 等效超椭圆贝塞尔平滑过渡，按尺寸+半径缓存）
    QPainterPath continuousRoundedRectPath(const QRectF& rect, qreal radius);
    /// 检测 Windows 辅助功能/个性化「透明效果」是否开启（关闭时回退至高对比度实体表面，符合 macOS 26 HIG）
    bool isSystemTransparencyEnabled();
    /// 检测 Windows 是否关闭「动画效果」（开启 Reduce Motion 时降级滑动/上浮过渡为即时反馈）
    bool isSystemReduceMotionEnabled();
    /// 检测当前是否处于全屏独占 Direct3D 应用/游戏状态（用于免打扰放行系统热键）
    bool isFullscreenExclusiveActive();
    /// 唤醒目标窗口渲染管道（针对 Chrome/Edge/视频播放/全屏等 DirectComposition/MPO 场景，防后台冻结与黑屏）
    void nudgeWindowRendering(HWND hwnd);
    /// 计算去除 Win32 隐形缩放阴影边后的纯净 DWM 缩略图源区域（最小化或异常时回退全尺寸）
    RECT computeThumbnailSourceRect(HWND targetHwnd, const SIZE& srcSize);
    /// 获取窗口的 AppUserModelID（优先读窗口属性存储，回退进程 AUMID；失败返回空）
    QString getWindowAumid(HWND hwnd);
    /// 获取窗口所属 UI 线程（优先）或进程的真实创建时间戳（FILETIME 100ns，失败返回 0）
    quint64 getWindowCreationTimestamp(HWND hwnd);
    /// 启动后台任务栏按钮顺序刷新（UI Automation 异步扫描 Shell_TrayWnd，零阻塞呼出切换器）
    void startTaskbarOrderRefresh();
    /// 节流请求一次异步任务栏顺序刷新（最小间隔 1500ms）
    void requestTaskbarOrderRefreshAsync();
    /// 获取最近一次缓存的任务栏按钮顺序快照（线程安全）
    QList<CoreLogic::TaskbarOrderEntry> getCachedTaskbarOrder();
    /// 从应用图标提取主品牌色（HSV 12 桶加权 + LRU 缓存；黑白灰等中性图标返回无效 QColor）
    QColor getAppAccentColor(const QString& key, const QIcon& icon);
} // Util

#endif //WIN_SWITCHER_UTIL_H
