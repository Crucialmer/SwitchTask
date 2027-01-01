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

    /// 纯字符串提取可执行文件基础名（剥离目录与尾随 .exe，零磁盘 I/O）
    inline QString extractExeBaseName(const QString& exePath) {
        if (exePath.isEmpty())
            return {};
        const qsizetype slash = qMax(exePath.lastIndexOf(QLatin1Char('\\')), exePath.lastIndexOf(QLatin1Char('/')));
        QString name = (slash >= 0 ? exePath.mid(slash + 1) : exePath).trimmed();
        if (name.endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive))
            name.chop(4);
        return name.trimmed();
    }

    /// Spotlight 风格多词不区分大小写窗口过滤：所有词元须命中标题、可执行文件名或附加描述之一
    inline bool matchesWindowFilter(const QString& query,
                                    const QString& title,
                                    const QString& exePath,
                                    const QString& extraDesc = {}) {
        const QString trimmed = query.trimmed();
        if (trimmed.isEmpty())
            return true;

        static const QRegularExpression kWhitespace(QStringLiteral("\\s+"));
        const QStringList tokens = trimmed.split(kWhitespace, Qt::SkipEmptyParts);
        if (tokens.isEmpty())
            return true;

        const qsizetype slash = qMax(exePath.lastIndexOf(QLatin1Char('\\')), exePath.lastIndexOf(QLatin1Char('/')));
        const QString exeFile = (slash >= 0 ? exePath.mid(slash + 1) : exePath);

        for (const QString& token : tokens) {
            const bool hitTitle = title.contains(token, Qt::CaseInsensitive);
            const bool hitExe = exeFile.contains(token, Qt::CaseInsensitive);
            const bool hitDesc = !extraDesc.isEmpty() && extraDesc.contains(token, Qt::CaseInsensitive);
            if (!hitTitle && !hitExe && !hitDesc)
                return false;
        }
        return true;
    }

    struct CompactListMetrics {
        int rowW = 360;
        int rowH = 44;
        int visibleRows = 1;
        int listH = 44;
        int stageW = 0;
        int stageH = 0;
        int panelW = 408;
        int panelH = 120;
        bool splitHorizontal = false;
    };

    /// 计算紧凑列表视图与预览舞台几何参数（横屏左右分栏，窄屏/竖屏上下堆叠）
    inline CompactListMetrics computeCompactListMetrics(
        int availW,
        int availH,
        int count,
        bool isIntegrated,
        int marginLR,
        int marginTop,
        bool searchVisible
    ) {
        CompactListMetrics m;
        if (availW <= 0 || availH <= 0)
            return m;

        const int effectiveCount = qMax(1, count);
        const int searchExtraH = searchVisible ? 42 : 0;
        const int footerH = 44;
        const int chromeV = marginTop + searchExtraH + footerH + 24;

        if (isIntegrated && availW >= 900) {
            m.splitHorizontal = true;
            m.rowW = qBound(280, qRound(availW * 0.27), 420);
            constexpr int gap = 16;
            const int maxPanelW = qMax(m.rowW + marginLR * 2, availW - 64);
            const int desiredStageW = qBound(340, qRound(availW * 0.42), 860);
            m.stageW = qMax(240, qMin(desiredStageW, maxPanelW - marginLR * 2 - m.rowW - gap));

            const int maxBodyH = qMax(220, qMin(qRound(availH * 0.56), availH - chromeV));
            const int maxRows = qMax(4, maxBodyH / m.rowH);
            m.visibleRows = qBound(1, effectiveCount, maxRows);
            const int naturalListH = m.visibleRows * m.rowH;
            const int minStageH = qMin(maxBodyH, qMax(240, qRound(m.stageW / 1.78)));
            const int bodyH = qBound(minStageH, naturalListH, maxBodyH);
            m.listH = bodyH;
            m.stageH = bodyH;
            m.panelW = qMin(availW, marginLR * 2 + m.rowW + gap + m.stageW);
            m.panelH = qMin(availH, chromeV + bodyH);
        } else {
            m.splitHorizontal = false;
            const int maxRowW = qMax(240, availW - marginLR * 2 - 16);
            m.rowW = qMin(maxRowW, qBound(320, qRound(availW * 0.45), 540));
            if (isIntegrated) {
                m.stageW = m.rowW;
                m.stageH = qBound(160, qRound(m.rowW / 1.78), qMax(160, availH / 3));
            }
            const int stageExtraH = m.stageH > 0 ? (m.stageH + 14) : 0;
            const int maxListH = qMax(m.rowH * 3, availH - chromeV - stageExtraH);
            const int maxRows = qMax(3, maxListH / m.rowH);
            m.visibleRows = qBound(1, effectiveCount, maxRows);
            m.listH = m.visibleRows * m.rowH;
            m.panelW = qMin(availW, m.rowW + marginLR * 2);
            m.panelH = qMin(availH, chromeV + stageExtraH + m.listH);
        }
        return m;
    }

} // namespace CoreLogic

#endif // WIN_SWITCHER_CORELOGIC_H
