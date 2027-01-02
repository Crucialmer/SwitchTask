#include <QCoreApplication>
#include <QDebug>
#include <QString>
#include <QVersionNumber>
#include <cstdlib>
#include "utils/CoreLogic.h"

namespace {
int g_failures = 0;

void check(bool condition, const char* expr, int line) {
    if (!condition) {
        qCritical().nospace() << "[FAIL] line " << line << ": " << expr;
        ++g_failures;
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

void testTaskbarWindowCount() {
    CHECK(CoreLogic::parseTaskbarWindowCount(u"1 个运行窗口") == 1);
    CHECK(CoreLogic::parseTaskbarWindowCount(u"12 running windows") == 12);
    CHECK(CoreLogic::parseTaskbarWindowCount(u"   3 windows") == 3);
    CHECK(CoreLogic::parseTaskbarWindowCount(u"0") == 0);
    CHECK(CoreLogic::parseTaskbarWindowCount(u"no windows") == 0);
    CHECK(CoreLogic::parseTaskbarWindowCount(u"") == 0);
    CHECK(CoreLogic::parseTaskbarWindowCount(u"-2 windows") == 0);
}

void testNormalizeVersion() {
    const auto v390 = CoreLogic::normalizeVersionString(QStringLiteral("v3.9.0"));
    const auto v39 = CoreLogic::normalizeVersionString(QStringLiteral("3.9"));
    CHECK(!v390.isNull());
    CHECK(v390.normalized() == v39.normalized());

    const auto v1000 = CoreLogic::normalizeVersionString(QStringLiteral("v1.0.0.0"));
    CHECK(v1000.normalized() == QVersionNumber(1, 0).normalized());

    CHECK(CoreLogic::normalizeVersionString(QStringLiteral("vv3.9")).isNull());
    CHECK(CoreLogic::normalizeVersionString(QStringLiteral("")).isNull());
    CHECK(CoreLogic::normalizeVersionString(QStringLiteral("not-a-version")).isNull());
}

void testUpdaterFileNameSafety() {
    CHECK(CoreLogic::isSafeUpdaterFileName(QStringLiteral("SwitchTask.zip")));
    CHECK(CoreLogic::isSafeUpdaterFileName(QStringLiteral("SwitchTask-v3.9.zip")));
    CHECK(!CoreLogic::isSafeUpdaterFileName(QStringLiteral("")));
    CHECK(!CoreLogic::isSafeUpdaterFileName(QStringLiteral("../evil.zip")));
    CHECK(!CoreLogic::isSafeUpdaterFileName(QStringLiteral("a&b.zip")));
    CHECK(!CoreLogic::isSafeUpdaterFileName(QStringLiteral("a|b.zip")));
    CHECK(!CoreLogic::isSafeUpdaterFileName(QStringLiteral("%TEMP%.zip")));
    CHECK(!CoreLogic::isSafeUpdaterFileName(QStringLiteral("a^b.zip")));
    CHECK(!CoreLogic::isSafeUpdaterFileName(QStringLiteral("a\"b.zip")));
    CHECK(!CoreLogic::isSafeUpdaterFileName(QStringLiteral("dir/a.zip")));
    CHECK(!CoreLogic::isSafeUpdaterFileName(QStringLiteral("dir\\a.zip")));
}

void testExcludedProcesses() {
    const auto list = CoreLogic::parseExcludedProcesses(QStringLiteral(" MSTSC.exe , vmware.exe; mstsc.exe ;  ; Game.EXE "));
    CHECK(list.size() == 3);
    CHECK(list.at(0) == QStringLiteral("mstsc.exe"));
    CHECK(list.at(1) == QStringLiteral("vmware.exe"));
    CHECK(list.at(2) == QStringLiteral("game.exe"));
    CHECK(CoreLogic::parseExcludedProcesses(QStringLiteral(" , ; ")).isEmpty());
}

void testAdaptiveGrid() {
    // 1. 1080p 横屏
    {
        const auto m = CoreLogic::computeAdaptiveGridMetrics(1920, 1032, 8, true, 24, 24, 16);
        CHECK(m.cell == 80);
        CHECK(m.icon == 64);
        CHECK(m.rows == 1);
        CHECK(m.stageH >= 200);
        CHECK(m.stageW <= 1920 - 64);
        CHECK(m.panelMinW <= 1920);
    }
    // 2. 1080×1920 竖屏（回归核心：绝不允许 stageW 超宽或 panelMinW > availW）
    {
        const auto m = CoreLogic::computeAdaptiveGridMetrics(1080, 1872, 6, true, 24, 24, 16);
        CHECK(m.cell >= 32);
        CHECK(m.stageW <= 1080 - 64);
        CHECK(m.panelMinW <= 1080);
        CHECK(m.rows >= 1);
    }
    // 3. 8K 超清屏
    {
        const auto m = CoreLogic::computeAdaptiveGridMetrics(7680, 4200, 10, true, 24, 24, 16);
        CHECK(m.cell == 80);
        CHECK(m.stageH == 2100);
        CHECK(m.stageW <= 7680 - 64);
        CHECK(m.panelMinW <= 7680);
    }
    // 4. 1366×728 多行 40 窗口（触发 38% 舞台让渡）
    {
        const auto m = CoreLogic::computeAdaptiveGridMetrics(1366, 728, 40, true, 24, 24, 16);
        CHECK(m.cell >= 32);
        CHECK(m.rows > 1);
        CHECK(m.stageW <= 1366 - 64);
        CHECK(m.panelMinW <= 1366);
    }
    // 5. 禁用缩略图
    {
        const auto m = CoreLogic::computeAdaptiveGridMetrics(1920, 1032, 12, false, 24, 24, 16);
        CHECK(m.stageH == 0);
        CHECK(m.stageW == 0);
        CHECK(m.panelMinW == 0);
        CHECK(m.cell == 80);
    }
}

void testExeBaseName() {
    CHECK(CoreLogic::extractExeBaseName(QStringLiteral(R"(C:\Program Files\Google\Chrome\Application\chrome.exe)")) == QStringLiteral("chrome"));
    CHECK(CoreLogic::extractExeBaseName(QStringLiteral("/usr/bin/Code.EXE")) == QStringLiteral("Code"));
    CHECK(CoreLogic::extractExeBaseName(QStringLiteral("notepad.exe")) == QStringLiteral("notepad"));
    CHECK(CoreLogic::extractExeBaseName(QStringLiteral("explorer")) == QStringLiteral("explorer"));
    CHECK(CoreLogic::extractExeBaseName(QStringLiteral("")).isEmpty());
}

void testMatchesWindowFilter() {
    const QString title = QStringLiteral("GitHub - Crucialmer/SwitchTask · 中文文档");
    const QString exe = QStringLiteral(R"(C:\Program Files\Google\Chrome\Application\chrome.exe)");
    const QString desc = QStringLiteral("Google Chrome");

    // 空串与空白串放行
    CHECK(CoreLogic::matchesWindowFilter(QStringLiteral(""), title, exe, desc));
    CHECK(CoreLogic::matchesWindowFilter(QStringLiteral("   \t  "), title, exe, desc));
    // 多词跨字段不区分大小写
    CHECK(CoreLogic::matchesWindowFilter(QStringLiteral("ch git"), title, exe, desc));
    CHECK(CoreLogic::matchesWindowFilter(QStringLiteral("SWITCHTASK GOOGLE"), title, exe, desc));
    // Unicode 中文匹配
    CHECK(CoreLogic::matchesWindowFilter(QStringLiteral("中文 chrome"), title, exe, desc));
    // extraDesc 匹配
    CHECK(CoreLogic::matchesWindowFilter(QStringLiteral("google"), QStringLiteral("Untitled"), QStringLiteral("browser.exe"), desc));
    // 不匹配
    CHECK(!CoreLogic::matchesWindowFilter(QStringLiteral("ch firefox"), title, exe, desc));
    CHECK(!CoreLogic::matchesWindowFilter(QStringLiteral("不存在"), title, exe, desc));
}

void testFindMatchSpans() {
    CHECK(CoreLogic::findMatchSpans(QStringLiteral("GitHub"), QStringLiteral("")).isEmpty());
    CHECK(CoreLogic::findMatchSpans(QStringLiteral(""), QStringLiteral("git")).isEmpty());
    CHECK(CoreLogic::findMatchSpans(QStringLiteral("GitHub"), QStringLiteral("xyz")).isEmpty());

    {
        const auto s = CoreLogic::findMatchSpans(QStringLiteral("GitHub - SwitchTask"), QStringLiteral("git task"));
        CHECK(s.size() == 2);
        CHECK(s.at(0).start == 0 && s.at(0).length == 3);
        CHECK(s.at(1).start == 15 && s.at(1).length == 4);
    }
    // 重叠与相邻区间合并
    {
        const auto s = CoreLogic::findMatchSpans(QStringLiteral("abcdef"), QStringLiteral("abc bcd cd e"));
        CHECK(s.size() == 1);
        CHECK(s.at(0).start == 0 && s.at(0).length == 5);
    }
    // 中文 Unicode
    {
        const auto s = CoreLogic::findMatchSpans(QStringLiteral("中文文档 - Chrome"), QStringLiteral("文档 chrome"));
        CHECK(s.size() == 2);
        CHECK(s.at(0).start == 2 && s.at(0).length == 2);
        CHECK(s.at(1).start == 7 && s.at(1).length == 6);
    }
}

void testPillCardMetrics() {
    // 1. 1080p 横屏 4 窗口：上方 50% 屏高舞台与经典网格严格一致，下方单行 4 枚对称胶囊卡
    {
        const auto m = CoreLogic::computePillCardMetrics(1920, 1032, 4, true, 24, 24, 16, false);
        CHECK(m.stageH == 516 && m.stageW == 918);
        CHECK(m.cols == 4 && m.rows == 1);
        CHECK(m.cardH == 44);
        CHECK(m.panelW <= 1920 && m.panelH <= 1032);
    }
    // 2. 1080p 12 / 24 / 50 窗口：全场景零滚动
    for (int n : {12, 24, 50}) {
        const auto m = CoreLogic::computePillCardMetrics(1920, 1032, n, true, 24, 24, 16, false);
        CHECK(m.cols * m.rows >= n);
        CHECK(m.panelW <= 1920 && m.panelH <= 1032);
    }
    // 3. 2K & 8K
    {
        const auto m2k = CoreLogic::computePillCardMetrics(2560, 1392, 5, true, 24, 24, 16, false);
        CHECK(m2k.stageH == 696 && m2k.stageW == 1239);
        CHECK(m2k.cols * m2k.rows >= 5);
        CHECK(m2k.panelW <= 2560 && m2k.panelH <= 1392);

        const auto m8k = CoreLogic::computePillCardMetrics(7680, 4200, 12, true, 24, 24, 16, true);
        CHECK(m8k.stageH == 2100 && m8k.stageW == 3738);
        CHECK(m8k.cols * m8k.rows >= 12);
        CHECK(m8k.panelW <= 7680 && m8k.panelH <= 4200);
    }
    // 4. 720×1200 竖屏窄屏
    {
        const auto m = CoreLogic::computePillCardMetrics(720, 1200, 12, true, 24, 24, 16, false);
        CHECK(m.cols * m.rows >= 12);
        CHECK(m.panelW <= 720 && m.panelH <= 1200);
    }
    // 5. 搜索空结果守卫 & 禁用缩略图
    {
        const auto mEmpty = CoreLogic::computePillCardMetrics(1920, 1032, 0, true, 24, 24, 16, true);
        CHECK(mEmpty.cols >= 1 && mEmpty.rows >= 1);
        CHECK(mEmpty.panelH <= 1032);

        const auto mNoThumb = CoreLogic::computePillCardMetrics(1920, 1032, 16, false, 24, 24, 16, false);
        CHECK(mNoThumb.stageW == 0 && mNoThumb.stageH == 0);
        CHECK(mNoThumb.cols * mNoThumb.rows >= 16);
    }
}

void testThumbCardMetrics() {
    // 1. 分辨率自适应黄金单行上限
    CHECK(CoreLogic::preferredThumbMaxCols(720) == 2);
    CHECK(CoreLogic::preferredThumbMaxCols(1080) == 3);
    CHECK(CoreLogic::preferredThumbMaxCols(1536) == 4);
    CHECK(CoreLogic::preferredThumbMaxCols(1920) == 4);
    CHECK(CoreLogic::preferredThumbMaxCols(2560) == 5);
    CHECK(CoreLogic::preferredThumbMaxCols(3440) == 6);
    CHECK(CoreLogic::preferredThumbMaxCols(3840) == 6);

    // 2. 1080p：1~4 窗单行舒展；5~16 窗严格锁定 4 列不拆分前排（前 4 张位置与尺寸稳定）
    {
        const auto m1 = CoreLogic::computeThumbCardMetrics(1920, 1032, 1, 24, 24, 16, false);
        CHECK(m1.cols == 1 && m1.rows == 1 && m1.panelW <= 1920 && m1.panelH <= 1032);

        const auto m2 = CoreLogic::computeThumbCardMetrics(1920, 1032, 2, 24, 24, 16, false);
        CHECK(m2.cols == 2 && m2.rows == 1);

        const auto m3 = CoreLogic::computeThumbCardMetrics(1920, 1032, 3, 24, 24, 16, false);
        CHECK(m3.cols == 3 && m3.rows == 1);

        const auto m4 = CoreLogic::computeThumbCardMetrics(1920, 1032, 4, 24, 24, 16, false);
        CHECK(m4.cols == 4 && m4.rows == 1 && m4.headerH == 36);

        const auto m5 = CoreLogic::computeThumbCardMetrics(1920, 1032, 5, 24, 24, 16, false);
        CHECK(m5.cols == 4 && m5.rows == 2 && m5.cardW == m4.cardW && m5.cardH == m4.cardH);

        const auto m6 = CoreLogic::computeThumbCardMetrics(1920, 1032, 6, 24, 24, 16, false);
        CHECK(m6.cols == 4 && m6.rows == 2 && m6.headerH == 36);

        const auto m12 = CoreLogic::computeThumbCardMetrics(1920, 1032, 12, 24, 24, 16, false);
        CHECK(m12.cols == 4 && m12.rows == 3);

        const auto m16 = CoreLogic::computeThumbCardMetrics(1920, 1032, 16, 24, 24, 16, false);
        CHECK(m16.cols == 4 && m16.rows == 4);
    }
    // 3. 1080p 超多窗口（24 / 30 / 50）：平滑扩列保住完全无滚动
    for (int n : {24, 30, 50}) {
        const auto m = CoreLogic::computeThumbCardMetrics(1920, 1032, n, 24, 24, 16, false);
        CHECK(m.cols * m.rows >= n);
        CHECK(m.panelW <= 1920 && m.panelH <= 1032);
        CHECK(m.headerH >= 26 && m.headerH <= 36);
        if (n <= 30) {
            CHECK(m.cardW >= 140);
        }
        if (n == 50) {
            CHECK(m.headerH <= 32);
        }
    }
    // 4. 2K / 带鱼屏 / 4K / 8K / 720×1200 竖屏
    {
        const auto m2k5 = CoreLogic::computeThumbCardMetrics(2560, 1392, 5, 24, 24, 16, false);
        CHECK(m2k5.cols == 5 && m2k5.rows == 1);
        const auto m2k6 = CoreLogic::computeThumbCardMetrics(2560, 1392, 6, 24, 24, 16, false);
        CHECK(m2k6.cols == 5 && m2k6.rows == 2);

        const auto mUw6 = CoreLogic::computeThumbCardMetrics(3440, 1440, 6, 24, 24, 16, false);
        CHECK(mUw6.cols == 6 && mUw6.rows == 1);
        const auto mUw7 = CoreLogic::computeThumbCardMetrics(3440, 1440, 7, 24, 24, 16, false);
        CHECK(mUw7.cols == 6 && mUw7.rows == 2);

        const auto m4k = CoreLogic::computeThumbCardMetrics(3840, 2112, 16, 24, 24, 16, true);
        CHECK(m4k.cols * m4k.rows >= 16 && m4k.panelW <= 3840 && m4k.panelH <= 2112);

        const auto m8k = CoreLogic::computeThumbCardMetrics(7680, 4200, 16, 24, 24, 16, true);
        CHECK(m8k.cols * m8k.rows >= 16 && m8k.panelW <= 7680 && m8k.panelH <= 4200);

        const auto mPort = CoreLogic::computeThumbCardMetrics(720, 1200, 10, 24, 24, 16, false);
        CHECK(mPort.cols * mPort.rows >= 10 && mPort.panelW <= 720 && mPort.panelH <= 1200);
    }
    // 5. 末行居中坐标与最近 X 垂直方向键导航
    {
        CHECK(CoreLogic::computeCenteredGridItemRect(0, 5, 4, 200, 100) == QRect(0, 0, 200, 100));
        CHECK(CoreLogic::computeCenteredGridItemRect(3, 5, 4, 200, 100) == QRect(600, 0, 200, 100));
        CHECK(CoreLogic::computeCenteredGridItemRect(4, 5, 4, 200, 100) == QRect(300, 100, 200, 100));
        CHECK(CoreLogic::computeCenteredGridItemRect(4, 6, 4, 200, 100) == QRect(200, 100, 200, 100));
        CHECK(CoreLogic::computeCenteredGridItemRect(5, 6, 4, 200, 100) == QRect(400, 100, 200, 100));
        CHECK(CoreLogic::computeCenteredGridItemRect(4, 7, 4, 200, 100) == QRect(100, 100, 200, 100));
        CHECK(CoreLogic::computeCenteredGridItemRect(6, 7, 4, 200, 100) == QRect(500, 100, 200, 100));

        CHECK(CoreLogic::findVerticalNeighborRow(0, 5, 4, 200, 100, true) == 4);
        CHECK(CoreLogic::findVerticalNeighborRow(3, 5, 4, 200, 100, true) == 4);
        CHECK(CoreLogic::findVerticalNeighborRow(0, 6, 4, 200, 100, true) == 4);
        CHECK(CoreLogic::findVerticalNeighborRow(3, 6, 4, 200, 100, true) == 5);
        CHECK(CoreLogic::findVerticalNeighborRow(4, 6, 4, 200, 100, false) == 1);
        CHECK(CoreLogic::findVerticalNeighborRow(5, 6, 4, 200, 100, false) == 2);
    }
    // 6. 搜索空结果守卫
    {
        const auto mEmpty = CoreLogic::computeThumbCardMetrics(1920, 1032, 0, 24, 24, 16, true);
        CHECK(mEmpty.cols >= 1 && mEmpty.rows >= 1 && mEmpty.panelH <= 1032);
    }
}

void testTaskbarOrderSort() {
    // 1. AutomationId / exe 名 / 窗口数量后缀规范化
    CHECK(CoreLogic::normalizeTaskbarAppId("Appid: Microsoft.VisualStudioCode") == "microsoft.visualstudiocode");
    CHECK(CoreLogic::normalizeTaskbarAppId("Appid: C:/Apps/Foo.exe") == "c:\\apps\\foo.exe");
    CHECK(CoreLogic::extractExeNameFromAppId("c:\\apps\\foo.exe") == "foo");
    CHECK(CoreLogic::extractExeNameFromAppId("microsoft.visualstudiocode").isEmpty());
    CHECK(CoreLogic::stripTaskbarWindowCountSuffix("Google Chrome - 3 个运行窗口") == "google chrome");
    CHECK(CoreLogic::stripTaskbarWindowCountSuffix("Visual Studio Code - 2 running windows") == "visual studio code");

    // 2. 四级任务栏顺序匹配
    const QList<CoreLogic::TaskbarOrderEntry> entries = {
        {QStringLiteral("chrome"), QString(), QStringLiteral("google chrome - 2 个运行窗口"), 0},
        {QStringLiteral("microsoft.visualstudiocode"), QString(), QStringLiteral("visual studio code"), 1},
        {QStringLiteral("{6d809377-6af0-444b-8957-a3773f02200e}\\wechat\\wechat.exe"), QStringLiteral("wechat"), QStringLiteral("微信"), 2},
        {QStringLiteral("d:\\tools\\customapp.exe"), QStringLiteral("customapp"), QStringLiteral("customapp"), 3},
        {QString(), QString(), QStringLiteral("记事本 - 1 个运行窗口"), 4},
    };
    CHECK(CoreLogic::matchTaskbarRank(entries, "Chrome", "C:\\Program Files\\Google\\Chrome\\chrome.exe", "chrome", "GitHub") == 0);
    CHECK(CoreLogic::matchTaskbarRank(entries, "Microsoft.VisualStudioCode", "C:\\VSCode\\Code.exe", "Code", "main.cpp") == 1);
    CHECK(CoreLogic::matchTaskbarRank(entries, "", "C:\\Program Files\\WeChat\\WeChat.exe", "wechat", "聊天") == 2);
    CHECK(CoreLogic::matchTaskbarRank(entries, "", "D:\\Tools\\CustomApp.exe", "CustomApp", "仪表盘") == 3);
    CHECK(CoreLogic::matchTaskbarRank(entries, "", "C:\\Windows\\notepad.exe", "notepad", "无标题 - 记事本") == 4);
    CHECK(CoreLogic::matchTaskbarRank(entries, "", "C:\\Unknown\\Foo.exe", "foo", "未知") == INT_MAX);

    // 3. 固定任务栏顺序 + 同软件聚拢 + 组内按首次出现序稳定排列
    const QList<CoreLogic::WindowSortKey> keys = {
        {0, "app_unmatched_b", INT_MAX, 50, 50},
        {1, "app_code",        1,       10, 22}, // Code 窗口2（晚打开）
        {2, "app_unmatched_a", INT_MAX, 40, 40},
        {3, "app_chrome",      0,       5,  15}, // Chrome 窗口2
        {4, "app_code",        1,       10, 20}, // Code 窗口1（早打开）
        {5, "app_chrome",      0,       5,  11}, // Chrome 窗口1
    };
    const auto sorted = CoreLogic::sortIndicesTaskbarOrder(keys);
    const QList<int> expected = {5, 3, 4, 1, 2, 0};
    CHECK(sorted == expected);

    // 4. 固定排序下呼出时选中框自动落到上一个活跃窗口
    const QList<quintptr> hwnds = {101, 102, 201, 202, 301};
    CHECK(CoreLogic::pickInitialFocusRow(hwnds, 101, 202, 102) == 3);
    CHECK(CoreLogic::pickInitialFocusRow(hwnds, 202, 202, 301) == 4);
    CHECK(CoreLogic::pickInitialFocusRow(hwnds, 101, 999, 888) == 1);
    CHECK(CoreLogic::pickInitialFocusRow({101}, 101, 101, 0) == 0);

    // 5. 任务栏“从不合并”模式下：同软件多按钮按标题细分精确 rank，组内按任务栏横坐标排序
    const QList<CoreLogic::TaskbarOrderEntry> uncombined = {
        {QStringLiteral("microsoft.visualstudiocode"), QString(), QStringLiteral("alpha.cpp - visual studio code"), 2},
        {QStringLiteral("microsoft.visualstudiocode"), QString(), QStringLiteral("beta.cpp - visual studio code"), 3},
        {QStringLiteral("microsoft.visualstudiocode"), QString(), QStringLiteral("gamma.cpp - visual studio code"), 4},
    };
    const int rA = CoreLogic::matchTaskbarRank(uncombined, "Microsoft.VisualStudioCode", "C:\\VSCode\\Code.exe", "Code", "alpha.cpp - Visual Studio Code");
    const int rB = CoreLogic::matchTaskbarRank(uncombined, "Microsoft.VisualStudioCode", "C:\\VSCode\\Code.exe", "Code", "beta.cpp - Visual Studio Code");
    const int rC = CoreLogic::matchTaskbarRank(uncombined, "Microsoft.VisualStudioCode", "C:\\VSCode\\Code.exe", "Code", "gamma.cpp - Visual Studio Code");
    CHECK(rA == 2 && rB == 3 && rC == 4);

    const QList<CoreLogic::WindowSortKey> uncombinedKeys = {
        {0, "microsoft.visualstudiocode", rC, 1, 10}, // 即使 winFirstSeen 倒序，仍应严格按任务栏 rank 2->3->4 排列
        {1, "microsoft.visualstudiocode", rA, 1, 30},
        {2, "microsoft.visualstudiocode", rB, 1, 20},
    };
    const QList<int> expectedUncombined = {1, 2, 0};
    CHECK(CoreLogic::sortIndicesTaskbarOrder(uncombinedKeys) == expectedUncombined);
}

} // namespace

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    testTaskbarWindowCount();
    testNormalizeVersion();
    testUpdaterFileNameSafety();
    testExcludedProcesses();
    testAdaptiveGrid();
    testExeBaseName();
    testMatchesWindowFilter();
    testFindMatchSpans();
    testPillCardMetrics();
    testThumbCardMetrics();
    testTaskbarOrderSort();

    if (g_failures > 0) {
        qCritical() << "SwitchTaskTests failed:" << g_failures << "assertion(s).";
        return EXIT_FAILURE;
    }
    qInfo() << "SwitchTaskTests passed all assertions!";
    return EXIT_SUCCESS;
}
