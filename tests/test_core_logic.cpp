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

void testCompactListMetrics() {
    // 1. 1080p 横屏 6 窗口：单列 44px 舒展双行，舞台与经典网格严格一致（50% 屏高 × 1.78）
    {
        const auto m = CoreLogic::computeCompactListMetrics(1920, 1032, 6, true, 24, 24, false);
        CHECK(m.splitHorizontal);
        CHECK(m.cols == 1 && m.rowH == 44 && m.twoLine);
        CHECK(m.stageH == 516 && m.stageW == 918);
        CHECK(m.cols * m.rowsPerCol >= 6);
        CHECK(m.panelW <= 1920 && m.panelH <= 1032);
    }
    // 1b. 2K 屏与 21:9 带鱼屏 8 窗口：按屏高 50% 驱动，与经典网格一致且带鱼屏不过宽
    {
        const auto m2k = CoreLogic::computeCompactListMetrics(2560, 1392, 8, true, 24, 24, false);
        CHECK(m2k.splitHorizontal);
        CHECK(m2k.stageH == 696 && m2k.stageW == 1239);
        CHECK(m2k.panelW <= 2560 && m2k.panelH <= 1392);

        const auto mUltra = CoreLogic::computeCompactListMetrics(3440, 1392, 8, true, 24, 24, false);
        CHECK(mUltra.splitHorizontal);
        CHECK(mUltra.stageH == 696 && mUltra.stageW == 1239);
        CHECK(mUltra.panelW <= 3440 && mUltra.panelH <= 1392);
    }
    // 1c. 1366×728 笔记本横屏不越界
    {
        const auto m = CoreLogic::computeCompactListMetrics(1366, 728, 8, true, 24, 24, false);
        CHECK(m.splitHorizontal);
        CHECK(m.cols * m.rowsPerCol >= 8);
        CHECK(m.panelW <= 1366 && m.panelH <= 728);
    }
    // 2. 1080p 横屏 18 窗口：单列 44px 伸展全显示（零滚动）
    {
        const auto m = CoreLogic::computeCompactListMetrics(1920, 1032, 18, true, 24, 24, false);
        CHECK(m.splitHorizontal);
        CHECK(m.cols == 1 && m.rowH == 44 && m.twoLine);
        CHECK(m.cols * m.rowsPerCol >= 18);
        CHECK(m.panelW <= 1920 && m.panelH <= 1032);
    }
    // 3. 1080p 横屏 23 窗口：单列 36px 紧凑双行（零滚动）
    {
        const auto m = CoreLogic::computeCompactListMetrics(1920, 1032, 23, true, 24, 24, false);
        CHECK(m.splitHorizontal);
        CHECK(m.cols == 1 && m.rowH == 36 && m.twoLine);
        CHECK(m.cols * m.rowsPerCol >= 23);
        CHECK(m.panelW <= 1920 && m.panelH <= 1032);
    }
    // 4. 1080p 横屏 30 窗口：单列 28px 极简单行（零滚动）
    {
        const auto m = CoreLogic::computeCompactListMetrics(1920, 1032, 30, true, 24, 24, false);
        CHECK(m.splitHorizontal);
        CHECK(m.cols == 1 && m.rowH == 28 && !m.twoLine);
        CHECK(m.cols * m.rowsPerCol >= 30);
        CHECK(m.panelW <= 1920 && m.panelH <= 1032);
    }
    // 5. 1080p 横屏 50 窗口：自动多列零滚动
    {
        const auto m = CoreLogic::computeCompactListMetrics(1920, 1032, 50, true, 24, 24, false);
        CHECK(m.splitHorizontal);
        CHECK(m.cols >= 2 && !m.twoLine);
        CHECK(m.cols * m.rowsPerCol >= 50);
        CHECK(m.panelW <= 1920 && m.panelH <= 1032);
    }
    // 6. 1080p 横屏 90 窗口：极端多窗口零滚动
    {
        const auto m = CoreLogic::computeCompactListMetrics(1920, 1032, 90, true, 24, 24, true);
        CHECK(m.cols >= 3);
        CHECK(m.cols * m.rowsPerCol >= 90);
        CHECK(m.panelW <= 1920 && m.panelH <= 1032);
    }
    // 7. 720×1200 窄屏竖向堆叠（零滚动）
    {
        const auto m = CoreLogic::computeCompactListMetrics(720, 1200, 12, true, 24, 24, false);
        CHECK(!m.splitHorizontal);
        CHECK(m.cols * m.rowsPerCol >= 12);
        CHECK(m.panelW <= 720 && m.panelH <= 1200);
    }
    // 8. 8K 超清屏 12 & 60 窗口（与经典网格 50% 屏高严格一致）
    {
        const auto m12 = CoreLogic::computeCompactListMetrics(7680, 4200, 12, true, 24, 24, true);
        CHECK(m12.splitHorizontal && m12.cols == 1 && m12.rowH == 44);
        CHECK(m12.stageH == 2100 && m12.stageW == 3738);
        CHECK(m12.panelW <= 7680 && m12.panelH <= 4200);

        const auto m60 = CoreLogic::computeCompactListMetrics(7680, 4200, 60, true, 24, 24, true);
        CHECK(m60.splitHorizontal && m60.cols * m60.rowsPerCol >= 60);
        CHECK(m60.panelW <= 7680 && m60.panelH <= 4200);
    }
    // 9. 搜索无结果 count=0 守卫
    {
        const auto m = CoreLogic::computeCompactListMetrics(1920, 1032, 0, true, 24, 24, true);
        CHECK(m.rowsPerCol >= 1);
        CHECK(m.listH >= m.rowH);
        CHECK(m.panelH <= 1032);
    }
    // 10. 关闭缩略图 40 窗口自动多列零滚动
    {
        const auto m = CoreLogic::computeCompactListMetrics(1920, 1032, 40, false, 24, 24, false);
        CHECK(!m.splitHorizontal);
        CHECK(m.stageW == 0 && m.stageH == 0);
        CHECK(m.cols >= 2);
        CHECK(m.cols * m.rowsPerCol >= 40);
        CHECK(m.panelW <= 1920 && m.panelH <= 1032);
    }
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
    testCompactListMetrics();

    if (g_failures > 0) {
        qCritical() << "SwitchTaskTests failed:" << g_failures << "assertion(s).";
        return EXIT_FAILURE;
    }
    qInfo() << "SwitchTaskTests passed all assertions!";
    return EXIT_SUCCESS;
}
