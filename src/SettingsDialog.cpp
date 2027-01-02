#include "SettingsDialog.h"
#include "utils/MacTitleBar.h"
#include "utils/MacControls.h"
#include "utils/ConfigManager.h"
#include "utils/Startup.h"
#include "utils/Theme.h"
#include "utils/setWindowBlur.h"
#include "utils/Util.h"
#include "utils/SystemTray.h"
#include <QStyleOption>
#include <QPainter>
#include <QSignalBlocker>
#include <QScreen>
#include <QIcon>
#include <QScrollArea>
#include <QScrollBar>
#include <QResizeEvent>
#include <QShowEvent>
#include <QEvent>

SettingsDialog::SettingsDialog(QWidget* parent) : QDialog(parent) {
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint | Qt::WindowStaysOnTopHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_StyledBackground, true);
    setAttribute(Qt::WA_DeleteOnClose);
    setObjectName("macWindowFrame");
    setMinimumSize(480, 520);
    resize(500, 620);
    setWindowTitle("SwitchTask 设置");

    setupUi();
    applyTheme();

    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this](Qt::ColorScheme) {
        applyTheme();
    });
}

void SettingsDialog::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // 1. 顶部固定标题栏
    m_titleBar = new MacTitleBar(QStringLiteral("SwitchTask 设置"), this);
    mainLayout->addWidget(m_titleBar);

    // 2. 中部可平滑滚动卡片区域（动态高度自适应；在极小屏幕或极端 DPI 下保障弹性保护）
    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setObjectName("settingsScrollArea");
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setFrameShape(QFrame::NoFrame);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    if (m_scrollArea->viewport()) {
        m_scrollArea->viewport()->setAutoFillBackground(false);
    }

    m_scrollContent = new QWidget(m_scrollArea);
    m_scrollContent->setObjectName("settingsScrollContent");
    m_scrollContent->setAttribute(Qt::WA_TranslucentBackground);

    auto* contentLayout = new QVBoxLayout(m_scrollContent);
    contentLayout->setContentsMargins(14, 8, 14, 8);
    contentLayout->setSpacing(8);

    // 顶部 Hero 品牌区域（40px 高清 Squircle 图标 + 品牌名 + 版本徽标 + 8K 副标题）
    auto* heroWidget = new QWidget(m_scrollContent);
    auto* heroLayout = new QHBoxLayout(heroWidget);
    heroLayout->setContentsMargins(4, 2, 4, 4);
    heroLayout->setSpacing(12);

    m_heroIconLabel = new QLabel(heroWidget);
    m_heroIconLabel->setFixedSize(40, 40);
    refreshHeroIcon();
    heroLayout->addWidget(m_heroIconLabel, 0, Qt::AlignVCenter);

    auto* heroTextLayout = new QVBoxLayout();
    heroTextLayout->setContentsMargins(0, 0, 0, 0);
    heroTextLayout->setSpacing(2);

    auto* heroTitleRow = new QHBoxLayout();
    heroTitleRow->setContentsMargins(0, 0, 0, 0);
    heroTitleRow->setSpacing(8);

    auto* heroTitle = new QLabel(QStringLiteral("SwitchTask"), heroWidget);
    heroTitle->setObjectName("label_heroTitle");
    const QString verStr = [] {
        auto v = qApp ? qApp->applicationVersion() : QStringLiteral("1.0");
        if (v.isEmpty()) v = QStringLiteral("1.0");
        if (v.count('.') > 1 && v.endsWith(".0")) v.chop(2);
        return QString("v%1").arg(v);
    }();
    auto* heroBadge = new QLabel(verStr, heroWidget);
    heroBadge->setObjectName("badge_blue");

    heroTitleRow->addWidget(heroTitle);
    heroTitleRow->addWidget(heroBadge);
    heroTitleRow->addStretch();

    auto* heroSub = new QLabel(QStringLiteral("macOS 风格窗口切换与交互中心 · 8K 超清感知引擎"), heroWidget);
    heroSub->setObjectName("label_dim");
    heroSub->setWordWrap(true);

    heroTextLayout->addLayout(heroTitleRow);
    heroTextLayout->addWidget(heroSub);
    heroLayout->addLayout(heroTextLayout, 1);

    contentLayout->addWidget(heroWidget);

    // 卡片 1：系统开机启动（带有 macOS 胶囊滑动开关 MacToggleSwitch）
    auto* cardStartup = new QFrame(m_scrollContent);
    cardStartup->setObjectName("macCard");
    auto* layoutStartup = new QHBoxLayout(cardStartup);
    layoutStartup->setContentsMargins(12, 8, 12, 8);
    layoutStartup->setSpacing(10);

    auto* badgeStartup = new MacCategoryBadge(MacCategoryBadge::Rocket, QColor(0x00, 0x7A, 0xFF), cardStartup);
    auto* textStartupLayout = new QVBoxLayout();
    textStartupLayout->setContentsMargins(0, 0, 0, 0);
    textStartupLayout->setSpacing(2);

    auto* lblStartup = new QLabel(QStringLiteral("登录 Windows 时自动启动"), cardStartup);
    lblStartup->setObjectName("label_section");
    auto* descStartup = new QLabel(QStringLiteral("以当前权限在系统后台静默驻留，开机即刻就绪"), cardStartup);
    descStartup->setObjectName("label_dim");
    descStartup->setWordWrap(true);

    textStartupLayout->addWidget(lblStartup);
    textStartupLayout->addWidget(descStartup);

    m_startupSwitch = new MacToggleSwitch(cardStartup);

    layoutStartup->addWidget(badgeStartup, 0, Qt::AlignVCenter);
    layoutStartup->addLayout(textStartupLayout, 1);
    layoutStartup->addWidget(m_startupSwitch, 0, Qt::AlignVCenter);
    contentLayout->addWidget(cardStartup);

    // 卡片 2：显示器偏好（带有 macOS 原生分段选择器 MacSegmentedControl）
    auto* cardMonitor = new QFrame(m_scrollContent);
    cardMonitor->setObjectName("macCard");
    auto* layoutMonitor = new QVBoxLayout(cardMonitor);
    layoutMonitor->setContentsMargins(12, 8, 12, 8);
    layoutMonitor->setSpacing(6);

    auto* headerMonitorRow = new QHBoxLayout();
    headerMonitorRow->setContentsMargins(0, 0, 0, 0);
    headerMonitorRow->setSpacing(10);

    auto* badgeMonitor = new MacCategoryBadge(MacCategoryBadge::Monitor, QColor(0x58, 0x56, 0xD6), cardMonitor);
    auto* textMonitorLayout = new QVBoxLayout();
    textMonitorLayout->setContentsMargins(0, 0, 0, 0);
    textMonitorLayout->setSpacing(2);

    auto* lblMonitor = new QLabel(QStringLiteral("切换器呼出显示器偏好"), cardMonitor);
    lblMonitor->setObjectName("label_section");
    auto* descMonitor = new QLabel(QStringLiteral("决定按 Alt+Tab 时切换面板弹出的目标屏幕（支持多屏混合 DPI）"), cardMonitor);
    descMonitor->setObjectName("label_dim");
    descMonitor->setWordWrap(true);

    textMonitorLayout->addWidget(lblMonitor);
    textMonitorLayout->addWidget(descMonitor);
    headerMonitorRow->addWidget(badgeMonitor, 0, Qt::AlignVCenter);
    headerMonitorRow->addLayout(textMonitorLayout, 1);

    m_monitorSeg = new MacSegmentedControl({
        QStringLiteral("跟随鼠标所在屏幕 (推荐)"),
        QStringLiteral("固定在主显示器")
    }, cardMonitor);

    layoutMonitor->addLayout(headerMonitorRow);
    layoutMonitor->addWidget(m_monitorSeg);
    contentLayout->addWidget(cardMonitor);

    // 卡片 3：实时窗口缩略图预览（带有 macOS 原生分段选择器 MacSegmentedControl）
    auto* cardThumb = new QFrame(m_scrollContent);
    cardThumb->setObjectName("macCard");
    auto* layoutThumb = new QVBoxLayout(cardThumb);
    layoutThumb->setContentsMargins(12, 8, 12, 8);
    layoutThumb->setSpacing(6);

    auto* headerThumbRow = new QHBoxLayout();
    headerThumbRow->setContentsMargins(0, 0, 0, 0);
    headerThumbRow->setSpacing(10);

    auto* badgeThumb = new MacCategoryBadge(MacCategoryBadge::Window, QColor(0x32, 0xAD, 0xE6), cardThumb);
    auto* textThumbLayout = new QVBoxLayout();
    textThumbLayout->setContentsMargins(0, 0, 0, 0);
    textThumbLayout->setSpacing(2);

    auto* lblThumb = new QLabel(QStringLiteral("切换器布局与实时预览"), cardThumb);
    lblThumb->setObjectName("label_section");
    auto* descThumb = new QLabel(QStringLiteral("默认采用缩略图卡片矩阵；DWM 硬件加速实时画面，零 CPU 占用"), cardThumb);
    descThumb->setObjectName("label_dim");
    descThumb->setWordWrap(true);

    textThumbLayout->addWidget(lblThumb);
    textThumbLayout->addWidget(descThumb);
    headerThumbRow->addWidget(badgeThumb, 0, Qt::AlignVCenter);
    headerThumbRow->addLayout(textThumbLayout, 1);

    auto* lblLayoutMode = new QLabel(QStringLiteral("切换器布局模式"), cardThumb);
    lblLayoutMode->setObjectName("label_dim");
    m_layoutSeg = new MacSegmentedControl({
        QStringLiteral("经典图标网格"),
        QStringLiteral("胶囊卡片"),
        QStringLiteral("缩略图卡片 (推荐)")
    }, cardThumb);

    auto* lblThumbMode = new QLabel(QStringLiteral("预览呈现方式（网格 / 胶囊生效；缩略图卡片选“关闭”可隐藏画面）"), cardThumb);
    lblThumbMode->setObjectName("label_dim");
    lblThumbMode->setWordWrap(true);
    m_thumbnailSeg = new MacSegmentedControl({
        QStringLiteral("舞台集成 (推荐)"),
        QStringLiteral("悬浮卡片"),
        QStringLiteral("关闭")
    }, cardThumb);

    layoutThumb->addLayout(headerThumbRow);
    layoutThumb->addWidget(lblLayoutMode);
    layoutThumb->addWidget(m_layoutSeg);
    layoutThumb->addWidget(lblThumbMode);
    layoutThumb->addWidget(m_thumbnailSeg);
    contentLayout->addWidget(cardThumb);

    // 卡片 4：弹出任务窗口颜色（默认深色，独立于托盘菜单主题）
    auto* cardSwitcherTheme = new QFrame(m_scrollContent);
    cardSwitcherTheme->setObjectName("macCard");
    auto* layoutSwitcherTheme = new QVBoxLayout(cardSwitcherTheme);
    layoutSwitcherTheme->setContentsMargins(12, 8, 12, 8);
    layoutSwitcherTheme->setSpacing(6);

    auto* headerSwitcherThemeRow = new QHBoxLayout();
    headerSwitcherThemeRow->setContentsMargins(0, 0, 0, 0);
    headerSwitcherThemeRow->setSpacing(10);

    auto* badgeSwitcherTheme = new MacCategoryBadge(MacCategoryBadge::Contrast, QColor(0xAF, 0x52, 0xDE), cardSwitcherTheme);
    auto* textSwitcherThemeLayout = new QVBoxLayout();
    textSwitcherThemeLayout->setContentsMargins(0, 0, 0, 0);
    textSwitcherThemeLayout->setSpacing(2);

    auto* lblSwitcherTheme = new QLabel(QStringLiteral("弹出任务窗口颜色"), cardSwitcherTheme);
    lblSwitcherTheme->setObjectName("label_section");
    auto* descSwitcherTheme = new QLabel(QStringLiteral("Alt+Tab 切换器面板与悬浮预览窗口的外观配色（默认深色）"), cardSwitcherTheme);
    descSwitcherTheme->setObjectName("label_dim");
    descSwitcherTheme->setWordWrap(true);

    textSwitcherThemeLayout->addWidget(lblSwitcherTheme);
    textSwitcherThemeLayout->addWidget(descSwitcherTheme);
    headerSwitcherThemeRow->addWidget(badgeSwitcherTheme, 0, Qt::AlignVCenter);
    headerSwitcherThemeRow->addLayout(textSwitcherThemeLayout, 1);

    m_switcherThemeSeg = new MacSegmentedControl({
        QStringLiteral("深色 (推荐)"),
        QStringLiteral("浅色"),
        QStringLiteral("跟随系统")
    }, cardSwitcherTheme);

    auto* lblGlassStyle = new QLabel(QStringLiteral("玻璃通透度（macOS 26.2 Liquid Glass）"), cardSwitcherTheme);
    lblGlassStyle->setObjectName("label_dim");
    m_glassStyleSeg = new MacSegmentedControl({
        QStringLiteral("通透 Clear"),
        QStringLiteral("轻雾 Tinted (高对比)")
    }, cardSwitcherTheme);

    layoutSwitcherTheme->addLayout(headerSwitcherThemeRow);
    layoutSwitcherTheme->addWidget(m_switcherThemeSeg);
    layoutSwitcherTheme->addWidget(lblGlassStyle);
    layoutSwitcherTheme->addWidget(m_glassStyleSeg);
    contentLayout->addWidget(cardSwitcherTheme);

    // 卡片 4.5：切窗手感与全屏免打扰
    auto* cardBehavior = new QFrame(m_scrollContent);
    cardBehavior->setObjectName("macCard");
    auto* layoutBehavior = new QVBoxLayout(cardBehavior);
    layoutBehavior->setContentsMargins(12, 8, 12, 8);
    layoutBehavior->setSpacing(6);

    auto* headerBehaviorRow = new QHBoxLayout();
    headerBehaviorRow->setContentsMargins(0, 0, 0, 0);
    headerBehaviorRow->setSpacing(10);

    auto* badgeBehavior = new MacCategoryBadge(MacCategoryBadge::Window, QColor(0x34, 0xC7, 0x59), cardBehavior);
    auto* textBehaviorLayout = new QVBoxLayout();
    textBehaviorLayout->setContentsMargins(0, 0, 0, 0);
    textBehaviorLayout->setSpacing(2);

    auto* lblBehavior = new QLabel(QStringLiteral("交互与免打扰"), cardBehavior);
    lblBehavior->setObjectName("label_section");
    auto* descBehavior = new QLabel(QStringLiteral("选择 Alt+Tab 释放手感，并避免干扰全屏独占游戏"), cardBehavior);
    descBehavior->setObjectName("label_dim");
    descBehavior->setWordWrap(true);

    textBehaviorLayout->addWidget(lblBehavior);
    textBehaviorLayout->addWidget(descBehavior);
    headerBehaviorRow->addWidget(badgeBehavior, 0, Qt::AlignVCenter);
    headerBehaviorRow->addLayout(textBehaviorLayout, 1);

    m_switchBehaviorSeg = new MacSegmentedControl({
        QStringLiteral("松开保持驻留 (推荐)"),
        QStringLiteral("松开立即切换")
    }, cardBehavior);

    auto* fullscreenRow = new QHBoxLayout();
    fullscreenRow->setContentsMargins(0, 2, 0, 0);
    fullscreenRow->setSpacing(10);
    auto* lblFullscreen = new QLabel(QStringLiteral("全屏独占应用自动放行快捷键"), cardBehavior);
    lblFullscreen->setObjectName("label_dim");
    m_ignoreFullscreenSwitch = new MacToggleSwitch(cardBehavior);
    fullscreenRow->addWidget(lblFullscreen, 1, Qt::AlignVCenter);
    fullscreenRow->addWidget(m_ignoreFullscreenSwitch, 0, Qt::AlignVCenter);

    layoutBehavior->addLayout(headerBehaviorRow);
    layoutBehavior->addWidget(m_switchBehaviorSeg);
    layoutBehavior->addLayout(fullscreenRow);

    auto* lblDesktopScope = new QLabel(QStringLiteral("虚拟桌面窗口范围"), cardBehavior);
    lblDesktopScope->setObjectName("label_dim");
    m_desktopScopeSeg = new MacSegmentedControl({
        QStringLiteral("仅当前桌面 (推荐)"),
        QStringLiteral("显示所有桌面")
    }, cardBehavior);
    layoutBehavior->addWidget(lblDesktopScope);
    layoutBehavior->addWidget(m_desktopScopeSeg);

    auto* lblWindowOrder = new QLabel(QStringLiteral("窗口排序方式"), cardBehavior);
    lblWindowOrder->setObjectName("label_dim");
    m_windowOrderSeg = new MacSegmentedControl({
        QStringLiteral("卡片按任务栏 (推荐)"),
        QStringLiteral("全部任务栏序"),
        QStringLiteral("最近使用")
    }, cardBehavior);
    layoutBehavior->addWidget(lblWindowOrder);
    layoutBehavior->addWidget(m_windowOrderSeg);
    contentLayout->addWidget(cardBehavior);

    // 卡片 5：界面外观主题（仅作用于系统托盘右键弹出窗口）
    auto* cardTheme = new QFrame(m_scrollContent);
    cardTheme->setObjectName("macCard");
    auto* layoutTheme = new QVBoxLayout(cardTheme);
    layoutTheme->setContentsMargins(12, 8, 12, 8);
    layoutTheme->setSpacing(6);

    auto* headerThemeRow = new QHBoxLayout();
    headerThemeRow->setContentsMargins(0, 0, 0, 0);
    headerThemeRow->setSpacing(10);

    auto* badgeTheme = new MacCategoryBadge(MacCategoryBadge::Palette, QColor(0xFF, 0x95, 0x00), cardTheme);
    auto* textThemeLayout = new QVBoxLayout();
    textThemeLayout->setContentsMargins(0, 0, 0, 0);
    textThemeLayout->setSpacing(2);

    auto* lblTheme = new QLabel(QStringLiteral("界面外观主题"), cardTheme);
    lblTheme->setObjectName("label_section");
    auto* descTheme = new QLabel(QStringLiteral("仅作用于系统托盘右键弹出窗口的外观主题"), cardTheme);
    descTheme->setObjectName("label_dim");
    descTheme->setWordWrap(true);

    textThemeLayout->addWidget(lblTheme);
    textThemeLayout->addWidget(descTheme);
    headerThemeRow->addWidget(badgeTheme, 0, Qt::AlignVCenter);
    headerThemeRow->addLayout(textThemeLayout, 1);

    m_themeSeg = new MacSegmentedControl({
        QStringLiteral("跟随系统 (自动)"),
        QStringLiteral("浅色模式"),
        QStringLiteral("深色模式")
    }, cardTheme);

    layoutTheme->addLayout(headerThemeRow);
    layoutTheme->addWidget(m_themeSeg);
    contentLayout->addWidget(cardTheme);

    // 卡片 4：高级配置管理
    auto* cardConfig = new QFrame(m_scrollContent);
    cardConfig->setObjectName("macCard");
    auto* layoutConfig = new QHBoxLayout(cardConfig);
    layoutConfig->setContentsMargins(12, 8, 12, 8);
    layoutConfig->setSpacing(10);

    auto* badgeConfig = new MacCategoryBadge(MacCategoryBadge::Gear, QColor(0x8E, 0x8E, 0x93), cardConfig);
    auto* textConfigLayout = new QVBoxLayout();
    textConfigLayout->setContentsMargins(0, 0, 0, 0);
    textConfigLayout->setSpacing(2);

    auto* lblConfig = new QLabel(QStringLiteral("高级自定义配置 (config.ini)"), cardConfig);
    lblConfig->setObjectName("label_section");
    auto* descConfig = new QLabel(QStringLiteral("深度定制标题字体族、字号、字重与滚轮交互参数"), cardConfig);
    descConfig->setObjectName("label_dim");
    descConfig->setWordWrap(true);

    textConfigLayout->addWidget(lblConfig);
    textConfigLayout->addWidget(descConfig);

    m_editConfigBtn = new QPushButton(QStringLiteral("打开配置..."), cardConfig);
    m_editConfigBtn->setObjectName("btn_config");

    layoutConfig->addWidget(badgeConfig, 0, Qt::AlignVCenter);
    layoutConfig->addLayout(textConfigLayout, 1);
    layoutConfig->addWidget(m_editConfigBtn, 0, Qt::AlignVCenter);
    contentLayout->addWidget(cardConfig);

    contentLayout->addStretch();
    m_scrollArea->setWidget(m_scrollContent);
    mainLayout->addWidget(m_scrollArea, 1);

    // 3. 底部固定控制按钮行
    m_bottomBar = new QWidget(this);
    m_bottomBar->setObjectName("settingsBottomBar");
    auto* bottomRow = new QHBoxLayout(m_bottomBar);
    bottomRow->setContentsMargins(14, 6, 14, 10);
    bottomRow->setSpacing(10);

    m_checkUpdateBtn = new QPushButton(QStringLiteral("检查更新..."), m_bottomBar);
    m_checkUpdateBtn->setObjectName("btn_recheck");
    m_doneBtn = new QPushButton(QStringLiteral("完成"), m_bottomBar);
    m_doneBtn->setObjectName("btn_done");

    bottomRow->addWidget(m_checkUpdateBtn);
    bottomRow->addStretch();
    bottomRow->addWidget(m_doneBtn);

    mainLayout->addWidget(m_bottomBar, 0);

    // 交互逻辑绑定
    connect(m_startupSwitch, &MacToggleSwitch::toggled, this, [](bool checked) {
        if (Startup::isOn() != checked) {
            Startup::toggle();
        }
    });

    connect(m_monitorSeg, &MacSegmentedControl::currentIndexChanged, this, [](int index) {
        CFG.setDisplayMonitor(index == 0 ? MouseMonitor : PrimaryMonitor);
    });

    connect(m_switcherThemeSeg, &MacSegmentedControl::currentIndexChanged, this, [](int index) {
        const ThemeMode mode = (index == 0) ? ThemeDark : ((index == 1) ? ThemeLight : ThemeAuto);
        CFG.setSwitcherThemeMode(mode);
    });

    connect(m_glassStyleSeg, &MacSegmentedControl::currentIndexChanged, this, [](int index) {
        CFG.setGlassStyle(index == 1 ? GlassTinted : GlassClear);
    });

    connect(m_switchBehaviorSeg, &MacSegmentedControl::currentIndexChanged, this, [](int index) {
        CFG.setSwitchBehavior(index == 1 ? SwitchReleaseAlt : SwitchPinned);
    });

    connect(m_ignoreFullscreenSwitch, &MacToggleSwitch::toggled, this, [](bool checked) {
        CFG.setIgnoreFullscreenApps(checked);
    });

    connect(m_themeSeg, &MacSegmentedControl::currentIndexChanged, this, [](int index) {
        const ThemeMode mode = (index == 0) ? ThemeAuto : ((index == 1) ? ThemeLight : ThemeDark);
        CFG.setThemeMode(mode); // 仅作用于系统托盘右键弹出窗口（自动经 configEdited 实时刷新托盘菜单）
    });

    connect(m_thumbnailSeg, &MacSegmentedControl::currentIndexChanged, this, [](int index) {
        CFG.setThumbnailMode(static_cast<ThumbnailMode>(index));
    });

    connect(m_layoutSeg, &MacSegmentedControl::currentIndexChanged, this, [](int index) {
        CFG.setSwitcherLayout(static_cast<SwitcherLayout>(qBound(0, index, 2)));
    });

    connect(m_desktopScopeSeg, &MacSegmentedControl::currentIndexChanged, this, [](int index) {
        CFG.setVirtualDesktopScope(index == 1 ? AllDesktops : CurrentDesktopOnly);
    });

    connect(m_windowOrderSeg, &MacSegmentedControl::currentIndexChanged, this, [](int index) {
        CFG.setWindowOrder(static_cast<WindowOrder>(qBound(0, index, 2)));
    });

    connect(m_editConfigBtn, &QPushButton::clicked, this, [] {
        CFG.editConfigFile();
    });

    connect(m_checkUpdateBtn, &QPushButton::clicked, this, [this] {
        this->close();
        SystemTray::showUpdateDialog();
    });

    connect(m_doneBtn, &QPushButton::clicked, this, &QDialog::close);
}

void SettingsDialog::adjustDialogGeometry() {
    if (!m_scrollContent || !m_titleBar) return;

    // 确保内部布局完成最新尺寸计算
    m_scrollContent->adjustSize();
    if (layout()) layout()->activate();

    const int contentH = m_scrollContent->sizeHint().height();
    const int titleH = m_titleBar->sizeHint().height();
    const int bottomH = m_bottomBar ? m_bottomBar->sizeHint().height() : 48;
    const int desiredH = titleH + contentH + bottomH + 4; // 包含边框与微量留白

    QScreen* screen = (CFG.getDisplayMonitor() == PrimaryMonitor)
        ? QGuiApplication::primaryScreen()
        : QGuiApplication::screenAt(QCursor::pos());
    if (!screen) screen = QGuiApplication::primaryScreen();

    const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
    // 留出上下各 32px 的安全边距，避免超出屏幕边缘
    const int maxH = qMax(400, avail.height() - 64);
    const int minH = qMin(540, maxH);
    const int targetH = qBound(minH, desiredH, maxH);

    resize(500, targetH);
}

void SettingsDialog::refreshHeroIcon() {
    if (!m_heroIconLabel) return;
    const qreal dpr = devicePixelRatioF();
    QPixmap iconPm = QIcon(":/img/icon.ico").pixmap(QSize(qRound(40 * dpr), qRound(40 * dpr)));
    iconPm.setDevicePixelRatio(dpr);
    m_heroIconLabel->setPixmap(iconPm);
}

void SettingsDialog::applyTheme() {
    Theme::refreshSystemVisualSettings();
    const bool transparent = Theme::isTransparencyEnabled();
    if (HWND hwnd = reinterpret_cast<HWND>(winId())) {
        setWindowBlur(hwnd, transparent);
        applyWindowContinuousRegion(hwnd, QRectF(rect()), 16.0, devicePixelRatioF(), transparent);
    }
    setStyleSheet(Theme::macDialogStyleSheet());
    update();
}

bool SettingsDialog::event(QEvent* event) {
    if (event->type() == QEvent::DevicePixelRatioChange) {
        refreshHeroIcon();
        applyWindowContinuousRegion(reinterpret_cast<HWND>(winId()), QRectF(rect()), 16.0, devicePixelRatioF(), Theme::isTransparencyEnabled());
    }
    return QDialog::event(event);
}

void SettingsDialog::resizeEvent(QResizeEvent* event) {
    QDialog::resizeEvent(event);
    applyWindowContinuousRegion(reinterpret_cast<HWND>(winId()), QRectF(rect()), 16.0, devicePixelRatioF(), Theme::isTransparencyEnabled());
}

void SettingsDialog::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    Theme::paintLiquidGlassSurface(p, QRectF(rect()), 16.0, Theme::isDark(), Theme::isTransparencyEnabled());
}

void SettingsDialog::showEvent(QShowEvent* event) {
    QDialog::showEvent(event);
    Util::setWindowRoundCorner(reinterpret_cast<HWND>(winId()));

    applyTheme();
    refreshHeroIcon();

    // 刷新控件当前值（使用 QSignalBlocker 避免在展示时触发写配置与级联重绘）
    {
        const QSignalBlocker b1(m_startupSwitch);
        const QSignalBlocker b2(m_monitorSeg);
        const QSignalBlocker b3(m_switcherThemeSeg);
        const QSignalBlocker b4(m_glassStyleSeg);
        const QSignalBlocker b5(m_switchBehaviorSeg);
        const QSignalBlocker b6(m_ignoreFullscreenSwitch);
        const QSignalBlocker b7(m_themeSeg);
        const QSignalBlocker b8(m_thumbnailSeg);
        const QSignalBlocker b9(m_layoutSeg);
        const QSignalBlocker b10(m_desktopScopeSeg);
        const QSignalBlocker b11(m_windowOrderSeg);

        m_startupSwitch->setChecked(Startup::isOn(), false);
        m_monitorSeg->setCurrentIndex(CFG.getDisplayMonitor() == MouseMonitor ? 0 : 1, false);

        const auto switcherTheme = CFG.getSwitcherThemeMode();
        const int switcherIdx = (switcherTheme == ThemeDark) ? 0 : ((switcherTheme == ThemeLight) ? 1 : 2);
        m_switcherThemeSeg->setCurrentIndex(switcherIdx, false);
        m_glassStyleSeg->setCurrentIndex(CFG.getGlassStyle() == GlassTinted ? 1 : 0, false);
        m_switchBehaviorSeg->setCurrentIndex(CFG.getSwitchBehavior() == SwitchReleaseAlt ? 1 : 0, false);
        m_ignoreFullscreenSwitch->setChecked(CFG.getIgnoreFullscreenApps(), false);
        m_desktopScopeSeg->setCurrentIndex(CFG.getVirtualDesktopScope() == AllDesktops ? 1 : 0, false);
        m_windowOrderSeg->setCurrentIndex(static_cast<int>(CFG.getWindowOrder()), false);

        const auto theme = CFG.getThemeMode();
        const int themeIdx = (theme == ThemeAuto) ? 0 : ((theme == ThemeLight) ? 1 : 2);
        m_themeSeg->setCurrentIndex(themeIdx, false);
        m_thumbnailSeg->setCurrentIndex(static_cast<int>(CFG.getThumbnailMode()), false);
        m_layoutSeg->setCurrentIndex(static_cast<int>(CFG.getSwitcherLayout()), false);
    }

    // 视觉美学自适应计算窗口高度，消除滚轮滚动
    adjustDialogGeometry();

    // 自动定位至屏幕工作区右下角
    MacTitleBar::positionBottomRight(this, 24);
    applyWindowContinuousRegion(reinterpret_cast<HWND>(winId()), QRectF(rect()), 16.0, devicePixelRatioF(), Theme::isTransparencyEnabled());
}
