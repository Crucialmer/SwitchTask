#include <QList>
#include "utils/Util.h"
#include <appmodel.h>
#include "utils/AppUtil.h"
#include <QDebug>
#include <QFileInfo>
#include <QDir>
#include "utils/QtWin.h"
#include <commoncontrols.h>
#include <ShObjIdl_core.h>
#include <shobjidl.h>
#include <QDomDocument>
#include <QPainter>
#include <QPainterPath>
#include <cmath>
#include <string>
#include <propkey.h>
#include <propsys.h>
#include <UIAutomation.h>
#include <algorithm>
#include <atlbase.h>
#include <minappmodel.h>
#include <tlhelp32.h>
#include <shlobj_core.h>
#include <QFileIconProvider>
#include <qoperatingsystemversion.h>



#include <QThread>
#include <QMutex>
#include <QCoreApplication>
#include <QSet>
#include <QTimer>
#include <QDateTime>
#include <QImage>
#include <QCache>
#include <QStringView>
#include <atomic>
#include <cstdint>

namespace Util {
    QString getWindowTitle(HWND hwnd) {
        // 常见标题长度 ≤ 254：走栈缓冲零堆分配（弹窗逐窗口调用）；更长（len==255 可能被截断）走原堆路径
        wchar_t buffer[256];
        const int len = GetWindowTextW(hwnd, buffer, 256);
        if (len < 255)
            return QString::fromWCharArray(buffer, len);
        const int fullLen = GetWindowTextLengthW(hwnd) + 1; // include '\0'
        if (fullLen <= 1) return {};
        auto* title = new wchar_t[fullLen];
        GetWindowText(hwnd, title, fullLen);
        QString result = QString::fromWCharArray(title);
        delete[] title;
        return result;
    }

    QString getClassName(HWND hwnd) { // 性能还可以，0.02ms
        const int MAX = 256;
        wchar_t className[MAX] = {}; // 零初始化：句柄失效时 GetClassName 不写入缓冲，直接读未初始化栈内存是 UB
        if (GetClassName(hwnd, className, MAX) <= 0)
            return {}; // 失败返回空串（与上游 size()>0 门禁语义一致：此类窗口本就不应入列表）
        return QString::fromWCharArray(className);
    }

    /// 获取窗口的 DWM_CLOAKED 原因标志（0=可见；DWM_CLOAKED_APP/SHELL/INHERITED）
    DWORD getWindowCloakedReason(HWND hwnd) {
        DWORD cloaked = 0;
        const HRESULT hr = DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
        return SUCCEEDED(hr) ? cloaked : 0;
    }

    /// 判断窗口是否被隐藏，与IsWindowVisible不同，两者需要同时判断
    bool isWindowCloaked(HWND hwnd) {
        return getWindowCloakedReason(hwnd) != 0;
    }

    bool isProcessElevated(HANDLE hProcess) {
        HANDLE hToken = nullptr;
        if (!OpenProcessToken(hProcess, TOKEN_QUERY, &hToken)) {
            qDebug() << "OpenProcessToken failed" << GetLastError();
            return false;
        }

        TOKEN_ELEVATION elevation;
        DWORD size;
        bool isElevated = false;

        if (GetTokenInformation(hToken, TokenElevation, &elevation, sizeof(elevation), &size)) {
            isElevated = (elevation.TokenIsElevated != 0);
        } else {
            qDebug() << "GetTokenInformation failed" << GetLastError();
        }

        CloseHandle(hToken);
        return isElevated;
    }

    /// 判断窗口是否处于提升状态（管理员权限），有趣的是"任务管理器"是`Elevated`的，但是无需经过UAC确认，可能系统应用自动提升
    bool isWindowElevated(HWND hwnd) {
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (!pid) // 句柄失效时 pid 无写入保证：以 0 防御，避免用未初始化值调 OpenProcess
            return false;

        HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (hProcess == nullptr) {
            qDebug() << "OpenProcess failed" << GetLastError();
            return false;
        }

        bool isAdmin = isProcessElevated(hProcess);

        CloseHandle(hProcess);
        return isAdmin;
    }

    // slow
    QString getProcessPath(DWORD pid) {
        // 只需要 PROCESS_QUERY_LIMITED_INFORMATION：QueryFullProcessImageNameW 自 Vista 起可用，
        // 不再依赖 PsApi 的 GetModuleFileNameEx（后者在 Win10 之前要求更高的访问权限，且写死 MAX_PATH）
        HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!hProcess) {
            qWarning() << "getProcessPath: OpenProcess failed, pid:" << pid << GetLastError();
            return {};
        }

        // 动态缓冲：超过 MAX_PATH 的长路径不会再被截断成错误路径。
        // 截断会让路径比较失败，进而使该窗口在切换器里静默消失（见 prepareWindowList 的空路径门禁）
        QString path;
        DWORD cap = 1024;
        for (int attempt = 0; attempt < 3; ++attempt) {
            std::wstring buf(cap, L'\0');
            DWORD len = cap;
            if (QueryFullProcessImageNameW(hProcess, 0, buf.data(), &len)) {
                path = QString::fromWCharArray(buf.data(), static_cast<int>(len));
                break;
            }
            if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
                qWarning() << "getProcessPath: QueryFullProcessImageNameW failed, pid:" << pid << GetLastError();
                break;
            }
            cap *= 4;
        }
        CloseHandle(hProcess);
        return path;
    }

    // slow
    QString getWindowProcessPath(HWND hwnd, const QString& knownClassName) {
        const bool isFrame = knownClassName.isEmpty()
                                 ? AppUtil::isAppFrameWindow(hwnd) // 类名未预先取得：自行查询
                                 : knownClassName == AppUtil::AppFrameWindowClass; // 枚举已取得类名：免二次查询
        if (isFrame) { // AppFrame 用于焦点和窗口操作
            if (auto core = AppUtil::getAppCoreWindow(hwnd)) // AppCore 用于获取exe路径
                hwnd = core;
            // 取不到 Core（如最小化时脱离 Frame）：保留 Frame 句柄兜底，避免窗口因空路径被整窗丢弃
        }

        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (!pid)
            return {};

        // HWND → 路径缓存：每次弹窗都要为每个窗口解析一次路径（OpenProcess + 查询），
        // 而窗口句柄在一次会话内基本稳定。用 pid 校验句柄复用：HWND 被新进程接管时 pid 必然变化。
        // thread_local：后台图标预取线程也会调用 listValidWindows → 这里，避免跨线程共享容器。
        struct Entry { DWORD pid; QString path; };
        thread_local QHash<HWND, Entry> pathCache;
        if (const auto it = pathCache.constFind(hwnd); it != pathCache.constEnd() && it->pid == pid)
            return it->path;

        auto path = getProcessPath(pid);
        if (!path.isEmpty()) {
            if (pathCache.size() >= 512) pathCache.clear(); // 有界：防止长时间运行无限增长
            pathCache.insert(hwnd, Entry{pid, path});
        }
        return path;
    }

    /// 根据可执行文件路径查找进程 PID
    DWORD findProcessByPath(const QString& exePath) {
        DWORD targetPID = 0;
        const QString exeName = QFileInfo(exePath).fileName();
        const QStringView exeNameView(exeName); // 零分配比较：快照逐条比对不再构造 QString
        // Warning: snapshot是消耗品，不能重复使用
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snapshot == INVALID_HANDLE_VALUE) {
            return 0;
        }

        PROCESSENTRY32 entry = {sizeof(PROCESSENTRY32)};
        if (Process32First(snapshot, &entry)) {
            do {
                // 先用进程名短路：全系统绝大多数进程名与目标不符，避免逐一 OpenProcess 查询完整路径
                const auto entryName = QStringView(reinterpret_cast<const char16_t*>(entry.szExeFile),
                                                   static_cast<qsizetype>(wcslen(entry.szExeFile)));
                if (entryName.compare(exeNameView, Qt::CaseInsensitive) != 0)
                    continue;
                QString processPath = getProcessPath(entry.th32ProcessID);
                if (QString::compare(processPath, exePath, Qt::CaseInsensitive) == 0) {
                    targetPID = entry.th32ProcessID;
                    break;
                }
            } while (Process32Next(snapshot, &entry));
        }

        CloseHandle(snapshot);
        return targetPID;
    }

    /// 获取所有子进程的路径
    QList<QString> getChildProcessPaths(DWORD parentPID) {
        QList<QString> childPaths;

        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snapshot == INVALID_HANDLE_VALUE) {
            return childPaths;
        }

        PROCESSENTRY32 entry = {sizeof(PROCESSENTRY32)};
        if (Process32First(snapshot, &entry)) {
            do {
                if (entry.th32ParentProcessID == parentPID) {
                    QString processPath = getProcessPath(entry.th32ProcessID);
                    if (!processPath.isEmpty()) {
                        childPaths.append(processPath);
                    }
                }
            } while (Process32Next(snapshot, &entry));
        }

        CloseHandle(snapshot);
        return childPaths;
    }

    /// 根据exe路径查找所有子进程的路径
    QList<QString> getChildProcessPaths(const QString& exePath) {
        if (auto pid = findProcessByPath(exePath)) {
            return getChildProcessPaths(pid);
        }
        return {};
    }

    QString getFileDescription(const QString& path) {
        // 记忆化：Shell 属性查询较慢（悬停经过无标题窗口项、启动回退扫描都会反复查询同一路径），
        // 同一路径在本进程生命周期内结果不变（与 AppUtil 的 app2Path/desc2Path 缓存同风格）
        static QHash<QString, QString> descCache;
        if (const auto it = descCache.constFind(path); it != descCache.constEnd())
            return it.value();
        if (descCache.size() >= 512)
            descCache.clear();

        QString desc = QFileInfo(path).completeBaseName(); // fallback to base name

        // 使用 CComPtr 自动释放 IShellItem2 接口
        CComPtr<IShellItem2> pItem;
        HRESULT hr = SHCreateItemFromParsingName(path.toStdWString().c_str(), nullptr, IID_PPV_ARGS(&pItem));
        if (SUCCEEDED(hr)) {
            // 使用 CComHeapPtr 自动释放字符串（调用 CoTaskMemFree）
            CComHeapPtr<WCHAR> pValue;
            hr = pItem->GetString(PKEY_FileDescription, &pValue);
            if (SUCCEEDED(hr))
                desc = QString::fromWCharArray(pValue);
            else
                qWarning() << "No FileDescription, fallback to file name:" << desc;
        } else {
            qWarning() << "SHCreateItemFromParsingName() failed";
        }

        descCache.insert(path, desc);
        return desc;
    }

    bool isTopMost(HWND hwnd) {
        return GetWindowLong(hwnd, GWL_EXSTYLE) & WS_EX_TOPMOST;
    }

    /// 将焦点从[自身]切换至[指定窗口]
    /// <br> 注意：如果自身没有焦点，可能失败 if without `force` arg
    void switchToWindow(HWND hwnd, bool force) {
        const bool isOtherDesktop = (getWindowCloakedReason(hwnd) & DWM_CLOAKED_SHELL) != 0;
        if (IsIconic(hwnd))
            ShowWindow(hwnd, SW_RESTORE);
        if (isOtherDesktop) {
            // 跨虚拟桌面窗口先通过 SwitchToThisWindow 触发 Windows Shell 自动切换桌面
            SwitchToThisWindow(hwnd, TRUE);
        }
        const HWND prevForeground = GetForegroundWindow();
        if (force) { // 强制措施(hack)
            // 如果本进程没有前台窗口，则Windows不允许抢占焦点，此时需要hack技巧
            // 此处模拟任意按键均可（除了LAlt，因为我们正按着）; 推测是满足了：调用进程收到了最后一个输入事件
            // !!但是如果模拟RAlt的话，会导致切换后目标窗口的Menu处于焦点状态，导致滚轮和键盘操作不符预期，还会导致于Alt相关快捷键意外触发(Alt+Space)
            // doc: https://learn.microsoft.com/zh-cn/windows/win32/api/winuser/nf-winuser-setforegroundwindow?redirectedfrom=MSDN
            // ref: https://github.com/stianhoiland/cmdtab/blob/746c41226cdd820c26eadf00eb86b45896dc1dcd/src/cmdtab.c#L144
            // ref: https://stackoverflow.com/questions/10740346/setforegroundwindow-only-working-while-visual-studio-is-open
            // ref: https://stackoverflow.com/questions/53706056/how-to-activate-window-started-by-another-process
            // ref: [Foreground activation permission is like love: You can’t steal it, it has to be given to you]
            //      https://devblogs.microsoft.com/oldnewthing/20090220-00/?p=19083
            // 还有一种比较常见的方法是：AttachThreadInput
            // 另一个技巧是： AllocConsole ?
            // ref: https://github.com/sigoden/window-switcher/blob/0c99b27823b4e6abd21e73f505a7c2cd8c21f59b/src/utils/window.rs#L122

            // Hack: 这里我们模拟一个空的键盘输入即可，目的是让本进程成为“最近产生输入的进程”，以获取设置前台窗口的权限
            // ref: https://github.com/stianhoiland/cmdtab/blob/d33730f52af40f46545b086953158a5382f2a05b/src/cmdtab.c#L488
            // ref: https://github.com/microsoft/PowerToys/blob/7d0304fd06939d9f552e75be9c830db22f8ff9e2/src/modules/fancyzones/FancyZonesLib/util.cpp#L376
            INPUT input = {.type = INPUT_KEYBOARD};
            SendInput(1, &input, sizeof(INPUT));
            SetForegroundWindow(hwnd);
        } else {
            // 如果本进程has前台窗口，则可以随意调用该函数转移焦点
            SetForegroundWindow(hwnd);
        }
        // 回退链：非管理员进程对高权限窗口 SetForegroundWindow 会静默失败（UIPI 拦截），
        // 此时降级为"最小破坏"方案：前置 Z 序（不激活）+ 恢复最小化 + 系统闪烁提示，
        // 保证窗口至少可见并处于任务栏最前，用户一次点击即可获得焦点。
        if (GetForegroundWindow() != hwnd && prevForeground != hwnd) {
            qWarning() << "SetForegroundWindow failed (elevated target?), fallback to topmost-without-activate:" << hwnd;
            if (IsIconic(hwnd))
                ShowWindow(hwnd, SW_SHOWNOACTIVATE);
            SetWindowPos(hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            if (!IsIconic(hwnd))
                FlashWindow(hwnd, TRUE); // 任务栏闪烁提示（非激活）
        }
    }

    /// bring to Top(Z-Order), but not activate it<br>
    /// note: ignore topmost window
    void bringWindowToTop(HWND hwnd, HWND hWndInsertAfter) {
        if (isTopMost(hwnd)) return;
        LockSetForegroundWindow(LSFW_LOCK); // avoid focus stolen
        if (IsIconic(hwnd))
            ShowWindow(hwnd, SW_SHOWNOACTIVATE);
        // HWND_TOP not works well
        // ref: https://stackoverflow.com/questions/5257977/how-to-bring-other-app-window-to-front-without-activating-it
        // 给一个基准HWND相较于HWND_TOPMOST更稳定，防止hwnd抢占焦点或倒反天罡遮挡，同时增加Z序调整成功率
        // such as: 特别是Windows Terminal，不仅抢焦点、遮挡，有时候还toTop失败; 不过 hWndInsertAfter == this->hWnd()就好多了
        SetWindowPos(hwnd, hWndInsertAfter, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        // 如果 `hWndInsertAfter` 是TOPMOST，那么hwnd也会变成TOPMOST
        SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        LockSetForegroundWindow(LSFW_UNLOCK);
    }

    namespace {
        /// 校验被 Shell 隐藏的窗口是否确实属于另一个有效虚拟桌面（剔除挂起 UWP / 幽灵壳窗口）
        bool isWindowOnAnotherVirtualDesktop(HWND hwnd, IVirtualDesktopManager* vdm) {
            if (!vdm)
                return false;
            BOOL onCurrent = TRUE;
            if (FAILED(vdm->IsWindowOnCurrentVirtualDesktop(hwnd, &onCurrent)) || onCurrent)
                return false;
            GUID desktopId = GUID_NULL;
            if (FAILED(vdm->GetWindowDesktopId(hwnd, &desktopId)) || IsEqualGUID(desktopId, GUID_NULL))
                return false;
            return true;
        }

        bool isWindowAcceptableImpl(HWND hwnd,
                                    bool skipVisibleCheck,
                                    QString* pathOut,
                                    QString* classOut,
                                    bool includeOtherDesktops,
                                    bool* isOnOtherDesktopOut,
                                    IVirtualDesktopManager* vdm) {
            // 1. 超高频快筛：绝大多数系统后台无用窗口没有标题，立即拒绝（纯内存属性查询，耗时 ~0.001ms）
            if (GetWindowTextLengthW(hwnd) <= 0)
                return false;

            // 2. 样式快筛：工具窗口和无 APPWINDOW 标志的被拥有窗口排除在任务切换器之外
            const LONG exStyle = GetWindowLongW(hwnd, GWL_EXSTYLE);
            if (exStyle & WS_EX_TOOLWINDOW)
                return false;
            if (GetWindow(hwnd, GW_OWNER) && !(exStyle & WS_EX_APPWINDOW))
                return false;

            // 3. 可见性与 Cloaked 过滤（放在标题与样式之后，避免对无标题后台窗口发起昂贵的 DWM IPC）
            if (!skipVisibleCheck && !IsWindowVisible(hwnd))
                return false;

            bool onOtherDesktop = false;
            const DWORD cloaked = getWindowCloakedReason(hwnd);
            if (cloaked != 0) {
                if (!includeOtherDesktops)
                    return false;
                if ((cloaked & DWM_CLOAKED_SHELL) == 0 || (cloaked & DWM_CLOAKED_APP) != 0)
                    return false;
                CComPtr<IVirtualDesktopManager> localVdm;
                IVirtualDesktopManager* activeVdm = vdm;
                if (!activeVdm) {
                    if (SUCCEEDED(CoCreateInstance(CLSID_VirtualDesktopManager, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&localVdm))))
                        activeVdm = localVdm.p;
                }
                if (!isWindowOnAnotherVirtualDesktop(hwnd, activeVdm))
                    return false;
                onOtherDesktop = true;
            }

            // 4. 类名获取与黑名单零堆分配初筛
            wchar_t clsBuf[128] = {};
            const int clsLen = GetClassNameW(hwnd, clsBuf, 128);
            if (clsLen <= 0)
                return false;

            if (wcscmp(clsBuf, L"Progman") == 0 ||
                wcscmp(clsBuf, L"WorkerW") == 0 ||
                wcscmp(clsBuf, L"Shell_TrayWnd") == 0 ||
                wcscmp(clsBuf, L"Windows.UI.Core.CoreWindow") == 0 ||
                wcscmp(clsBuf, L"CEF-OSC-WIDGET") == 0 ||
                wcsncmp(clsBuf, L"imestatuspop_classname{", 23) == 0) {
                return false;
            }

            const QString className = QString::fromWCharArray(clsBuf, clsLen);
            const QString path = getWindowProcessPath(hwnd, className);
            if (path.isEmpty())
                return false;

            // 5. 路径与可执行文件名零堆分配过滤
            if (path.compare(QLatin1String(R"(C:\Windows\System32\wscript.exe)"), Qt::CaseInsensitive) == 0)
                return false;

            const int slashIdx = path.lastIndexOf(QLatin1Char('\\'));
            const QStringView fnView = (slashIdx >= 0) ? QStringView(path).sliced(slashIdx + 1) : QStringView(path);
            if (fnView.compare(u"Nahimic3.exe", Qt::CaseInsensitive) == 0 ||
                fnView.compare(u"Follower.exe", Qt::CaseInsensitive) == 0 ||
                fnView.compare(u"QQ Follower.exe", Qt::CaseInsensitive) == 0) {
                return false;
            }

            if (pathOut)
                *pathOut = path;
            if (classOut)
                *classOut = className;
            if (isOnOtherDesktopOut)
                *isOnOtherDesktopOut = onOtherDesktop;
            return true;
        }
    }

    /// filter HWND by some rules
    /// @param skipVisibleCheck skip IsWindowVisible check<br>
    /// 在窗口创建过程中，会触发 EVENT_SYSTEM_FOREGROUND，但是这瞬间 IsWindowVisible 为false
    bool isWindowAcceptable(HWND hwnd,
                            bool skipVisibleCheck,
                            QString* pathOut,
                            QString* classOut,
                            bool includeOtherDesktops,
                            bool* isOnOtherDesktopOut) {
        return isWindowAcceptableImpl(hwnd, skipVisibleCheck, pathOut, classOut, includeOtherDesktops, isOnOtherDesktopOut, nullptr);
    }

    namespace {
        /// EnumWindows 回调上下文：收集通过过滤的窗口，并可选带回其进程路径（枚举时已解析）
        struct EnumWindowsCtx {
            QList<HWND>* windowList;
            QHash<HWND, QString>* pathMap; // 可空
            QHash<HWND, QString>* classMap; // 可空
            bool includeOtherDesktops = false;
            QHash<HWND, bool>* otherDesktopMap = nullptr; // 可空
            IVirtualDesktopManager* vdm = nullptr; // 栈生命周期绑定在 enumWindows 内
            QString path; // 当前窗口进程路径（回调内临时存放）
            QString className; // 当前窗口类名（回调内临时存放）
        };
    }

    BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam) {
        auto* ctx = reinterpret_cast<EnumWindowsCtx*>(lParam);
        ctx->path.clear();
        ctx->className.clear();
        bool onOtherDesktop = false;
        if (isWindowAcceptableImpl(hwnd,
                                   false,
                                   ctx->pathMap ? &ctx->path : nullptr,
                                   ctx->classMap ? &ctx->className : nullptr,
                                   ctx->includeOtherDesktops,
                                   ctx->otherDesktopMap ? &onOtherDesktop : nullptr,
                                   ctx->vdm)) {
            ctx->windowList->append(hwnd);
            if (ctx->pathMap)
                ctx->pathMap->insert(hwnd, ctx->path);
            if (ctx->classMap)
                ctx->classMap->insert(hwnd, ctx->className);
            if (ctx->otherDesktopMap)
                ctx->otherDesktopMap->insert(hwnd, onOtherDesktop);
        }
        return TRUE;
    }

    QList<HWND> enumWindows(QHash<HWND, QString>* pathMap,
                            QHash<HWND, QString>* classMap,
                            bool includeOtherDesktops,
                            QHash<HWND, bool>* otherDesktopMap) {
        QList<HWND> list;
        CComPtr<IVirtualDesktopManager> vdm;
        if (includeOtherDesktops) {
            if (FAILED(CoCreateInstance(CLSID_VirtualDesktopManager, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&vdm)))) {
                qWarning() << "CoCreateInstance(CLSID_VirtualDesktopManager) failed; falling back to current desktop";
            }
        }
        EnumWindowsCtx ctx{&list, pathMap, classMap, includeOtherDesktops, otherDesktopMap, vdm.p, {}, {}};
        // only enum top-level windows
        EnumWindows(EnumWindowsProc, reinterpret_cast<LPARAM>(&ctx));
        return list;
    }

    BOOL CALLBACK EnumChildWindowsProc(HWND hwnd, LPARAM lParam) {
        auto* windowList = reinterpret_cast<QList<HWND>*>(lParam);
        windowList->append(hwnd);
        return TRUE;
    }

    QList<HWND> enumChildWindows(HWND hwnd) {
        QList<HWND> list;
        EnumChildWindows(hwnd, EnumChildWindowsProc, reinterpret_cast<LPARAM>(&list));
        return list;
    }

    // about 2ms
    QList<HWND> listValidWindows(QHash<HWND, QString>* pathMap,
                                 QHash<HWND, QString>* classMap,
                                 bool includeOtherDesktops,
                                 QHash<HWND, bool>* otherDesktopMap) {
        qDebug() << "#List Valid Windows";
        static const bool isUserAdmin = IsUserAnAdmin(); // 和 isProcessElevated(GetCurrentProcess()) 好像没区别？
        // 非管理员模式下逐窗口的“高权限”探测（一次 OpenProcess 链）仅供诊断日志用：默认关闭，
        // 设置环境变量 SWITCHTASK_LOG_ELEVATED=1 后启用（弹窗/预取热路径不再为此付出系统调用开销）
        static const bool logElevatedWindows = !isUserAdmin && qEnvironmentVariableIsSet("SWITCHTASK_LOG_ELEVATED");
        using namespace AppUtil;
        QList<HWND> list;
        const auto winList = Util::enumWindows(pathMap, classMap, includeOtherDesktops, otherDesktopMap);
        if (!logElevatedWindows)
            return winList; // 默认路径直接复用枚举结果（省去诊断用的二次复制；EnumWindows 不会给出空句柄）
        for (auto hwnd: winList) {
            if (!hwnd) continue;
            // 高权限窗口：非管理员运行时也纳入列表（switchToWindow 内置 SetForegroundWindow
            // 失败时的回退链，见其注释），最大化非管理员模式下的可用功能。
            // 管理员窗口的 exe 路径经 PROCESS_QUERY_LIMITED_INFORMATION 仍可读取（图标/标题正常）。
            if (logElevatedWindows && isWindowElevated(hwnd)) {
                qDebug() << "#elevated window included (non-admin mode):" << hwnd << getWindowTitle(hwnd);
            }

            /* fix `isWindowCloaked()`之后，以下代码无用
            auto className = Util::getClassName(hwnd);
            // ref: https://blog.csdn.net/qq_59075481/article/details/139574981
            if (className == AppFrameWindowClass) { // UWP的父窗口
                const auto childList = Util::enumChildWindows(hwnd);
                auto title = getWindowTitle(hwnd);
                HWND coreChild = nullptr;
                for (HWND child: childList) {
                    // UWP的本体应该是`Windows.UI.Core.CoreWindow`，但是enumWindows有时候枚举不到 [因为只能枚举顶层窗口]
                    // 只能通过`ApplicationFrameWindow`曲线救国 [正道]
                    // 但是有些情况下（最小化），UWP的本体又会从`ApplicationFrameWindow`中分离出来，不属于子窗口，两种情况都要处理
                    if (getWindowTitle(child) == title && getClassName(child) == AppCoreWindowClass) {
                        coreChild = child;
                        break;
                    }
                }
                if (!coreChild) {
                    // 对于正常UWP窗口，Core只在Frame最小化时脱离AppFrame，变成top-level
                    // 如果Core是顶层，且AppFrame不是最小化，那么就是非正常窗口，舍弃
                    // ！！有个例外，对于"便笺"不适用，会误判：便笺的Core的标题和Frame不同，不是"便笺"是"Title"，同时存在另一个"便签"Core (顶层)
                    if (!IsIconic(hwnd) || !FindWindowW(LPCWSTR(AppCoreWindowClass.utf16()), LPCWSTR(title.utf16()))) {
                        // 本来可以用于排除不可见的"设置" & "电影和电视" & "Realtek Audio Console"
                        // ！！但是fix `isWindowCloaked()`之后，已经可以被其正确过滤了...
                        qDebug() << "#ignore UWP:" << title << hwnd;
                        continue;
                    }
                }
            }*/

            list << hwnd;
        }
        return list;
    }

    /// list windows filtered by exePath
    QList<HWND> listValidWindows(const QString& exePath) {
        QList<HWND> windows;
        QHash<HWND, QString> pathMap; // 枚举时顺带解析路径，避免逐窗口二次查询
        const auto winList = listValidWindows(&pathMap);
        for (auto hwnd: winList) {
            if (pathMap.value(hwnd).compare(exePath, Qt::CaseInsensitive) == 0) // 用 == 就寄了，特别是taskbar
                windows << hwnd;
        }
        return windows;
    }

    /// Multi-windows version of `FindWindow`
    /// <br> Only for top-level windows
    QList<HWND> findTopWindows(const QString& className, const QString& title) {
        // EnumWindows 枚举不到 TaskListThumbnailWnd 很奇怪，明明是顶层窗口
        QList<HWND> windows;
        auto pClassName = className.isNull() ? nullptr : LPCWSTR(className.utf16());
        auto pTitle = title.isNull() ? nullptr : LPCWSTR(title.utf16());

        if (HWND hwnd = FindWindow(pClassName, pTitle)) {
            windows << hwnd;
            // 按照Z序往下
            // NULL 代表父窗口为桌面窗口
            while ((hwnd = FindWindowEx(nullptr, hwnd, pClassName, pTitle)))
                windows << hwnd;
        }

        return windows;
    }

    /// Get 256x256 icon
    // 不用Index，直接用SHGetFileInfo获取图标的话，最大只能32x32
    // 对于QFileIconProvider的优势是可以多线程
    // ref: https://github.com/stianhoiland/cmdtab/blob/746c41226cdd820c26eadf00eb86b45896dc1dcd/src/cmdtab.c#L333
    // ref: https://blog.csdn.net/ssss_sj/article/details/9786403
    // ExtractIconEx 最大返回32x32
    // IShellItemImageFactory::GetImage 获取的图像有锯齿（64x64），而256x256倒是好一点，但是若exe没有这么大的图标，缩放后还是会很小（中心）
    // SHGetFileInfo 获取的图标最大只能32x32, 但是可以通过Index + SHGetImageList获取更大的图标(Jumbo)，这就是QFileIconProvider的实现
    // 没办法，对于不包含大图标的exe，周围会被填充透明，导致真实图标很小（例如，[Follower]获取64x64的图标，但只有左上角有8x8图标，其余透明）
    // 更诡异的是，48x48的Icon，Follower是可以正常获取的，比64x64的实际Icon尺寸还要大，倒行逆施
    // 但是我无法得知真实图标大小，无法进行缩放，只能作罢
    QIcon getJumboIcon(const QString& filePath) {
        SHFILEINFOW sfi = {nullptr};
        // Get the icon index using SHGetFileInfo
        if (!SHGetFileInfo(filePath.toStdWString().c_str(), 0, &sfi, sizeof(SHFILEINFOW), SHGFI_SYSICONINDEX))
            return {}; // 失败时 iIndex 无效（0 会取到系统图标列表中的无关图标），交由上层兜底

        // 48x48 icons, use SHIL_EXTRALARGE
        // 256x256 icons (after Vista), use SHIL_JUMBO
        IImageList* imageList = nullptr; // 初始化：失败时避免 Release 野指针
        HRESULT hResult = SHGetImageList(SHIL_JUMBO, IID_IImageList, (void**) &imageList);

        QIcon icon;
        if (hResult == S_OK) {
            HICON hIcon;
            hResult = imageList->GetIcon(sfi.iIcon, ILD_TRANSPARENT, &hIcon);

            if (hResult == S_OK) {
                icon = QtWin::fromHICON(hIcon);
                DestroyIcon(hIcon); // GetIcon 返回的句柄需显式销毁；原代码误销毁了 sfi.hIcon（SHGFI_SYSICONINDEX 模式下该字段无效）
            }
        }
        if (imageList)
            imageList->Release(); // 失败时 imageList 为 nullptr，跳过
        return icon;
    }

    bool isBottomRightTransparent(const QIcon& icon, int extent = 32) {
        // 8 16 32 64貌似时间都差不多 怪
        QImage image = icon.pixmap(extent).toImage().convertToFormat(QImage::Format_ARGB32); // 强制转换为支持透明的格式

        int width = image.width();
        int height = image.height();

        // 遍历右下角 1/4 区域
        for (int y = height / 2; y < height; ++y) {
            for (int x = width / 2; x < width; ++x) {
                if (qAlpha(image.pixel(x, y)) != 0) // 检查 Alpha 通道是否为 0
                    return false;
            }
        }
        return true;
    }

    /// 通过窗口句柄获取UWP安装目录，如果该窗口不是UWP应用，则返回""
    QString getUwpInstallDirFromHwnd(HWND hwnd) {
        if (AppUtil::isAppFrameWindow(hwnd)) { // AppCore 用于获取exe路径
            if (auto core = AppUtil::getAppCoreWindow(hwnd))
                hwnd = core;
            // 取不到 Core 时保留 Frame 兜底（后续探测失败自然走非 UWP 分支）
        }
        // 仅通过`isAppFrameWindow(hwnd)`来判断UWP可能不够准确

        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (!pid) // 同上：失效句柄保护（否则可能命中无关进程的包目录）
            return {};
        HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!hProcess) {
            qWarning() << "OpenProcess failed" << GetLastError();
            return {};
        }

        WCHAR packageFullName[PACKAGE_FULL_NAME_MAX_LENGTH + 1] = {0};
        UINT32 length = _countof(packageFullName);
        if (auto result = GetPackageFullName(hProcess, &length, packageFullName); result != ERROR_SUCCESS) {
            if (result == ERROR_INSUFFICIENT_BUFFER)
                qWarning() << "Buffer too small for packageFullName";
            CloseHandle(hProcess);
            return {}; // not UWP, no packageFullName
        }
        CloseHandle(hProcess);

        // 原生 C API GetPackagePathByFullName：直接查询本地包目录，消除 WinRT PackageManager 跨进程 RPC
        UINT32 pathLength = 0;
        LONG rc = GetPackagePathByFullName(packageFullName, &pathLength, nullptr);
        if (rc == ERROR_INSUFFICIENT_BUFFER && pathLength > 0) {
            std::vector<wchar_t> pathBuffer(pathLength);
            rc = GetPackagePathByFullName(packageFullName, &pathLength, pathBuffer.data());
            if (rc == ERROR_SUCCESS) {
                return QString::fromWCharArray(pathBuffer.data());
            }
        }
        return {};
    }

    // ----------------- 后台图标预取（工作线程提取 QImage；GUI 线程转换为 QIcon） -----------------
    namespace {
        /// 预取共享状态：泄漏式单例（进程退出不析构）——即使退出握手超时、工作线程仍在运行，
        /// 也不会与静态析构竞争（wait 仅作兜底，不再作为唯一安全保证）
        struct PrefetchState {
            QMutex mutex;                      // 保护以下两个容器
            QHash<QString, QImage> imageCache; // 后台提取好的图标图像（GUI 转换后即移除，控制内存）
            QSet<QString> resolvedPaths;       // GUI 线程已得到最终图标的 path，后台不再提取
        };
        PrefetchState& prefetchState() {
            static auto* state = new PrefetchState;
            return *state;
        }
        std::atomic_bool g_prefetchBusy{false};         // 单飞：上一轮预取仍在运行时不重复启动
        std::atomic_bool g_prefetchShuttingDown{false}; // 退出握手：置位后不再启动新任务、工作循环尽快收尾

        /// 供后台线程使用：提取 Jumbo 图标为 QImage（全程不创建 QPixmap/QIcon，线程安全）
        QImage extractJumboIconImage(const QString& filePath) {
            SHFILEINFOW sfi = {nullptr};
            if (!SHGetFileInfo(filePath.toStdWString().c_str(), 0, &sfi, sizeof(SHFILEINFOW), SHGFI_SYSICONINDEX))
                return {}; // 失败时 iIndex 无效：跳过提取（避免把系统图标列表里的无关图标缓存下来）

            IImageList* imageList = nullptr;
            HRESULT hResult = SHGetImageList(SHIL_JUMBO, IID_IImageList, (void**) &imageList);

            QImage image;
            if (hResult == S_OK) {
                HICON hIcon;
                hResult = imageList->GetIcon(sfi.iIcon, ILD_TRANSPARENT, &hIcon);
                if (hResult == S_OK) {
                    image = QImage::fromHICON(hIcon);
                    DestroyIcon(hIcon);
                }
            }
            if (imageList)
                imageList->Release();
            return image;
        }

        /// 后台任务体：枚举当前所有窗口进程，提前提取尚未缓存的图标
        void prefetchIconsWorker() {
            // 工作线程单独初始化 COM（SHGetImageList 依赖；主线程已初始化 STA，此处安全再入）
            const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            QElapsedTimer timer;
            timer.start();
            int count = 0;
            QSet<QString> seen;
            QHash<HWND, QString> pathMap; // 枚举时已解析各窗口进程路径
            for (auto hwnd: listValidWindows(&pathMap)) {
                if (g_prefetchShuttingDown.load())
                    break; // 退出握手：尽快结束，避免与命名空间静态容器的析构并发
                const auto path = pathMap.value(hwnd);
                if (path.isEmpty() || seen.contains(path)) continue;
                seen.insert(path);
                {
                    QMutexLocker locker(&prefetchState().mutex);
                    if (prefetchState().resolvedPaths.contains(path) || prefetchState().imageCache.contains(path))
                        continue; // 已有最终结果或已被预取
                }
                auto image = extractJumboIconImage(path);
                if (image.isNull()) continue;
                {
                    QMutexLocker locker(&prefetchState().mutex);
                    if (!prefetchState().resolvedPaths.contains(path)) // 期间 GUI 可能已抢先给出最终结果
                        prefetchState().imageCache.insert(path, image);
                }
                count++;
            }
            if (count > 0)
                qDebug() << "Icon prefetch:" << count << "icons in" << timer.elapsed() << "ms";
            if (SUCCEEDED(hr))
                CoUninitialize();
        }
    } // anonymous namespace

    /// 从预取缓存取出图像（取出即删除；GUI 线程调用）
    QImage takePrefetchedIconImage(const QString& path) {
        QMutexLocker locker(&prefetchState().mutex);
        return prefetchState().imageCache.take(path);
    }

    /// 标记 path 已由 GUI 线程得到最终图标
    void markIconResolved(const QString& path) {
        QMutexLocker locker(&prefetchState().mutex);
        prefetchState().resolvedPaths.insert(path);
        prefetchState().imageCache.remove(path); // 最终图标已产出：预取图像不再需要（UWP 分支不消费预取图像，避免其永久驻留）
    }

    /// 启动后台图标预取（GUI 线程调用一次）：启动后 10s 首跑，此后每 60s 一次
    void startIconPrefetch() {
        static bool started = false;
        if (started)
            return;
        started = true;
        static QThread* currentThread = nullptr; // 仅 GUI 线程读写
        auto runOnce = [] {
            if (g_prefetchShuttingDown.load())
                return; // 已进入退出阶段：不再启动新任务（避免静态缓存析构与后台写并发）
            bool expected = false;
            if (!g_prefetchBusy.compare_exchange_strong(expected, true))
                return; // 上一轮仍在运行
            auto* thread = QThread::create([] {
                prefetchIconsWorker();
            });
            if (!thread) { // 理论不可达：防御性恢复单飞标志，避免永久沉寂
                g_prefetchBusy.store(false);
                qWarning() << "QThread::create failed";
                return;
            }
            // 单飞标志复位挂在 finished 上（而非工作体末尾）：任何结束路径都会复位
            QObject::connect(thread, &QThread::finished, thread, [thread] {
                g_prefetchBusy.store(false);
                if (currentThread == thread)
                    currentThread = nullptr;
            });
            QObject::connect(thread, &QThread::finished, thread, &QThread::deleteLater);
            currentThread = thread;
            thread->start();
        };
        static QTimer timer;
        QObject::connect(&timer, &QTimer::timeout, runOnce);
        // 退出握手：等待在途预取结束，避免工作线程与命名空间静态容器的析构并发
        QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, QCoreApplication::instance(), [] {
            g_prefetchShuttingDown.store(true);
            if (currentThread)
                currentThread->wait(3000);
        });
        timer.start(60 * 1000);
        QTimer::singleShot(10 * 1000, runOnce);
        qDebug() << "Icon prefetch scheduled (first in 10s, then every 60s)";
    }

    /// Cached Icon, including UWP<br>
    /// `hwnd` is for getting UWP package full name<br>
    /// 如果想要直接通过exe path获取icon，就只能通过`FindPackagesForUser`枚举不太优雅<br>
    /// 让`hwnd`成为唯一参数也可以，就是要重新获取一次 path from hwnd，效率较低
    QIcon getCachedIcon(const QString& path, HWND hwnd) {
        // 受控容量的图标缓存（LRU，≤128 条 ≈32MB 上限）：防病态增长；被淘汰后重载成本仅为一次提取
        static QCache<QString, QIcon> IconCache(128);
        if (const auto* cached = IconCache.object(path); cached && !cached->isNull())
            return *cached;

        QElapsedTimer t;
        t.start();
        QIcon icon;
        bool hasIcon = false;

        // 1.不太好通过exe是否包含图标判断UWP，因为SystemSettings.exe居然包含图标！
        // 2.AppxManifest.xml 和 exe不一定在同目录，如："MSI Center" "Notepad"，通过`FindPackagesForUser`枚举不太优雅
        // 3.后来发现可以通过pid获取packageFullName，进而获取Package对象，得到安装目录
        if (auto uwpDir = getUwpInstallDirFromHwnd(hwnd); !uwpDir.isEmpty()) { // UWP (MS Store App)
            qDebug() << "Detect UWP" << path;
            icon = AppUtil::getAppIcon(uwpDir + "\\fake.exe");
            hasIcon = !icon.isNull();
            if (!hasIcon) // UWP 图标缺失：回退 win32 图标（原先直接留空，且因被标记“已解决”而永久不再尝试）
                qWarning() << "#UWP icon unavailable, fallback to win32 icon:" << path;
        }
        if (!hasIcon) { // win32 desktop app（或 UWP 图标缺失的回退）
            if (auto img = takePrefetchedIconImage(path); !img.isNull()) { // 后台预取命中：直接转换，零等待
                icon = QIcon(QPixmap::fromImage(img));
            } else {
                icon = getJumboIcon(path);
            }
            if (isBottomRightTransparent(icon)) {
                // 对于不包含大图标的exe，例如[Follower]获取64x64的图标，但只有左上角有8x8图标，其余透明）
                // 通过检测右下角1/4区域来判定这种小图标情况，改为获取小号size图标，则会正常（如48x48）（也许需要向下遍历，但是一般情况下够用了）
                qDebug() << "-- BottomRight is transparent, fallback to 48x48" << path;
                icon = QFileIconProvider().icon(QFileInfo(path)).pixmap(48);
            }
        }
        IconCache.insert(path, new QIcon(icon));
        if (!icon.isNull())
            markIconResolved(path); // 已得到最终图标，通知后台预取跳过该 path
        else
            qWarning() << "#Icon unavailable, will retry on next lookup:" << path; // 不标记已解决：预取/后续查询仍可恢复
        qDebug() << "Icon not found in cache, loaded in" << t.elapsed() << "ms" << path;
        return icon;
    }

    /// 获取窗口的关联图标，例如任务栏图标（旧版QQ会设置当前好友头像），或资源管理器当前文件夹图标（但是任务栏不会变化）
    /// <br> Normally 32x32, & not support UWP（UWP 取不到时调用方回退应用图标）
    QPixmap getWindowIcon(HWND hwnd) {
        // 用 SendMessageTimeout 防目标窗口挂起时卡住调用方（每次弹窗将逐窗口调用）：ABORTIFHUNG + 20ms 超时（原 100ms 过长，防多个无响应窗口累积阻塞界面）
        DWORD_PTR result = 0;
        SendMessageTimeoutW(hwnd, WM_GETICON, ICON_BIG, 0, SMTO_ABORTIFHUNG, 20, &result);
        auto hIcon = reinterpret_cast<HICON>(result);
        if (!hIcon) // 这种方式能获取更多图标，例如当窗口没有使用SETICON时
            hIcon = reinterpret_cast<HICON>(GetClassLongPtr(hwnd, GCLP_HICON));
        if (!hIcon) return {}; // 空句柄保护
        return QtWin::fromHICON(hIcon);
    }

    /// 设置窗口圆角 原来这么方便嘛！ 为什么Qt搜不到！
    // https://github.com/stianhoiland/cmdtab/blob/746c41226cdd820c26eadf00eb86b45896dc1dcd/src/cmdtab.c#L1275
    // https://github.com/DinoChan/WindowChromeApplyRoundedCorners
    bool setWindowRoundCorner(HWND hwnd, DWM_WINDOW_CORNER_PREFERENCE pvAttribute) {
        HRESULT hr = DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &pvAttribute, sizeof(pvAttribute));
        if (FAILED(hr)) {
            qWarning() << "Failed to set rounded corners for window:" << hr;
            return false;
        }
        return true;
    }

    /// Convenience function of `GetAsyncKeyState`
    bool isKeyPressed(int vkey) {
        return GetAsyncKeyState(vkey) & 0x8000;
    }

    /// Overlay icon
    QIcon overlayIcon(const QPixmap& icon, const QPixmap& overlay, const QRect& overlayRect) {
        QPixmap bg = icon;
        QPainter painter(&bg);
        painter.drawPixmap(overlayRect, overlay);
        painter.end();
        return bg;
    }

    /// 超椭圆（squircle）路径：连续曲率圆角，macOS 风格方圆角（用于选中底绘制）
    QPainterPath squirclePath(const QRectF& rect, qreal exponent) {
        // 归一化缓存：以 (width, height, exponent) 为键缓存原点路径，再平移到 rect.topLeft()，
        // 不同图标位置（x=0,80,160...）100% 命中同一模板路径，彻底消除重复三角函数与幂运算
        struct CacheEntry {
            qreal width = 0;
            qreal height = 0;
            qreal exponent = 0;
            QPainterPath path;
        };
        static CacheEntry cache[8];
        static int nextSlot = 0;
        const qreal w = rect.width(), h = rect.height();
        for (const auto& entry: cache) {
            if (entry.exponent == exponent && qFuzzyCompare(entry.width, w) && qFuzzyCompare(entry.height, h) && !entry.path.isEmpty())
                return entry.path.translated(rect.topLeft());
        }

        constexpr qreal kPi = 3.14159265358979323846;
        constexpr int stepsPerQuadrant = 20;
        QPainterPath path;
        const qreal cx = w / 2.0, cy = h / 2.0;
        const qreal a = cx, b = cy;
        const int total = stepsPerQuadrant * 4;
        for (int i = 0; i <= total; ++i) {
            const qreal t = 2.0 * kPi * i / total;
            const qreal ct = std::cos(t), st = std::sin(t);
            const QPointF p(cx + a * std::copysign(std::pow(std::fabs(ct), 2.0 / exponent), ct),
                            cy + b * std::copysign(std::pow(std::fabs(st), 2.0 / exponent), st));
            if (i == 0) path.moveTo(p);
            else path.lineTo(p);
        }
        path.closeSubpath();

        auto& slot = cache[nextSlot];
        nextSlot = (nextSlot + 1) % 8;
        slot.width = w;
        slot.height = h;
        slot.exponent = exponent;
        slot.path = path;
        return path.translated(rect.topLeft());
    }

    /// macOS 26 连续曲率圆角矩形（CALayerCornerCurve.continuous 等效超椭圆贝塞尔平滑过渡）
    QPainterPath continuousRoundedRectPath(const QRectF& rect, qreal radius) {
        const qreal w = rect.width(), h = rect.height();
        if (w <= 0.0 || h <= 0.0) return {};
        const qreal halfMin = qMin(w, h) * 0.5;
        const qreal r = qBound(0.0, radius, halfMin);
        if (r <= 0.0) {
            QPainterPath p;
            p.addRect(rect);
            return p;
        }

        struct CacheEntry {
            qreal width = 0;
            qreal height = 0;
            qreal radius = 0;
            QPainterPath path;
        };
        static CacheEntry cache[8];
        static int nextSlot = 0;
        for (const auto& entry: cache) {
            if (qFuzzyCompare(entry.radius, r) && qFuzzyCompare(entry.width, w) && qFuzzyCompare(entry.height, h) && !entry.path.isEmpty())
                return entry.path.translated(rect.topLeft());
        }

        // Apple continuous corner: 沿直边延展 1.20r 以柔和爬升曲率，0.32e 处放置控制点使 45° 对角净空与圆角 r 严格等距（保同心度）
        const qreal e = qMin(r * 1.20, halfMin);
        const qreal k = e * 0.32;

        QPainterPath path;
        path.moveTo(e, 0.0);
        path.lineTo(w - e, 0.0);
        path.cubicTo(w - k, 0.0, w, k, w, e);
        path.lineTo(w, h - e);
        path.cubicTo(w, h - k, w - k, h, w - e, h);
        path.lineTo(e, h);
        path.cubicTo(k, h, 0.0, h - k, 0.0, h - e);
        path.lineTo(0.0, e);
        path.cubicTo(0.0, k, k, 0.0, e, 0.0);
        path.closeSubpath();

        auto& slot = cache[nextSlot];
        nextSlot = (nextSlot + 1) % 8;
        slot.width = w;
        slot.height = h;
        slot.radius = r;
        slot.path = path;
        return path.translated(rect.topLeft());
    }

    bool isSystemTransparencyEnabled() {
        DWORD val = 1;
        DWORD size = sizeof(val);
        const LONG rc = RegGetValueW(
            HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            L"EnableTransparency",
            RRF_RT_REG_DWORD,
            nullptr,
            &val,
            &size
        );
        return (rc != ERROR_SUCCESS) || (val != 0);
    }

    bool isSystemReduceMotionEnabled() {
        BOOL animEnabled = TRUE;
        if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animEnabled, 0)) {
            return animEnabled == FALSE;
        }
        return false;
    }

    bool isFullscreenExclusiveActive() {
        QUERY_USER_NOTIFICATION_STATE state = QUNS_ACCEPTS_NOTIFICATIONS;
        if (SUCCEEDED(SHQueryUserNotificationState(&state))) {
            return state == QUNS_RUNNING_D3D_FULL_SCREEN;
        }
        return false;
    }

    /// Input: 需要物理坐标，不要用`QCursor::pos`（逻辑坐标），特别是开启了DPI缩放的情况下
    HWND topWindowFromPoint(const POINT& pos) {
        HWND hwnd = WindowFromPoint(pos);
        return GetAncestor(hwnd, GA_ROOT);
    }

    /// Get physical cursor position
    POINT getCursorPos() {
        POINT pos;
        GetCursorPos(&pos);
        return pos;
    }

    /// Get "TaskListThumbnailWnd" of current(cursor) monitor(screen)
    HWND getCurrentTaskListThumbnailWnd() {
        const QList<HWND> thumbs = findTopWindows("TaskListThumbnailWnd");
        POINT cursorPos = getCursorPos();
        const auto cursorMonitor = MonitorFromPoint(cursorPos, MONITOR_DEFAULTTONEAREST);
        for (HWND hwnd: thumbs) {
            if (auto monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONULL); monitor == cursorMonitor)
                return hwnd;
        }
        return nullptr;
    }

bool isTaskbarWindow(HWND hwnd) {
        // 栈缓冲零分配：本函数在 WH_MOUSE_LL 回调与 50ms 轮询里高频调用（回调内不做任何堆分配）
        wchar_t className[64];
        if (!GetClassNameW(hwnd, className, 64))
            return false;
        return wcscmp(className, L"Shell_TrayWnd") == 0 || wcscmp(className, L"Shell_SecondaryTrayWnd") == 0; // 副屏
    }

    // ----------------- 双击屏蔽（单击即切换后，吞掉双击的第二下） -----------------
    // 复用 TaskbarWheelHooker 的单例 WH_MOUSE_LL 钩子，消除每次弹窗频繁 Set/UnhookWindowsHookEx 的内核抖动
    // 无锁内存序保证：GUI 线程写坐标/期限后 release 发布 generation+armed；钩子线程 acquire 读取并独享 pendingRelease
    namespace {
        struct ClickShield {
            std::atomic_bool armed{false};
            std::atomic<LONG> posX{0};
            std::atomic<LONG> posY{0};
            std::atomic<ULONGLONG> untilMs{0};
            std::atomic<uint32_t> generation{0};
            // 仅钩子线程读写：按 generation 隔离，避免跨线程数据竞争
            uint32_t hookSeenGen = 0;
            bool pendingRelease = false;
        } g_clickShield;
    } // anonymous namespace

    bool processClickShield(WPARAM wParam, LPARAM lParam) {
        if (!g_clickShield.armed.load(std::memory_order_acquire))
            return false;

        const uint32_t gen = g_clickShield.generation.load(std::memory_order_acquire);
        if (g_clickShield.hookSeenGen != gen) {
            g_clickShield.hookSeenGen = gen;
            g_clickShield.pendingRelease = false;
        }

        const ULONGLONG until = g_clickShield.untilMs.load(std::memory_order_relaxed);
        if (GetTickCount64() > until) {
            g_clickShield.armed.store(false, std::memory_order_release);
            g_clickShield.pendingRelease = false;
            return false;
        }

        if (wParam == WM_LBUTTONDOWN) {
            auto* d = reinterpret_cast<MSLLHOOKSTRUCT*>(lParam);
            const int tolX = qMax(6, GetSystemMetrics(SM_CXDOUBLECLK) / 2);
            const int tolY = qMax(6, GetSystemMetrics(SM_CYDOUBLECLK) / 2);
            const LONG targetX = g_clickShield.posX.load(std::memory_order_relaxed);
            const LONG targetY = g_clickShield.posY.load(std::memory_order_relaxed);
            if (qAbs(d->pt.x - targetX) <= tolX && qAbs(d->pt.y - targetY) <= tolY) {
                g_clickShield.pendingRelease = true;
                return true; // 吞掉双击的第二下
            }
            g_clickShield.armed.store(false, std::memory_order_release);
        } else if (wParam == WM_LBUTTONUP && g_clickShield.pendingRelease) {
            g_clickShield.pendingRelease = false;
            g_clickShield.armed.store(false, std::memory_order_release);
            return true; // 连带吞掉对应的释放
        } else if (wParam == WM_RBUTTONDOWN || wParam == WM_MBUTTONDOWN || wParam == WM_XBUTTONDOWN) {
            g_clickShield.pendingRelease = false;
            g_clickShield.armed.store(false, std::memory_order_release);
        }
        return false;
    }

    void armClickShield(int msecs) {
        POINT pos{};
        GetCursorPos(&pos);
        g_clickShield.armed.store(false, std::memory_order_release);
        g_clickShield.posX.store(pos.x, std::memory_order_relaxed);
        g_clickShield.posY.store(pos.y, std::memory_order_relaxed);
        g_clickShield.untilMs.store(GetTickCount64() + static_cast<ULONGLONG>(qMax(0, msecs)), std::memory_order_relaxed);
        g_clickShield.generation.fetch_add(1, std::memory_order_release);
        g_clickShield.armed.store(true, std::memory_order_release);
    }

    void disarmClickShield() {
        g_clickShield.armed.store(false, std::memory_order_release);
        g_clickShield.generation.fetch_add(1, std::memory_order_release);
    }
    void nudgeWindowRendering(HWND hwnd) {
        if (!hwnd || !IsWindow(hwnd) || IsIconic(hwnd)) return;
        // 投递轻量 WM_NULL 唤醒目标窗口消息队列（若处于 GetMessage 挂起态）。
        // 绝不可调用 RedrawWindow(RDW_INTERNALPAINT)，否则会强制下发 GDI WM_PAINT 重绘，
        // 导致网页 DOM 的底层白色背景冲刷破坏 Chromium/DirectComposition 硬件视频交换链，造成 YouTube 播放区白屏。
        PostMessageW(hwnd, WM_NULL, 0, 0);

        // 定向唤醒 Chromium 内部的 DirectComposition/D3D 渲染子视口（如 Intermediate D3D Window），促使交换链提交新帧。
        // 上限定为 32 个子窗口，防止复杂 Win32 应用或 IDE 拥有成千上万个子控件时同步递归阻塞界面。
        struct NudgeContext {
            int count = 0;
            int maxChildren = 32;
        } ctx;

        EnumChildWindows(hwnd, [](HWND child, LPARAM lParam) -> BOOL {
            auto* pCtx = reinterpret_cast<NudgeContext*>(lParam);
            if (++pCtx->count > pCtx->maxChildren)
                return FALSE; // 达到扫描上限立即截断

            wchar_t className[64] = {};
            if (GetClassNameW(child, className, 64) > 0) {
                if (wcscmp(className, L"Intermediate D3D Window") == 0) {
                    PostMessageW(child, WM_NULL, 0, 0);
                }
            }
            return TRUE;
        }, reinterpret_cast<LPARAM>(&ctx));
    }

    RECT computeThumbnailSourceRect(HWND targetHwnd, const SIZE& srcSize) {
        RECT fallback{0, 0, srcSize.cx, srcSize.cy};
        if (!targetHwnd || !IsWindow(targetHwnd) || IsIconic(targetHwnd) || srcSize.cx <= 0 || srcSize.cy <= 0)
            return fallback;

        RECT winRect{};
        RECT extRect{};
        if (!GetWindowRect(targetHwnd, &winRect))
            return fallback;
        if (FAILED(DwmGetWindowAttribute(targetHwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &extRect, sizeof(extRect))))
            return fallback;

        const LONG winW = winRect.right - winRect.left;
        const LONG winH = winRect.bottom - winRect.top;
        // DWM 源尺寸需与窗口外框一致（差值 <= 2px），否则说明 DWM 处于缩放态或特殊表示态，保守回退
        if (qAbs(winW - srcSize.cx) > 2 || qAbs(winH - srcSize.cy) > 2)
            return fallback;

        const LONG trimL = qBound<LONG>(0L, extRect.left - winRect.left, 32L);
        const LONG trimT = qBound<LONG>(0L, extRect.top - winRect.top, 32L);
        const LONG trimR = qBound<LONG>(0L, winRect.right - extRect.right, 32L);
        const LONG trimB = qBound<LONG>(0L, winRect.bottom - extRect.bottom, 32L);

        RECT trimmed{trimL, trimT, srcSize.cx - trimR, srcSize.cy - trimB};
        if (trimmed.right - trimmed.left <= 32 || trimmed.bottom - trimmed.top <= 32)
            return fallback;
        return trimmed;
    }

    QString getWindowAumid(HWND hwnd) {
        if (!hwnd || !IsWindow(hwnd))
            return {};

        IPropertyStore* pStore = nullptr;
        if (SUCCEEDED(SHGetPropertyStoreForWindow(hwnd, IID_PPV_ARGS(&pStore))) && pStore) {
            PROPVARIANT pv;
            PropVariantInit(&pv);
            QString result;
            if (SUCCEEDED(pStore->GetValue(PKEY_AppUserModel_ID, &pv))) {
                if (pv.vt == VT_LPWSTR && pv.pwszVal && pv.pwszVal[0] != L'\0') {
                    result = QString::fromWCharArray(pv.pwszVal);
                }
                PropVariantClear(&pv);
            }
            pStore->Release();
            if (!result.isEmpty())
                return result;
        }

        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid == 0)
            return {};

        HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!hProc)
            return {};

        QString pkgAumid;
        UINT32 len = 0;
        LONG rc = GetApplicationUserModelId(hProc, &len, nullptr);
        if (rc == ERROR_INSUFFICIENT_BUFFER && len > 0 && len < 512) {
            std::wstring buf(len, L'\0');
            if (GetApplicationUserModelId(hProc, &len, buf.data()) == ERROR_SUCCESS) {
                pkgAumid = QString::fromWCharArray(buf.c_str());
            }
        }
        CloseHandle(hProc);
        return pkgAumid;
    }

    quint64 getWindowCreationTimestamp(HWND hwnd) {
        if (!hwnd || !IsWindow(hwnd))
            return 0;

        auto fileTimeToU64 = [](const FILETIME& ft) -> quint64 {
            return (static_cast<quint64>(ft.dwHighDateTime) << 32) | static_cast<quint64>(ft.dwLowDateTime);
        };

        DWORD pid = 0;
        const DWORD tid = GetWindowThreadProcessId(hwnd, &pid);

        quint64 threadTs = 0;
        if (tid != 0) {
            if (HANDLE hThread = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, tid)) {
                FILETIME create{}, exit{}, kernel{}, user{};
                if (GetThreadTimes(hThread, &create, &exit, &kernel, &user)) {
                    threadTs = fileTimeToU64(create);
                }
                CloseHandle(hThread);
            }
        }
        if (threadTs > 0)
            return threadTs;

        quint64 procTs = 0;
        if (pid != 0) {
            if (HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
                FILETIME create{}, exit{}, kernel{}, user{};
                if (GetProcessTimes(hProc, &create, &exit, &kernel, &user)) {
                    procTs = fileTimeToU64(create);
                }
                CloseHandle(hProc);
            }
        }
        return procTs;
    }

    namespace {
        struct TaskbarOrderCacheState {
            QMutex mutex;
            QList<CoreLogic::TaskbarOrderEntry> entries;
        };

        TaskbarOrderCacheState& taskbarOrderState() {
            static TaskbarOrderCacheState s;
            return s;
        }

        std::atomic<bool> g_taskbarOrderBusy{false};
        std::atomic<bool> g_taskbarOrderShuttingDown{false};
        QThread* g_taskbarOrderThread = nullptr; // 仅 GUI 线程读写
        QElapsedTimer g_taskbarOrderThrottle;    // 仅 GUI 线程读写

        void refreshTaskbarOrderWorker() {
            if (g_taskbarOrderShuttingDown.load())
                return;

            const HRESULT hrCo = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            IUIAutomation* pUia = nullptr;
            HRESULT hr = CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER,
                                          IID_IUIAutomation, reinterpret_cast<void**>(&pUia));
            if (FAILED(hr) || !pUia) {
                if (SUCCEEDED(hrCo)) CoUninitialize();
                return;
            }

            QList<HWND> trayHwnds;
            if (HWND hPrimary = FindWindowW(L"Shell_TrayWnd", nullptr)) {
                trayHwnds.append(hPrimary);
            }
            HWND hSec = nullptr;
            while ((hSec = FindWindowExW(nullptr, hSec, L"Shell_SecondaryTrayWnd", nullptr)) != nullptr) {
                if (trayHwnds.size() >= 8)
                    break;
                if (IsWindowVisible(hSec))
                    trayHwnds.append(hSec);
            }
            if (trayHwnds.isEmpty() || g_taskbarOrderShuttingDown.load()) {
                pUia->Release();
                if (SUCCEEDED(hrCo)) CoUninitialize();
                return;
            }

            struct RawBtn {
                int pos = 0;
                QString appId;
                QString exeName;
                QString label;
            };
            QList<RawBtn> allButtons;
            QSet<QString> seenKeys;

            VARIANT varType;
            VariantInit(&varType);
            varType.vt = VT_I4;
            varType.lVal = UIA_ButtonControlTypeId;

            IUIAutomationCondition* pCond = nullptr;
            if (SUCCEEDED(pUia->CreatePropertyCondition(UIA_ControlTypePropertyId, varType, &pCond)) && pCond) {
                for (HWND hTray : trayHwnds) {
                    if (g_taskbarOrderShuttingDown.load())
                        break;
                    RECT trayRc{};
                    GetWindowRect(hTray, &trayRc);
                    const bool vertical = (trayRc.bottom - trayRc.top) > (trayRc.right - trayRc.left);

                    IUIAutomationElement* pRoot = nullptr;
                    if (FAILED(pUia->ElementFromHandle(hTray, &pRoot)) || !pRoot)
                        continue;

                    IUIAutomationElementArray* pArr = nullptr;
                    if (SUCCEEDED(pRoot->FindAll(TreeScope_Descendants, pCond, &pArr)) && pArr) {
                        QList<RawBtn> trayButtons;
                        int length = 0;
                        pArr->get_Length(&length);
                        trayButtons.reserve(qMin(length, 64));

                        for (int i = 0; i < length; ++i) {
                            if (g_taskbarOrderShuttingDown.load())
                                break;
                            IUIAutomationElement* pEl = nullptr;
                            if (FAILED(pArr->GetElement(i, &pEl)) || !pEl)
                                continue;

                            BSTR bAutoId = nullptr;
                            QString autoId;
                            if (SUCCEEDED(pEl->get_CurrentAutomationId(&bAutoId)) && bAutoId) {
                                autoId = QString::fromWCharArray(bAutoId, static_cast<int>(SysStringLen(bAutoId)));
                                SysFreeString(bAutoId);
                            }

                            if (autoId.startsWith(QStringLiteral("Appid:"), Qt::CaseInsensitive)) {
                                RECT rc{};
                                if (SUCCEEDED(pEl->get_CurrentBoundingRectangle(&rc)) &&
                                    (rc.right - rc.left) > 4 && (rc.bottom - rc.top) > 4) {
                                    QString label;
                                    BSTR bName = nullptr;
                                    if (SUCCEEDED(pEl->get_CurrentName(&bName)) && bName) {
                                        label = QString::fromWCharArray(bName, static_cast<int>(SysStringLen(bName)));
                                        SysFreeString(bName);
                                    }
                                    const QString normId = CoreLogic::normalizeTaskbarAppId(autoId);
                                    trayButtons.append(RawBtn{
                                        vertical ? static_cast<int>(rc.top) : static_cast<int>(rc.left),
                                        normId,
                                        CoreLogic::extractExeNameFromAppId(normId),
                                        label.trimmed().toLower()
                                    });
                                }
                            }
                            pEl->Release();
                        }

                        std::sort(trayButtons.begin(), trayButtons.end(), [](const RawBtn& a, const RawBtn& b) {
                            return a.pos < b.pos;
                        });
                        for (auto& rb : trayButtons) {
                            const QString dedupKey = rb.appId + QLatin1Char('\n') + rb.label;
                            if (!seenKeys.contains(dedupKey)) {
                                seenKeys.insert(dedupKey);
                                allButtons.append(std::move(rb));
                            }
                        }
                        pArr->Release();
                    }
                    pRoot->Release();
                }
                pCond->Release();
            }

            if (!allButtons.isEmpty() && !g_taskbarOrderShuttingDown.load()) {
                QList<CoreLogic::TaskbarOrderEntry> next;
                next.reserve(allButtons.size());
                for (int i = 0; i < allButtons.size(); ++i) {
                    const auto& rb = allButtons.at(i);
                    next.append(CoreLogic::TaskbarOrderEntry{rb.appId, rb.exeName, rb.label, i});
                }
                QMutexLocker locker(&taskbarOrderState().mutex);
                taskbarOrderState().entries = std::move(next);
            }

            pUia->Release();
            if (SUCCEEDED(hrCo)) CoUninitialize();
        }

        void triggerTaskbarOrderWorker() {
            if (g_taskbarOrderShuttingDown.load())
                return;
            bool expected = false;
            if (!g_taskbarOrderBusy.compare_exchange_strong(expected, true))
                return;
            auto* thread = QThread::create([] {
                refreshTaskbarOrderWorker();
            });
            if (!thread) {
                g_taskbarOrderBusy.store(false);
                return;
            }
            QObject::connect(thread, &QThread::finished, thread, [thread] {
                g_taskbarOrderBusy.store(false);
                if (g_taskbarOrderThread == thread)
                    g_taskbarOrderThread = nullptr;
            });
            QObject::connect(thread, &QThread::finished, thread, &QThread::deleteLater);
            g_taskbarOrderThread = thread;
            thread->start();
        }
    } // anonymous namespace

    void startTaskbarOrderRefresh() {
        static bool started = false;
        if (started)
            return;
        started = true;
        g_taskbarOrderThrottle.start();

        static QTimer timer;
        QObject::connect(&timer, &QTimer::timeout, [] {
            triggerTaskbarOrderWorker();
        });
        QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, QCoreApplication::instance(), [] {
            g_taskbarOrderShuttingDown.store(true);
            if (g_taskbarOrderThread)
                g_taskbarOrderThread->wait(2000);
        });
        timer.start(15 * 1000);
        QTimer::singleShot(400, [] {
            triggerTaskbarOrderWorker();
        });
    }

    void requestTaskbarOrderRefreshAsync() {
        if (g_taskbarOrderShuttingDown.load())
            return;
        if (!g_taskbarOrderThrottle.isValid() || g_taskbarOrderThrottle.elapsed() >= 1500) {
            g_taskbarOrderThrottle.restart();
            triggerTaskbarOrderWorker();
        }
    }

    QList<CoreLogic::TaskbarOrderEntry> getCachedTaskbarOrder() {
        QMutexLocker locker(&taskbarOrderState().mutex);
        return taskbarOrderState().entries;
    }

    QColor getAppAccentColor(const QString& key, const QIcon& icon) {
        static QCache<QString, QColor> s_cache(128);
        if (!key.isEmpty()) {
            if (const auto* cached = s_cache.object(key))
                return *cached;
        }
        if (icon.isNull())
            return {};

        const QImage img = icon.pixmap(24, 24).toImage().convertToFormat(QImage::Format_ARGB32);
        if (img.isNull())
            return {};

        constexpr int kBuckets = 12;
        double weights[kBuckets] = {};
        double sumR[kBuckets] = {};
        double sumG[kBuckets] = {};
        double sumB[kBuckets] = {};

        for (int y = 0; y < img.height(); ++y) {
            const QRgb* line = reinterpret_cast<const QRgb*>(img.constScanLine(y));
            for (int x = 0; x < img.width(); ++x) {
                const QColor c = QColor::fromRgba(line[x]);
                const int a = c.alpha();
                if (a < 90)
                    continue;
                int h = 0, s = 0, v = 0;
                c.getHsv(&h, &s, &v);
                if (h < 0 || s < 48 || v < 42)
                    continue;
                if (v > 238 && s < 40)
                    continue;
                const double w = (a / 255.0) * (s / 255.0) * (0.4 + 0.6 * v / 255.0);
                const int b = (h / 30) % kBuckets;
                weights[b] += w;
                sumR[b] += c.red() * w;
                sumG[b] += c.green() * w;
                sumB[b] += c.blue() * w;
            }
        }

        int best = 0;
        for (int i = 1; i < kBuckets; ++i) {
            if (weights[i] > weights[best])
                best = i;
        }

        QColor accent;
        if (weights[best] >= 2.5) {
            const double inv = 1.0 / weights[best];
            const QColor avg(
                qBound(0, qRound(sumR[best] * inv), 255),
                qBound(0, qRound(sumG[best] * inv), 255),
                qBound(0, qRound(sumB[best] * inv), 255)
            );
            int h = 0, s = 0, v = 0;
            avg.getHsv(&h, &s, &v);
            if (h >= 0) {
                s = qBound(135, s, 215);
                v = qBound(175, v, 238);
                accent = QColor::fromHsv(h, s, v);
            }
        }

        if (!key.isEmpty())
            s_cache.insert(key, new QColor(accent));
        return accent;
    }
} // Util
