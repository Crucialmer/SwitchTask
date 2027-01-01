#ifndef WIN_SWITCHER_CORELOGIC_H
#define WIN_SWITCHER_CORELOGIC_H

#include <QRegularExpression>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QStringView>
#include <QVersionNumber>
#include <QtGlobal>
#include <QtMath>

/// 纯逻辑核心（仅依赖 Qt::Core）：供主程序与 CTest 单元测试直接复用，杜绝重构静默回归
namespace CoreLogic {

    /// 解析任务栏无障碍名称后缀中的运行窗口数量（跳过前导空白，遇到非数字字符即止；无数字返回 0）
    inline int parseTaskbarWindowCount(QStringView suffix) {
        const QStringView trimmed = suffix.trimmed();
        qsizetype numLen = 0;
        while (numLen < trimmed.size() && trimmed.at(numLen).isDigit())
            ++numLen;
        if (numLen <= 0)
            return 0;
        bool ok = false;
        const int count = trimmed.left(numLen).toInt(&ok);
        return ok ? count : 0;
    }

    /// 校验自更新下载包文件名安全性：拒绝空串、路径穿越与批处理元字符
    inline bool isSafeUpdaterFileName(const QString& fileName) {
        static const QRegularExpression kUnsafeBatChars(QStringLiteral(R"([&|%^\"><\/\\])"));
        return !fileName.isEmpty()
            && !fileName.contains(QStringLiteral(".."))
            && !kUnsafeBatChars.match(fileName).hasMatch();
    }

    /// 版本字符串归一化：仅剥离单个前导 'v'，移除多余尾随 ".0"（保留至多 3 段）
    inline QVersionNumber normalizeVersionString(const QString& ver) {
        QString v = ver.trimmed();
        if (v.startsWith(QLatin1Char('v')))
            v.removeFirst();
        while (v.count(QLatin1Char('.')) > 2 && v.endsWith(QStringLiteral(".0")))
            v.chop(2);
        return QVersionNumber::fromString(v);
    }

    /// 解析排除进程列表（支持逗号/分号分隔，统一去空白、转小写并去重）
    inline QStringList parseExcludedProcesses(const QString& raw) {
        static const QRegularExpression kSep(QStringLiteral("[,;\\r\\n]+"));
        const QStringList parts = raw.split(kSep, Qt::SkipEmptyParts);
        QStringList result;
        QSet<QString> seen;
        result.reserve(parts.size());
        for (const QString& part : parts) {
            const QString cleaned = part.trimmed().toLower();
            if (!cleaned.isEmpty() && !seen.contains(cleaned)) {
                seen.insert(cleaned);
                result.append(cleaned);
            }
        }
        return result;
    }

    struct AdaptiveGridMetrics {
        int cell = 80;
        int icon = 64;
        int perRow = 1;
        int rows = 1;
        int stageH = 0;
        int stageW = 0;
        int panelMinW = 0;
    };

    /// 计算自适应网格与舞台几何参数（兼容 1080p 横屏、竖屏、多行折行与 8K 超清屏，杜绝 qBound min > max）
    inline AdaptiveGridMetrics computeAdaptiveGridMetrics(
        int availW,
        int availH,
        int count,
        bool isIntegrated,
        int marginLR,
        int marginTop,
        int cellLabelGap
    ) {
        constexpr int CELL_DEFAULT = 80;
        constexpr int ICON_DEFAULT = 64;
        constexpr int ICON_MIN = 32;
        constexpr int CELL_FLOOR = 32;

        AdaptiveGridMetrics m;
        if (availW <= 0 || availH <= 0 || count <= 0)
            return m;

        const int availableW = qMax(CELL_FLOOR, availW - marginLR * 2 - 8);
        const int maxStageWLimit = qMax(240, availW - 64);

        auto solve = [&](double stageRatio) {
            const int rawStageH = isIntegrated ? qMax(200, qRound(availH * stageRatio)) : 0;
            const int maxStageHByWidth = isIntegrated ? qMax(180, qRound(maxStageWLimit / 1.78)) : 0;
            const int estStageH = isIntegrated ? qMin(rawStageH, maxStageHByWidth) : 0;
            const int chromeH = marginTop + (isIntegrated ? 16 : 0) + estStageH + cellLabelGap + 44;
            const int availableH = qMax(CELL_FLOOR, availH - chromeH);

            int cell = CELL_DEFAULT;
            int perRow = qMax(1, availableW / cell);
            int rows = (count + perRow - 1) / perRow;
            while (rows * cell > availableH && cell > CELL_FLOOR) {
                --cell;
                perRow = qMax(1, availableW / cell);
                rows = (count + perRow - 1) / perRow;
            }
            AdaptiveGridMetrics res;
            res.cell = cell;
            res.icon = qBound(ICON_MIN, cell - (CELL_DEFAULT - ICON_DEFAULT), ICON_DEFAULT);
            res.perRow = perRow;
            res.rows = rows;
            res.stageH = estStageH;
            res.stageW = isIntegrated ? qMin(qRound(estStageH * 1.78), maxStageWLimit) : 0;
            res.panelMinW = isIntegrated ? qMin(availW, res.stageW + marginLR * 2) : 0;
            return res;
        };

        m = solve(0.50);
        if (m.rows > 1 && isIntegrated) {
            m = solve(0.38);
        }
        return m;
    }

} // namespace CoreLogic

#endif // WIN_SWITCHER_CORELOGIC_H
