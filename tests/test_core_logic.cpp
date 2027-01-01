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

} // namespace

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    testTaskbarWindowCount();
    testNormalizeVersion();
    testUpdaterFileNameSafety();
    testExcludedProcesses();
    testAdaptiveGrid();

    if (g_failures > 0) {
        qCritical() << "SwitchTaskTests failed:" << g_failures << "assertion(s).";
        return EXIT_FAILURE;
    }
    qInfo() << "SwitchTaskTests passed all assertions!";
    return EXIT_SUCCESS;
}
