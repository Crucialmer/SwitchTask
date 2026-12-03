#include "utils/SystemTray.h"
#include <QAction>
#include <QApplication>
#include <QMenu>
#include <QActionGroup>
#include <QTimer>
#include <QWidgetAction>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QFrame>
#include <QPainter>
#include <QMouseEvent>
#include <QPointer>
#include <QGuiApplication>
#include <QStyleHints>
#include <QIcon>
#include <QDebug>
#include <QEvent>
#include "utils/Startup.h"
#include "utils/ConfigManager.h"
#include "utils/UpdateChecker.h"
#include "UpdateDialog.h"
#include "SettingsDialog.h"
#include "utils/MacToast.h"
#include "utils/Theme.h"
#include "utils/setWindowBlur.h"
#include "utils/KeyboardHooker.h"
#include "utils/Util.h"

namespace {
class MenuRegionFilter final : public QObject {
public:
    explicit MenuRegionFilter(QObject* parent = nullptr) : QObject(parent) {}

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        const auto type = event->type();
        if (type == QEvent::Show || type == QEvent::Resize || type == QEvent::DevicePixelRatioChange) {
            if (auto* m = qobject_cast<QMenu*>(watched)) {
                if (m->width() > 2 && m->height() > 2) {
                    applyWindowContinuousRegion(
                        reinterpret_cast<HWND>(m->winId()),
                        QRectF(m->rect()),
                        12.0,
                        m->devicePixelRatioF(),
                        Theme::isTransparencyEnabled()
                    );
                }
            }
        }
        return QObject::eventFilter(watched, event);
    }
};
} // namespace

/// 状态呼吸圆点：抗锯齿矢量圆点绘制，带外圈半透明柔和氛围光晕，默认 Apple Traffic Green (#34C759)
class StatusDot : public QWidget {
public:
    explicit StatusDot(QWidget* parent = nullptr) : QWidget(parent) {
        setFixedSize(12, 12);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    void setColor(const QColor& c) {
        if (dotColor != c) {
            dotColor = c;
            update();
        }
    }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);

        // 外层微光光晕（Apple 呼吸氛围环）
        QColor halo = dotColor;
        halo.setAlpha(40);
        p.setBrush(halo);
        p.drawEllipse(QRectF(0.5, 0.5, 11, 11));

        // 中层柔和过渡环
        halo.setAlpha(85);
        p.setBrush(halo);
        p.drawEllipse(QRectF(1.75, 1.75, 8.5, 8.5));

        // 核心实心高光圆点
        p.setBrush(dotColor);
        p.drawEllipse(QRectF(3.0, 3.0, 6.0, 6.0));
    }
private:
    QColor dotColor = QColor(0x34, 0xC7, 0x59);
};

/// macOS 风格菜单顶栏专属品牌状态卡片（Header Card，对标 Tcursor 2.5.2）
/// 第一行：左侧 18px 连续曲率方圆角应用图标 + 加粗排版 SwitchTask 品牌名，右侧精细磨砂半透明版本徽标胶囊；
/// 第二行：绿/橙实时呼吸圆点 + Bold 700 实时状态文本；
/// 容器具备独立温润衬底与边框，支持悬停高亮与单击直达配置/设置。
class MenuHeaderWidget : public QWidget {
public:
    explicit MenuHeaderWidget(QWidget* parent = nullptr) : QWidget(parent) {
        setObjectName("menuHeaderWidget");
        setCursor(Qt::PointingHandCursor);
        setToolTip(QStringLiteral("点击打开设置..."));

        auto* rootLayout = new QVBoxLayout(this);
        rootLayout->setContentsMargins(3, 2, 3, 2);
        rootLayout->setSpacing(0);

        card = new QFrame(this);
        card->setObjectName("menuHeaderCard");
        card->setCursor(Qt::PointingHandCursor);
        card->installEventFilter(this);

        auto* cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(8, 6, 8, 6);
        cardLayout->setSpacing(4);

        // 第一行：[16px 图标] + SwitchTask 品牌名 (Bold 700)
        auto* line1 = new QHBoxLayout();
        line1->setContentsMargins(0, 0, 0, 0);
        line1->setSpacing(6);

        iconLabel = new QLabel(card);
        iconLabel->setObjectName("menuHeaderIcon");
        iconLabel->setFixedSize(16, 16);
        iconLabel->setStyleSheet("background: transparent;");
        iconLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
        refreshIcon();
        line1->addWidget(iconLabel, 0, Qt::AlignVCenter);

        auto* titleLabel = new QLabel(QStringLiteral("SwitchTask"), card);
        titleLabel->setObjectName("menuHeaderTitle");
        titleLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
        line1->addWidget(titleLabel, 0, Qt::AlignVCenter);
        line1->addStretch();

        cardLayout->addLayout(line1);

        // 第二行：绿/橙实时呼吸圆点 + Bold 700 粗体运行状态文本
        auto* line2 = new QHBoxLayout();
        line2->setContentsMargins(0, 0, 0, 0);
        line2->setSpacing(5);

        statusDot = new StatusDot(card);
        line2->addWidget(statusDot, 0, Qt::AlignVCenter);

        statusLabel = new QLabel(QStringLiteral("运行中 · 快捷切换就绪"), card);
        statusLabel->setObjectName("menuHeaderStatusText");
        statusLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
        line2->addWidget(statusLabel, 1, Qt::AlignVCenter);

        cardLayout->addLayout(line2);

        rootLayout->addWidget(card);
        setMinimumHeight(50);
    }

    void refreshIcon() {
        if (!iconLabel) return;
        const qreal dpr = devicePixelRatioF();
        QPixmap iconPm = QIcon(":/img/icon.ico").pixmap(QSize(qRound(16 * dpr), qRound(16 * dpr)));
        iconPm.setDevicePixelRatio(dpr);
        iconLabel->setPixmap(iconPm);
    }

    void updateStatus(const QString& text, const QColor& dotColor = QColor(0x34, 0xC7, 0x59)) {
        if (statusLabel) statusLabel->setText(text);
        if (statusDot) statusDot->setColor(dotColor);
    }

    QSize sizeHint() const override {
        return QSize(168, qMax(50, QWidget::sizeHint().height()));
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched == card && event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                handleClick();
                return true;
            }
        }
        return QWidget::eventFilter(watched, event);
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton) {
            handleClick();
            return;
        }
        QWidget::mousePressEvent(event);
    }

private:
    void handleClick() {
        QWidget* topMenu = this;
        while (topMenu && topMenu->parentWidget()) {
            topMenu = topMenu->parentWidget();
            if (auto* m = qobject_cast<QMenu*>(topMenu)) {
                m->close();
                break;
            }
        }
        SystemTray::showSettingsDialog();
    }

    QFrame* card = nullptr;
    QLabel* iconLabel = nullptr;
    StatusDot* statusDot = nullptr;
    QLabel* statusLabel = nullptr;
};

SystemTray& SystemTray::instance() {
    static SystemTray instance;
    return instance;
}

SystemTray::SystemTray(QWidget* parent) : QSystemTrayIcon(parent) {
    setIcon(QIcon(":/img/icon.ico"));
    setMenu(parent);
    setToolTip(QStringLiteral("SwitchTask"));
    // 启动后延迟预热 Startup 缓存，首次弹出托盘菜单不再同步等待
    QTimer::singleShot(3000, this, [] { Startup::isOn(true); });

    // 更新提示（用户裁决 B+D）：启动静默检查一次 + 每 24h 复查；发现新版本 → 托盘气泡，点击气泡进入更新对话框。
    // 静默纪律：检查失败只记日志；提醒后仍由用户点击 Update 才下载安装（不静默替换文件）
    updateChecker = new UpdateChecker(this);
    connect(updateChecker, &UpdateChecker::newVersionFound, this, [this](const QString& ver) {
        updateReminderPending = true; // 提醒存续（未处理）：托盘图标单击兜底路径用
        lastToastWasUpdate = true;    // 归属标记：本条通知即“更新可用”
        MacToast::showToast(
            QStringLiteral("发现新版本"),
            QStringLiteral("SwitchTask v%1 现已推出 — 点击查看详情并更新。").arg(ver),
            MacToast::Info,
            7000,
            [this] {
                updateReminderPending = false;
                lastToastWasUpdate = false;
                showUpdateDialog();
            }
        );
    });
    connect(this, &QSystemTrayIcon::messageClicked, this, [this] {
        // 只响应“更新可用”那条通知的点击（lastToastWasUpdate 由各通知发出处维护；
        // 经验：气泡超时后点击不再传回应用——可交互窗口 ≈ showMessage 超时参数）
        if (lastToastWasUpdate) {
            lastToastWasUpdate = false;
            updateReminderPending = false;
            showUpdateDialog();
        }
    });
    // 兜底：错过气泡（超时/被关）后不再无路可走——提醒存续期间单击托盘图标同样进入更新对话框
    connect(this, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger && updateReminderPending) {
            updateReminderPending = false;
            showUpdateDialog();
        }
    });
    updateChecker->start();
}

void SystemTray::setMenu(QWidget* parent) {
    menu = new QMenu(parent);
    // macOS 风格托盘菜单：圆角 + 毛玻璃（与切换器面板同一设计语言）。
    // 圆角需无边框 + 透明窗口承载 QSS 绘制；具体样式由 applyMenuTheme() 随深浅色模式刷新
    menu->setWindowFlags(menu->windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    menu->setAttribute(Qt::WA_TranslucentBackground);

    menu->setMinimumWidth(168);

    // macOS 风格顶部品牌状态卡片（Header Card，极简纯粹，不标版本号，版本于设置窗口展示）
    headerWidget = new MenuHeaderWidget(menu);
    auto* headerAction = new QWidgetAction(menu);
    headerAction->setDefaultWidget(headerWidget);

    auto* act_update = new QAction("检查更新...", menu);
    auto* act_settings = new QAction("设置...", menu);
    auto* act_startup = new QAction("开机自启动", menu);
    menu_monitor = new QMenu("显示器设置", menu);
    menu_monitor->setMinimumWidth(150);
    menu_monitor->setWindowFlags(menu_monitor->windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    menu_monitor->setAttribute(Qt::WA_TranslucentBackground);
    auto* act_quit = new QAction("退出 SwitchTask", menu);

    connect(act_update, &QAction::triggered, this, [this] {
        updateReminderPending = false; // 菜单已打开更新：提醒视为已处理
        showUpdateDialog(); // 与“更新可用”通知点击共用同一入口
    });

    connect(act_settings, &QAction::triggered, this, [] {
        showSettingsDialog();
    });
    connect(&CFG, &ConfigManager::configEdited, this, [this] {
        lastToastWasUpdate = false;
    });

    act_startup->setCheckable(true);
    // triggered vs toggled: setChecked() will emit `toggled`, but not `triggered` (which is pure user action)
    connect(act_startup, &QAction::triggered, this, [this](bool checked) {
        Q_UNUSED(checked);
        lastToastWasUpdate = false;
        Startup::toggle();
    });
    // aboutToShow 时查询，反映真实状态（isOn 带 60s 缓存 + 启动时预热，菜单弹出不再等 schtasks 子进程）
    connect(menu, &QMenu::aboutToShow, act_startup, [act_startup] {
        act_startup->setChecked(Startup::isOn());
    });

    // menu_monitor
    {
        auto* monitorGroup = new QActionGroup(menu_monitor);
        monitorGroup->addAction("主显示器")->setData(PrimaryMonitor);
        monitorGroup->addAction("跟随鼠标")->setData(MouseMonitor);

        const auto actions = monitorGroup->actions();
        for (auto* act: actions)
            act->setCheckable(true);

        Q_ASSERT(actions.size() == DisplayMonitor::EnumCount);
        menu_monitor->addActions(actions);

        // 动态响应配置文件修改
        connect(menu_monitor, &QMenu::aboutToShow, this, [monitorGroup] {
            qDebug() << "menu_monitor aboutToShow";
            const auto actions = monitorGroup->actions();
            actions[CFG.getDisplayMonitor()]->setChecked(true);
        });

        connect(monitorGroup, &QActionGroup::triggered, this, [this](QAction* act) {
            lastToastWasUpdate = false;
            auto monitor = static_cast<DisplayMonitor>(act->data().toInt());
            CFG.setDisplayMonitor(monitor);
        });
    }

    connect(act_quit, &QAction::triggered, qApp, &QApplication::quit);

    menu->addAction(headerAction);
    menu->addSeparator(); // 顶部品牌卡片与功能区微光分隔线
    menu->addAction(act_update);
    menu->addAction(act_settings);
    menu->addSeparator(); // 逻辑分组 1：应用维护与配置
    menu->addAction(act_startup);
    menu->addMenu(menu_monitor);
    menu->addSeparator(); // 逻辑分组 2：系统行为与退出
    menu->addAction(act_quit);
    this->setContextMenu(menu);

    // 连续圆角 HRGN 裁切必须在 Show / Resize 尺寸就绪后执行（aboutToShow 阶段 menu->rect() 尚未排版，过早裁切会截断高度）
    auto* menuRegionFilter = new MenuRegionFilter(menu);
    menu->installEventFilter(menuRegionFilter);
    menu_monitor->installEventFilter(menuRegionFilter);

    // 毛玻璃与圆角在【每次弹出时】应用到当时的 HWND：QMenu::popup 会先按目标屏幕创建窗口，
    // 若构造期提前 winId()，原生窗口会被钉在启动屏幕的 DPI 上（多屏混合缩放场景）；重放幂等
    connect(menu, &QMenu::aboutToShow, menu, [this] {
        Theme::refreshSystemVisualSettings();
        const bool transparent = Theme::isTransparencyEnabled();
        HWND hwnd = reinterpret_cast<HWND>(menu->winId());
        setWindowBlur(hwnd, transparent);
        Util::setWindowRoundCorner(hwnd);
        if (headerWidget) {
            headerWidget->refreshIcon();
            if (!KeyboardHooker::isInstalled()) {
                headerWidget->updateStatus(QStringLiteral("键盘钩子未就绪"), QColor(0xFF, 0x95, 0x00));
            } else if (updateReminderPending) {
                headerWidget->updateStatus(QStringLiteral("发现新版本 · 点击更新"), QColor(0xFF, 0x95, 0x00));
            } else {
                headerWidget->updateStatus(QStringLiteral("运行中 · 快捷切换就绪"), QColor(0x34, 0xC7, 0x59));
            }
        }
    });
    connect(menu_monitor, &QMenu::aboutToShow, menu_monitor, [this] {
        Theme::refreshSystemVisualSettings();
        const bool transparent = Theme::isTransparencyEnabled();
        HWND hwnd = reinterpret_cast<HWND>(menu_monitor->winId());
        setWindowBlur(hwnd, transparent);
        Util::setWindowRoundCorner(hwnd);
    });

    // 主题刷新：系统深浅色切换 / 配置修改后即时重新着色
    applyMenuTheme();
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this](Qt::ColorScheme) {
        applyMenuTheme();
    });
    connect(&CFG, &ConfigManager::configEdited, this, [this] {
        Theme::applyConfiguredScheme();
        applyMenuTheme();
    });
}

void SystemTray::applyMenuTheme() {
    Theme::refreshSystemVisualSettings();
    applyMenuThemeTo(menu);
    applyMenuThemeTo(menu_monitor);
}

void SystemTray::applyMenuThemeTo(QMenu* m) {
    if (!m)
        return;
    m->setStyleSheet(Theme::menuStyleSheet());
}

void SystemTray::showSettingsDialog() {
    static QPointer<SettingsDialog> s_settingsDialog;
    if (!s_settingsDialog) {
        s_settingsDialog = new SettingsDialog;
    }
    s_settingsDialog->show();
    s_settingsDialog->raise();
    s_settingsDialog->activateWindow();
}

void SystemTray::showUpdateDialog() {
    // 使用 QPointer + aboutToQuit 清理：既复用实例保留 10 分钟 API 缓存，又避免程序退出时资源泄漏
    static QPointer<UpdateDialog> s_updateDialog;
    if (!s_updateDialog) {
        s_updateDialog = new UpdateDialog;
        QObject::connect(qApp, &QApplication::aboutToQuit, s_updateDialog, &QObject::deleteLater);
    }
    s_updateDialog->show();
    s_updateDialog->raise();
    s_updateDialog->activateWindow();
}
