#include "utils/KeyboardHooker.h"
#include <QDebug>
#include <QApplication>
#include <QKeyEvent>
#include <QLoggingCategory>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_set>
#include "utils/ConfigManager.h"
#include "utils/Util.h"
#include "widget.h"

// 钩子回调日志类别：默认级别全开（默认输出与原先逐字一致）；现场可用
// QT_LOGGING_RULES="switchtask.hook.debug=false" 精准静音（勿默认禁用——保留既有调试输出）
Q_LOGGING_CATEGORY(lcHook, "switchtask.hook")

namespace {
    // 修饰键内部状态跟踪（消除 GetAsyncKeyState 系统调用与状态滞后，符合 MSDN 低级键盘钩子规范）
    static bool s_altDown = false;
    static bool s_ctrlDown = false;
    static bool s_shiftDown = false;
    static bool s_winDown = false;

    // Tab 自动重复守卫：按住按键时系统约30ms触发一次重复 keydown，pinned 模式下重复的
    // requestShowPinned 会被误判为"再次按下=确认切换"，导致弹出窗口刚显示就被切走（无法保持）。
    // 仅对 Ctrl+Alt+Tab 呼出去重；普通 Alt+Tab 的重复仍放行（按住 Tab 连续切换是原设计行为）。
    static bool s_ctrlTabDown = false;
    // Alt+Tab 呼出/关闭开关自动重复守卫（仅用于默认 SwitchPinned 模式，避免按住 Tab 反复闪开闪关）
    static bool s_altTabDown = false;
    static ULONGLONG s_altTabDownAt = 0;

    // Ctrl+W 自动重复守卫：按住 Ctrl+W 时系统会连续触发重复 keydown；此时若每个重复都执行关闭，
    // 会在"条目被移除后自动改选"的语义下连续关闭用户并未选中的窗口——按住只关一个，松开再按关下一个。
    static bool s_wDown = false;
    static ULONGLONG s_wDownAt = 0; // 守卫激活时刻（超时自愈用）

    // 排除进程列表（由 GUI 线程 reloadConfig 更新，空集合时经原子标志零锁短路）
    std::mutex s_excludedMutex;
    std::unordered_set<std::wstring> s_excludedProcesses;
    std::atomic_bool s_hasExcludedProcesses{false};

    bool shouldBypassForForeground() {
        if (KeyboardHooker::s_ignoreFullscreen.load(std::memory_order_acquire) &&
            Util::isFullscreenExclusiveActive()) {
            return true;
        }
        if (!s_hasExcludedProcesses.load(std::memory_order_acquire))
            return false;

        HWND fg = GetForegroundWindow();
        if (!fg) return false;
        const QString fullPath = Util::getWindowProcessPath(fg);
        if (fullPath.isEmpty()) return false;
        const qsizetype slash = fullPath.lastIndexOf(QLatin1Char('\\'));
        const QString fileName = (slash >= 0 ? fullPath.mid(slash + 1) : fullPath).toLower();
        const std::wstring key = fileName.toStdWString();
        std::lock_guard<std::mutex> lock(s_excludedMutex);
        return s_excludedProcesses.contains(key);
    }
}

void KeyboardHooker::reloadConfig() {
    s_releaseAltSwitch.store(CFG.getSwitchBehavior() == SwitchReleaseAlt, std::memory_order_release);
    s_ignoreFullscreen.store(CFG.getIgnoreFullscreenApps(), std::memory_order_release);
    const QStringList list = CFG.getExcludedProcesses();
    std::unordered_set<std::wstring> nextSet;
    nextSet.reserve(static_cast<size_t>(list.size()));
    for (const QString& item : list) {
        nextSet.insert(item.toStdWString());
    }
    const bool hasAny = !nextSet.empty();
    {
        std::lock_guard<std::mutex> lock(s_excludedMutex);
        s_excludedProcesses.swap(nextSet);
    }
    s_hasExcludedProcesses.store(hasAny, std::memory_order_release);
}

LRESULT CALLBACK keyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
    using Hooker = KeyboardHooker;
    if (nCode == HC_ACTION) {
        auto* pKeyBoard = reinterpret_cast<KBDLLHOOKSTRUCT*>(lParam);

        if (wParam == WM_SYSKEYDOWN || wParam == WM_KEYDOWN) { // Alt & [Alt按下时的Tab]属于SysKey
            // 跟踪修饰键按下状态（零系统调用）
            if (pKeyBoard->vkCode == VK_LMENU || pKeyBoard->vkCode == VK_RMENU || pKeyBoard->vkCode == VK_MENU)
                s_altDown = true;
            else if (pKeyBoard->vkCode == VK_LCONTROL || pKeyBoard->vkCode == VK_RCONTROL || pKeyBoard->vkCode == VK_CONTROL)
                s_ctrlDown = true;
            else if (pKeyBoard->vkCode == VK_LSHIFT || pKeyBoard->vkCode == VK_RSHIFT || pKeyBoard->vkCode == VK_SHIFT)
                s_shiftDown = true;
            else if (pKeyBoard->vkCode == VK_LWIN || pKeyBoard->vkCode == VK_RWIN)
                s_winDown = true;

            // Ctrl+W 按住期间的重复 keydown：无论弹窗是否仍显示，一律吞掉直到 keyup——
            // 否则"关掉最后一项、弹窗自动收起"后残留的重复会漏给恢复焦点的窗口，触发对方的 Ctrl+W
            if (pKeyBoard->vkCode == 'W' && s_wDown) {
                // 超时自愈：keyup 丢失（钩子被系统跳过/被其他钩子吞掉）时，守卫不至于永久吞掉 W 键
                if (GetTickCount64() - s_wDownAt < 2000)
                    return 1;
                s_wDown = false;
            }

            // Alt 状态以硬件内核标志 LLKHF_ALTDOWN 为准，防止 UAC/锁屏/安全桌面吞掉 WM_KEYUP 后 s_altDown 永久卡死劫持 Tab
            const bool isAltKey = (pKeyBoard->vkCode == VK_LMENU || pKeyBoard->vkCode == VK_RMENU || pKeyBoard->vkCode == VK_MENU);
            if (!isAltKey) {
                s_altDown = (pKeyBoard->flags & LLKHF_ALTDOWN) != 0;
            }
            const bool isAltPressed = ((pKeyBoard->flags & LLKHF_ALTDOWN) != 0) || (isAltKey && s_altDown);

            // 懒自愈修饰键：正常按键路径零系统调用；仅当状态机认为某修饰键按下且触发快捷键分支时复核硬件态，根治 UAC/锁屏掉 keyup 导致的粘滞
            auto verifyModifier = [](bool& cached, int vk) -> bool {
                if (!cached) return false;
                if ((GetAsyncKeyState(vk) & 0x8000) == 0) {
                    cached = false;
                }
                return cached;
            };
            auto verifyWin = []() -> bool {
                if (!s_winDown) return false;
                if ((GetAsyncKeyState(VK_LWIN) & 0x8000) == 0 && (GetAsyncKeyState(VK_RWIN) & 0x8000) == 0) {
                    s_winDown = false;
                }
                return s_winDown;
            };

            auto* targetWidget = Hooker::receiver.data();
            const HWND receiverHwnd = Hooker::s_receiverHwnd.load(std::memory_order_acquire);
            const bool isPopupActive = receiverHwnd && IsWindowVisible(receiverHwnd) && !IsIconic(receiverHwnd);

            if (isAltPressed && targetWidget) {
                if (pKeyBoard->vkCode == VK_TAB) {
                    const bool isCtrlPressed = verifyModifier(s_ctrlDown, VK_CONTROL);
                    const ULONGLONG nowMs = GetTickCount64();
                    const ULONGLONG lastReqMs = Hooker::s_showRequestedAt.load(std::memory_order_acquire);
                    const bool showRecentlyQueued = (lastReqMs != 0 && nowMs >= lastReqMs && (nowMs - lastReqMs) < 250);
                    if (!isPopupActive && shouldBypassForForeground()) {
                        return CallNextHookEx(nullptr, nCode, wParam, lParam);
                    }
                    if (isCtrlPressed) {
                        if (s_ctrlTabDown)
                            return 1; // 自动重复事件，忽略（只处理首次按下）
                        s_ctrlTabDown = true;
                        // Ctrl+Alt+Tab：与 Alt+Tab 统一为“呼出 / 再次按下关闭”切换开关（始终驻留）
                        qCDebug(lcHook) << "Ctrl+Alt+Tab detected!";
                        if (isPopupActive || showRecentlyQueued) {
                            Hooker::s_showRequestedAt.store(0, std::memory_order_release);
                            QMetaObject::invokeMethod(targetWidget, "requestClose", Qt::QueuedConnection);
                        } else {
                            Hooker::s_showRequestedAt.store(nowMs, std::memory_order_release);
                            QMetaObject::invokeMethod(targetWidget, "requestShowPinned", Qt::QueuedConnection);
                        }
                        return 1; // 阻止事件传递（拦截系统的 Ctrl+Alt+Tab 固定切换器）
                    }
                    qCDebug(lcHook) << "Alt+Tab detected!";
                    const bool isShiftPressed = verifyModifier(s_shiftDown, VK_SHIFT);
                    const auto shiftModifier = isShiftPressed ? Qt::ShiftModifier : Qt::NoModifier;
                    const bool releaseAltMode = Hooker::s_releaseAltSwitch.load(std::memory_order_acquire);
                    if (!releaseAltMode) {
                        // 默认驻留模式（SwitchPinned）：Alt+Tab 为“呼出 / 再次按下关闭”切换开关
                        if (s_altTabDown && (nowMs - s_altTabDownAt) < 2000)
                            return 1; // 吞掉按住 Tab 期间的系统自动重复 keydown
                        s_altTabDown = true;
                        s_altTabDownAt = nowMs;
                        if (isPopupActive || showRecentlyQueued) {
                            Hooker::s_showRequestedAt.store(0, std::memory_order_release);
                            QMetaObject::invokeMethod(targetWidget, "requestClose", Qt::QueuedConnection);
                        } else {
                            Hooker::s_showRequestedAt.store(nowMs, std::memory_order_release);
                            QMetaObject::invokeMethod(targetWidget, "requestShowPinned", Qt::QueuedConnection);
                        }
                        return 1; // 阻止事件传递
                    }
                    if (isPopupActive || showRecentlyQueued) {
                        // 经典释放即切换模式：按住 Alt 连按 Tab 继续循环选择
                        QApplication::postEvent(targetWidget, new QKeyEvent(QEvent::KeyPress, Qt::Key_Tab, Qt::AltModifier | shiftModifier));
                    } else if (receiverHwnd != GetForegroundWindow()) { // not Foreground
                        Hooker::s_showRequestedAt.store(nowMs, std::memory_order_release);
                        Hooker::s_altGroupActive.store(true, std::memory_order_release);
                        QMetaObject::invokeMethod(targetWidget, "requestShow", Qt::QueuedConnection);
                    } else {
                        // 转发Alt+Tab给Widget
                        QApplication::postEvent(targetWidget, new QKeyEvent(QEvent::KeyPress, Qt::Key_Tab, Qt::AltModifier | shiftModifier)); // async
                    }
                    return 1; // 阻止事件传递
                } else if (pKeyBoard->vkCode == VK_OEM_3) { // ~`
                    if (!isPopupActive && shouldBypassForForeground()) {
                        return CallNextHookEx(nullptr, nCode, wParam, lParam);
                    }
                    qCDebug(lcHook) << "Alt+` detected!";
                    Hooker::s_altGroupActive.store(true, std::memory_order_release);
                    auto shiftModifier = verifyModifier(s_shiftDown, VK_SHIFT) ? Qt::ShiftModifier : Qt::NoModifier;
                    auto event = new QKeyEvent(QEvent::KeyPress, Qt::Key_QuoteLeft, Qt::AltModifier | shiftModifier);
                    QApplication::postEvent(targetWidget, event); // async
                    return 1; // 阻止事件传递
                }
            }

            // 弹出器显示中（pinned）：接管选择/确认/取消键——不依赖系统键盘焦点。
            const HWND fgHwnd = GetForegroundWindow();
            const bool isForeground = (receiverHwnd && fgHwnd == receiverHwnd);
            if (isPopupActive && targetWidget) {
                const bool searchActive = Hooker::s_searchActive.load(std::memory_order_acquire);
                const bool ctrl = verifyModifier(s_ctrlDown, VK_CONTROL);
                const bool winPressed = verifyWin();
                const bool shiftPressed = verifyModifier(s_shiftDown, VK_SHIFT);
                int qtKey = 0;
                if (!winPressed) {
                    auto digitKeyFromVk = [](DWORD vk) -> int {
                        if (vk >= '1' && vk <= '9') return Qt::Key_1 + static_cast<int>(vk - '1');
                        if (vk >= VK_NUMPAD1 && vk <= VK_NUMPAD9) return Qt::Key_1 + static_cast<int>(vk - VK_NUMPAD1);
                        return 0;
                    };
                    if (searchActive) {
                        // 搜索输入模式：放行字符、退格、方向左右、空格、IME 与剪贴板快捷键，仅拦截导航/确认/退出/关窗与 Alt+1~9 直达
                        if (isForeground && isAltPressed && !ctrl && !shiftPressed) {
                            qtKey = digitKeyFromVk(pKeyBoard->vkCode);
                        }
                        if (!qtKey) {
                            switch (pKeyBoard->vkCode) {
                                case VK_TAB:    if (!isAltPressed && !ctrl) qtKey = Qt::Key_Tab; break;
                                case VK_RETURN: if (!ctrl && isForeground) qtKey = Qt::Key_Return; break;
                                case VK_ESCAPE: if (!ctrl) qtKey = Qt::Key_Escape; break;
                                case VK_UP:     if (!ctrl) qtKey = Qt::Key_Up; break;
                                case VK_DOWN:   if (!ctrl) qtKey = Qt::Key_Down; break;
                                case 'W':
                                    if (isForeground && ctrl && !shiftPressed) {
                                        s_wDown = true;
                                        s_wDownAt = GetTickCount64();
                                        qtKey = Qt::Key_W;
                                    }
                                    break;
                                default: break;
                            }
                        }
                    } else {
                        if (isForeground && !ctrl && !shiftPressed) {
                            qtKey = digitKeyFromVk(pKeyBoard->vkCode);
                        }
                        if (!qtKey) {
                            switch (pKeyBoard->vkCode) {
                                // Alt 按住时 Tab/` 已由上方分支处理；Esc/方向键/Tab 即使弹窗抢焦点失败也保持可控
                                case VK_TAB:    if (!isAltPressed && !ctrl) qtKey = Qt::Key_Tab; break;
                                case VK_OEM_3:  if (!isAltPressed && !ctrl) qtKey = Qt::Key_QuoteLeft; break;
                                case VK_OEM_2:  if (isForeground && !isAltPressed && !ctrl && !shiftPressed) qtKey = Qt::Key_Slash; break; // '/' 打开搜索
                                case VK_RETURN: if (!ctrl && isForeground) qtKey = Qt::Key_Return; break; // 确认键有副作用：仅弹窗持有前台时接管（防止吞掉其他程序里的回车）
                                case VK_SPACE:  if (!ctrl && isForeground) qtKey = Qt::Key_Space; break;
                                case VK_ESCAPE: if (!ctrl) qtKey = Qt::Key_Escape; break; // Ctrl+Esc=开始菜单，放行
                                case VK_UP:     if (!ctrl) qtKey = Qt::Key_Up; break;
                                case VK_DOWN:   if (!ctrl) qtKey = Qt::Key_Down; break;
                                case VK_LEFT:   if (!ctrl) qtKey = Qt::Key_Left; break;
                                case VK_RIGHT:  if (!ctrl) qtKey = Qt::Key_Right; break;
                                case VK_HOME:   if (!isAltPressed && !ctrl) qtKey = Qt::Key_Home; break;
                                case VK_END:    if (!isAltPressed && !ctrl) qtKey = Qt::Key_End; break;
                                case 'E':       if (isForeground && !ctrl) qtKey = Qt::Key_E; break;      // ESDF 左手盲操 ↑（保留原始键码以便单行模式与 ↑ 区分）
                                case 'D':       if (isForeground && !ctrl) qtKey = Qt::Key_D; break;      // ESDF 左手盲操 ↓（保留原始键码以便单行模式与 ↓ 区分）
                                case 'S':       if (isForeground && !ctrl) qtKey = Qt::Key_Left; break;  // ESDF 左手盲操 ←
                                case 'F':
                                    if (isForeground && !isAltPressed && ctrl && !shiftPressed)
                                        qtKey = Qt::Key_F;      // Ctrl+F 打开搜索
                                    else if (isForeground && !ctrl)
                                        qtKey = Qt::Key_Right;  // ESDF 左手盲操 →
                                    break;
                                case 'H':       if (isForeground && !ctrl) qtKey = Qt::Key_Left; break;
                                case 'J':       if (isForeground && !ctrl) qtKey = Qt::Key_Down; break;
                                case 'K':       if (isForeground && !ctrl) qtKey = Qt::Key_Up; break;
                                case 'L':       if (isForeground && !ctrl) qtKey = Qt::Key_Right; break;
                                case 'W':
                                    if (isForeground && ctrl && !shiftPressed) { // Ctrl+Shift+W 是许多软件的快捷键：放行，勿吞
                                        s_wDown = true;
                                        s_wDownAt = GetTickCount64();
                                        qtKey = Qt::Key_W;
                                    }
                                    break;
                                default: break;
                            }
                        }
                    }
                }
                if (qtKey) {
                    Qt::KeyboardModifiers mods = shiftPressed ? Qt::ShiftModifier : Qt::NoModifier;
                    if (qtKey == Qt::Key_Tab)
                        mods |= Qt::AltModifier; // 无修饰键的 Tab 会被 QWidget::event 当焦点切换吞掉，带 Alt 可绕过
                    if (qtKey >= Qt::Key_1 && qtKey <= Qt::Key_9 && isAltPressed)
                        mods |= Qt::AltModifier; // Alt+1~9 直达保留 Alt 修饰键，兼容搜索模式下放行
                    if (qtKey == Qt::Key_W || qtKey == Qt::Key_F)
                        mods |= Qt::ControlModifier; // 仅 W/F 在 ctrl 按下时被拦截
                    QApplication::postEvent(targetWidget, new QKeyEvent(QEvent::KeyPress, qtKey, mods));
                    return 1; // 阻止系统投递：按键仅由弹出器处理
                }
            }
        } else if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) {
            // 跟踪修饰键释放状态（零系统调用；复用外层 pKeyBoard，消除 MSVC C4456 遮蔽警告）
            if (pKeyBoard->vkCode == VK_LMENU || pKeyBoard->vkCode == VK_RMENU || pKeyBoard->vkCode == VK_MENU) {
                s_altDown = false;
                s_altTabDown = false;
            }
            else if (pKeyBoard->vkCode == VK_LCONTROL || pKeyBoard->vkCode == VK_RCONTROL || pKeyBoard->vkCode == VK_CONTROL)
                s_ctrlDown = false;
            else if (pKeyBoard->vkCode == VK_LSHIFT || pKeyBoard->vkCode == VK_RSHIFT || pKeyBoard->vkCode == VK_SHIFT)
                s_shiftDown = false;
            else if (pKeyBoard->vkCode == VK_LWIN || pKeyBoard->vkCode == VK_RWIN)
                s_winDown = false;

            if (pKeyBoard->vkCode == VK_TAB) {
                s_ctrlTabDown = false; // 释放时重置自动重复守卫
                s_altTabDown = false;
            }
            if (pKeyBoard->vkCode == 'W')
                s_wDown = false; // Ctrl+W 释放：重置自动重复守卫

            auto* targetWidget = Hooker::receiver.data();
            if ((pKeyBoard->vkCode == VK_LMENU || pKeyBoard->vkCode == VK_RMENU || pKeyBoard->vkCode == VK_MENU) && targetWidget) {
                const HWND receiverHwnd = Hooker::s_receiverHwnd.load(std::memory_order_acquire);
                const bool isPopupActive = receiverHwnd && IsWindowVisible(receiverHwnd) && !IsIconic(receiverHwnd);
                if (Hooker::s_altGroupActive.exchange(false, std::memory_order_acq_rel) || isPopupActive) {
                    qCDebug(lcHook) << "Alt released!";
                    auto event = new QKeyEvent(QEvent::KeyRelease, Qt::Key_Alt, Qt::NoModifier);
                    QApplication::postEvent(targetWidget, event); // async
                }
            }
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

KeyboardHooker::KeyboardHooker(QWidget* _receiver) {
    if (KeyboardHooker::receiver) {
        qWarning() << "Only one KeyboardHooker can be installed!";
        return;
    }
    if (!_receiver) {
        qWarning() << "Receiver is nullptr!";
        return;
    }
    KeyboardHooker::receiver = _receiver;
    KeyboardHooker::s_receiverHwnd.store(reinterpret_cast<HWND>(_receiver->winId()), std::memory_order_release);
    KeyboardHooker::reloadConfig();

    auto installedPromise = std::make_shared<std::promise<bool>>();
    auto installedFuture = installedPromise->get_future();

    m_thread = std::thread([this, installedPromise]() {
        // 强制创建线程消息队列
        MSG msg;
        PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
        m_threadId.store(GetCurrentThreadId(), std::memory_order_release);

        // 提升钩子线程优先级为最高，保证系统按键派发零延迟
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);

        // 初始化修饰键初始状态（自愈初始按下）
        s_altDown = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
        s_ctrlDown = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
        s_shiftDown = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
        s_winDown = (GetAsyncKeyState(VK_LWIN) & 0x8000) != 0 || (GetAsyncKeyState(VK_RWIN) & 0x8000) != 0;

        HHOOK h_keyboard = SetWindowsHookExW(WH_KEYBOARD_LL, (HOOKPROC) keyboardProc, GetModuleHandleW(nullptr), 0);
        if (!h_keyboard) {
            installedPromise->set_value(false);
            return;
        }

        KeyboardHooker::s_installed.store(true, std::memory_order_release);
        installedPromise->set_value(true);

        // 独立专属消息循环：永远不被 GUI 主线程的绘制、计算或 I/O 阻塞
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        UnhookWindowsHookEx(h_keyboard);
        KeyboardHooker::s_installed.store(false, std::memory_order_release);
    });

    if (installedFuture.wait_for(std::chrono::seconds(2)) == std::future_status::ready && installedFuture.get()) {
        qInfo() << "KeyboardHooker installed in dedicated thread ID:" << m_threadId.load(std::memory_order_acquire);
    } else {
        qWarning() << "Failed to install KeyboardHooker in dedicated thread!";
    }
}

KeyboardHooker::~KeyboardHooker() {
    KeyboardHooker::s_installed.store(false, std::memory_order_release);
    KeyboardHooker::s_receiverHwnd.store(nullptr, std::memory_order_release);
    KeyboardHooker::s_showRequestedAt.store(0, std::memory_order_release);
    KeyboardHooker::s_altGroupActive.store(false, std::memory_order_release);
    KeyboardHooker::s_searchActive.store(false, std::memory_order_release);
    if (const DWORD tid = m_threadId.load(std::memory_order_acquire); tid != 0) {
        PostThreadMessageW(tid, WM_QUIT, 0, 0);
        if (m_thread.joinable()) {
            m_thread.join();
        }
    }
    KeyboardHooker::receiver = nullptr;
    qDebug() << "KeyboardHooker uninstalled";
}
