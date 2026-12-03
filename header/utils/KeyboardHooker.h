#ifndef WIN_SWITCHER_KEYBOARDHOOKER_H
#define WIN_SWITCHER_KEYBOARDHOOKER_H

#include <Windows.h>
#include <QWidget>
#include <QPointer>
#include <atomic>
#include <thread>

class KeyboardHooker {
public:
    explicit KeyboardHooker(QWidget* _receiver);
    KeyboardHooker(const KeyboardHooker&) = delete;
    KeyboardHooker& operator=(const KeyboardHooker&) = delete;
    ~KeyboardHooker(); // RAII

    static bool isInstalled() { return s_installed.load(std::memory_order_acquire); }

    inline static QPointer<QWidget> receiver = nullptr; // QPointer：Widget 若被销毁会自动置空，回调不会悬垂访问
    inline static std::atomic<HWND> s_receiverHwnd{nullptr};
    inline static std::atomic<ULONGLONG> s_showRequestedAt{0};
    inline static std::atomic_bool s_installed{false};
    inline static std::atomic_bool s_altGroupActive{false};

private:
    std::thread m_thread;
    std::atomic<DWORD> m_threadId{0};
};

#endif //WIN_SWITCHER_KEYBOARDHOOKER_H
