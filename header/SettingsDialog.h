#ifndef WIN_SWITCHER_SETTINGSDIALOG_H
#define WIN_SWITCHER_SETTINGSDIALOG_H

#include <QDialog>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>

class MacTitleBar;
class MacToggleSwitch;
class MacSegmentedControl;
class QScrollArea;

/// macOS 26 风格独立设置窗口：贴靠右下角托盘区，圆角磨砂通透质感，8K 超清感知
class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget* parent = nullptr);
    ~SettingsDialog() override = default;

    void applyTheme();

protected:
    bool event(QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    void setupUi();
    void adjustDialogGeometry();
    void refreshHeroIcon();

    MacTitleBar* m_titleBar = nullptr;
    QLabel* m_heroIconLabel = nullptr;
    QScrollArea* m_scrollArea = nullptr;
    QWidget* m_scrollContent = nullptr;
    QWidget* m_bottomBar = nullptr;
    MacToggleSwitch* m_startupSwitch = nullptr;
    MacSegmentedControl* m_monitorSeg = nullptr;
    MacSegmentedControl* m_switcherThemeSeg = nullptr;
    MacSegmentedControl* m_glassStyleSeg = nullptr;
    MacSegmentedControl* m_switchBehaviorSeg = nullptr;
    MacToggleSwitch* m_ignoreFullscreenSwitch = nullptr;
    MacSegmentedControl* m_themeSeg = nullptr;
    MacSegmentedControl* m_thumbnailSeg = nullptr;
    MacSegmentedControl* m_layoutSeg = nullptr;
    MacSegmentedControl* m_windowOrderSeg = nullptr;
    MacSegmentedControl* m_desktopScopeSeg = nullptr;
    QPushButton* m_editConfigBtn = nullptr;
    QPushButton* m_checkUpdateBtn = nullptr;
    QPushButton* m_doneBtn = nullptr;
};

#endif // WIN_SWITCHER_SETTINGSDIALOG_H
