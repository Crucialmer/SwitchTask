#ifndef WIN_SWITCHER_CONFIGMANAGER_H
#define WIN_SWITCHER_CONFIGMANAGER_H

#include <QSettings>
#include <QApplication>
#include <QDir>
#include "ConfigManagerBase.h"
#include "CoreLogic.h"

// 注意：对于大量使用的类，header-only 模式会导致编译时间过长
#define CFG ConfigManager::instance()

enum DisplayMonitor {
    PrimaryMonitor, // 0 主显示器
    MouseMonitor, // 1 跟随鼠标
    EnumCount // Just for count
};

enum ThemeMode {
    ThemeAuto, // 0 跟随系统深浅色（默认）
    ThemeLight, // 1 强制浅色
    ThemeDark, // 2 强制深色
};

enum ThumbnailMode {
    ThumbnailIntegrated, // 0: 舞台集成预览 (默认推荐)
    ThumbnailPopup,      // 1: 悬浮卡片预览
    ThumbnailDisabled,   // 2: 关闭实时缩略图
    ThumbnailModeCount
};

enum GlassStyle {
    GlassClear,  // 0: 通透 Clear（默认，高透折光质感）
    GlassTinted, // 1: 轻雾 Tinted（macOS 26.1+ 高对比可读轻雾）
};

enum SwitchBehavior {
    SwitchPinned,     // 0: 松开 Alt 保持驻留（默认）
    SwitchReleaseAlt, // 1: 松开 Alt 立即切换（Ctrl+Alt+Tab 仍保持驻留）
};

enum SwitcherLayout {
    LayoutGrid,       // 0: 经典图标网格
    LayoutPillCards,  // 1: 胶囊卡片视图（上方 50% 居中大舞台 + 下方对称胶囊标题卡）
    LayoutThumbCards, // 2: 实时缩略图卡片矩阵（默认；每张卡片内嵌独立 DWM GPU 实时画面）
};

enum WindowOrder {
    OrderAuto,    // 0: 缩略图卡片按任务栏固定序，其余按最近使用（默认）
    OrderTaskbar, // 1: 全部布局按任务栏固定序（同软件聚拢）
    OrderMRU,     // 2: 全部布局按最近使用优先（MRU）
};

enum VirtualDesktopScope {
    CurrentDesktopOnly, // 0: 仅当前虚拟桌面（默认）
    AllDesktops,        // 1: 显示所有虚拟桌面窗口
};

class ConfigManager : public ConfigManagerBase {
    inline static const QString FileName = "config.ini";

public:
    ConfigManager(const ConfigManager&) = delete;
    ConfigManager& operator=(const ConfigManager&) = delete;

    static ConfigManager& instance() {
        // 实时绿色运行模式：配置始终严格保存在程序自身目录下，绝不向 AppData 写入残留文件
        static const auto filePath = QApplication::applicationDirPath() + "/" + FileName;
        static ConfigManager instance{filePath}; // multiple threads safe
        return instance;
    }

public:
    DisplayMonitor getDisplayMonitor() {
        ensureCache();
        return m_cachedMonitor;
    }

    void setDisplayMonitor(DisplayMonitor monitor) {
        set("DisplayMonitor", monitor);
    }

    /// 托盘右键弹出窗口主题：`ThemeMode = auto / light / dark`（也可写 0/1/2；非法值回退 auto 并告警）
    ThemeMode getThemeMode() {
        ensureCache();
        return m_cachedTheme;
    }

    void setThemeMode(ThemeMode mode) {
        QString val = QStringLiteral("auto");
        if (mode == ThemeLight) val = QStringLiteral("light");
        else if (mode == ThemeDark) val = QStringLiteral("dark");
        set("ThemeMode", val);
    }

    /// 弹出任务窗口颜色：`SwitcherThemeMode = dark / light / auto`（默认深色 dark）
    ThemeMode getSwitcherThemeMode() {
        ensureCache();
        return m_cachedSwitcherTheme;
    }

    void setSwitcherThemeMode(ThemeMode mode) {
        QString val = QStringLiteral("dark");
        if (mode == ThemeLight) val = QStringLiteral("light");
        else if (mode == ThemeAuto) val = QStringLiteral("auto");
        set("SwitcherThemeMode", val);
    }

    /// 实时缩略图模式：`thumbnail/mode = integrated / popup / disabled`（以方案2舞台集成为默认设置）
    ThumbnailMode getThumbnailMode() {
        ensureCache();
        return m_cachedThumbMode;
    }

    void setThumbnailMode(ThumbnailMode mode) {
        QString val = QStringLiteral("integrated");
        if (mode == ThumbnailPopup) val = QStringLiteral("popup");
        else if (mode == ThumbnailDisabled) val = QStringLiteral("disabled");
        set("thumbnail/mode", val);
    }

    /// 液态玻璃通透度：`GlassStyle = clear / tinted`（默认 clear）
    GlassStyle getGlassStyle() {
        ensureCache();
        return m_cachedGlassStyle;
    }

    void setGlassStyle(GlassStyle style) {
        set("GlassStyle", style == GlassTinted ? QStringLiteral("tinted") : QStringLiteral("clear"));
    }

    /// Alt+Tab 切窗行为：`SwitchBehavior = pinned / release_alt`（默认 pinned 驻留）
    SwitchBehavior getSwitchBehavior() {
        ensureCache();
        return m_cachedSwitchBehavior;
    }

    void setSwitchBehavior(SwitchBehavior behavior) {
        set("SwitchBehavior", behavior == SwitchReleaseAlt ? QStringLiteral("release_alt") : QStringLiteral("pinned"));
    }

    /// 全屏独占应用（D3D 全屏游戏等）自动放行快捷键：`IgnoreFullscreenApps = true / false`（默认 true）
    bool getIgnoreFullscreenApps() {
        ensureCache();
        return m_cachedIgnoreFullscreen;
    }

    void setIgnoreFullscreenApps(bool enabled) {
        set("IgnoreFullscreenApps", enabled);
    }

    /// 自定义排除进程列表（逗号或分号分隔，如 `mstsc.exe, vmware.exe`）
    QStringList getExcludedProcesses() {
        ensureCache();
        return m_cachedExcludedProcesses;
    }

    /// 切换器布局模式：`SwitcherLayout = cards / pills / grid`（兼容旧版 `list -> pills`；默认 `cards` 缩略图卡片）
    SwitcherLayout getSwitcherLayout() {
        ensureCache();
        return m_cachedLayout;
    }

    void setSwitcherLayout(SwitcherLayout layout) {
        QString val = QStringLiteral("grid");
        if (layout == LayoutPillCards) val = QStringLiteral("pills");
        else if (layout == LayoutThumbCards) val = QStringLiteral("cards");
        set("SwitcherLayout", val);
    }

    /// 窗口排序方式：`WindowOrder = auto / taskbar / mru`（默认 `auto`：缩略图卡片按任务栏固定序，其余按最近使用）
    WindowOrder getWindowOrder() {
        ensureCache();
        return m_cachedWindowOrder;
    }

    void setWindowOrder(WindowOrder order) {
        QString val = QStringLiteral("auto");
        if (order == OrderTaskbar) val = QStringLiteral("taskbar");
        else if (order == OrderMRU) val = QStringLiteral("mru");
        set("WindowOrder", val);
    }

    /// 虚拟桌面窗口范围：`VirtualDesktopScope = current / all`（默认 current）
    VirtualDesktopScope getVirtualDesktopScope() {
        ensureCache();
        return m_cachedDesktopScope;
    }

    void setVirtualDesktopScope(VirtualDesktopScope scope) {
        set("VirtualDesktopScope", scope == AllDesktops ? QStringLiteral("all") : QStringLiteral("current"));
    }

protected:
    void onConfigMutated() override {
        m_cacheValid = false;
    }

private:
    explicit ConfigManager(const QString& filename) : ConfigManagerBase(filename) {}

    void ensureCache() {
        if (m_cacheValid) return;
        m_cacheValid = true;

        int monitor = get("DisplayMonitor", DisplayMonitor::MouseMonitor).toInt();
        if (monitor < 0 || monitor >= DisplayMonitor::EnumCount) {
            qWarning() << "Invalid DisplayMonitor enum" << monitor;
            monitor = DisplayMonitor::MouseMonitor;
        }
        m_cachedMonitor = static_cast<DisplayMonitor>(monitor);

        const auto themeRaw = get("ThemeMode", QStringLiteral("auto")).toString().trimmed().toLower();
        if (themeRaw == "light" || themeRaw == "1")
            m_cachedTheme = ThemeLight;
        else if (themeRaw == "dark" || themeRaw == "2")
            m_cachedTheme = ThemeDark;
        else {
            if (!(themeRaw == "auto" || themeRaw == "0" || themeRaw.isEmpty()))
                qWarning() << "Invalid ThemeMode (expect auto/light/dark), fallback to auto:" << themeRaw;
            m_cachedTheme = ThemeAuto;
        }

        const auto switcherThemeRaw = get("SwitcherThemeMode", QStringLiteral("dark")).toString().trimmed().toLower();
        if (switcherThemeRaw == "light" || switcherThemeRaw == "1")
            m_cachedSwitcherTheme = ThemeLight;
        else if (switcherThemeRaw == "auto" || switcherThemeRaw == "0")
            m_cachedSwitcherTheme = ThemeAuto;
        else {
            if (!(switcherThemeRaw == "dark" || switcherThemeRaw == "2" || switcherThemeRaw.isEmpty()))
                qWarning() << "Invalid SwitcherThemeMode (expect dark/light/auto), fallback to dark:" << switcherThemeRaw;
            m_cachedSwitcherTheme = ThemeDark;
        }

        const auto thumbRaw = get("thumbnail/mode", QStringLiteral("integrated")).toString().trimmed().toLower();
        if (thumbRaw == "popup" || thumbRaw == "floating" || thumbRaw == "1")
            m_cachedThumbMode = ThumbnailPopup;
        else if (thumbRaw == "disabled" || thumbRaw == "none" || thumbRaw == "off" || thumbRaw == "2")
            m_cachedThumbMode = ThumbnailDisabled;
        else {
            if (!(thumbRaw == "integrated" || thumbRaw == "stage" || thumbRaw == "0" || thumbRaw.isEmpty()))
                qWarning() << "Invalid thumbnail/mode (expect integrated/popup/disabled), fallback to integrated:" << thumbRaw;
            m_cachedThumbMode = ThumbnailIntegrated;
        }

        const auto glassRaw = get("GlassStyle", QStringLiteral("clear")).toString().trimmed().toLower();
        if (glassRaw == "tinted" || glassRaw == "1")
            m_cachedGlassStyle = GlassTinted;
        else {
            if (!(glassRaw == "clear" || glassRaw == "0" || glassRaw.isEmpty()))
                qWarning() << "Invalid GlassStyle (expect clear/tinted), fallback to clear:" << glassRaw;
            m_cachedGlassStyle = GlassClear;
        }

        const auto switchRaw = get("SwitchBehavior", QStringLiteral("pinned")).toString().trimmed().toLower();
        if (switchRaw == "release_alt" || switchRaw == "release" || switchRaw == "1")
            m_cachedSwitchBehavior = SwitchReleaseAlt;
        else {
            if (!(switchRaw == "pinned" || switchRaw == "0" || switchRaw.isEmpty()))
                qWarning() << "Invalid SwitchBehavior (expect pinned/release_alt), fallback to pinned:" << switchRaw;
            m_cachedSwitchBehavior = SwitchPinned;
        }

        m_cachedIgnoreFullscreen = get("IgnoreFullscreenApps", true).toBool();
        m_cachedExcludedProcesses = CoreLogic::parseExcludedProcesses(get("ExcludedProcesses", QString()).toString());

        const auto layoutRaw = get("SwitcherLayout", QStringLiteral("cards")).toString().trimmed().toLower();
        if (layoutRaw == "grid" || layoutRaw == "0")
            m_cachedLayout = LayoutGrid;
        else if (layoutRaw == "pills" || layoutRaw == "pill" || layoutRaw == "list" || layoutRaw == "1")
            m_cachedLayout = LayoutPillCards;
        else {
            if (!(layoutRaw == "cards" || layoutRaw == "card" || layoutRaw == "thumb" || layoutRaw == "thumbs" || layoutRaw == "2" || layoutRaw.isEmpty()))
                qWarning() << "Invalid SwitcherLayout (expect cards/pills/grid), fallback to cards:" << layoutRaw;
            m_cachedLayout = LayoutThumbCards;
        }

        const auto desktopRaw = get("VirtualDesktopScope", QStringLiteral("current")).toString().trimmed().toLower();
        if (desktopRaw == "all" || desktopRaw == "1")
            m_cachedDesktopScope = AllDesktops;
        else {
            if (!(desktopRaw == "current" || desktopRaw == "0" || desktopRaw.isEmpty()))
                qWarning() << "Invalid VirtualDesktopScope (expect current/all), fallback to current:" << desktopRaw;
            m_cachedDesktopScope = CurrentDesktopOnly;
        }

        const auto orderRaw = get("WindowOrder", QStringLiteral("auto")).toString().trimmed().toLower();
        if (orderRaw == "taskbar" || orderRaw == "fixed" || orderRaw == "1")
            m_cachedWindowOrder = OrderTaskbar;
        else if (orderRaw == "mru" || orderRaw == "recent" || orderRaw == "2")
            m_cachedWindowOrder = OrderMRU;
        else {
            if (!(orderRaw == "auto" || orderRaw == "0" || orderRaw.isEmpty()))
                qWarning() << "Invalid WindowOrder (expect auto/taskbar/mru), fallback to auto:" << orderRaw;
            m_cachedWindowOrder = OrderAuto;
        }
    }

    bool m_cacheValid = false;
    DisplayMonitor m_cachedMonitor = DisplayMonitor::MouseMonitor;
    ThemeMode m_cachedTheme = ThemeAuto;
    ThemeMode m_cachedSwitcherTheme = ThemeDark;
    ThumbnailMode m_cachedThumbMode = ThumbnailIntegrated;
    GlassStyle m_cachedGlassStyle = GlassClear;
    SwitchBehavior m_cachedSwitchBehavior = SwitchPinned;
    SwitcherLayout m_cachedLayout = LayoutThumbCards;
    WindowOrder m_cachedWindowOrder = OrderAuto;
    VirtualDesktopScope m_cachedDesktopScope = CurrentDesktopOnly;
    bool m_cachedIgnoreFullscreen = true;
    QStringList m_cachedExcludedProcesses;
};

#endif //WIN_SWITCHER_CONFIGMANAGER_H
