#ifndef WIN_SWITCHER_CORELOGIC_H
#define WIN_SWITCHER_CORELOGIC_H

#include <QRegularExpression>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QStringView>
#include <QVersionNumber>
#include <QtGlobal>
#include <QtMath>
#include <algorithm>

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

    struct TextSpan {
        int start = 0;
        int length = 0;
    };

    /// 查找所有查询词元在文本中的命中区间（不区分大小写，排序并合并重叠/相邻区间）
    inline QList<TextSpan> findMatchSpans(const QString& text, const QString& query) {
        QList<TextSpan> spans;
        if (text.isEmpty())
            return spans;
        const QString trimmed = query.trimmed();
        if (trimmed.isEmpty())
            return spans;

        static const QRegularExpression kWhitespace(QStringLiteral("\\s+"));
        const QStringList tokens = trimmed.split(kWhitespace, Qt::SkipEmptyParts);
        if (tokens.isEmpty())
            return spans;

        for (const QString& token : tokens) {
            qsizetype pos = 0;
            const qsizetype step = qMax<qsizetype>(1, token.size());
            while (pos < text.size()) {
                const qsizetype idx = text.indexOf(token, pos, Qt::CaseInsensitive);
                if (idx < 0)
                    break;
                spans.append(TextSpan{static_cast<int>(idx), static_cast<int>(token.size())});
                pos = idx + step;
            }
        }
        if (spans.size() <= 1)
            return spans;

        std::sort(spans.begin(), spans.end(), [](const TextSpan& a, const TextSpan& b) {
            if (a.start != b.start) return a.start < b.start;
            return a.length > b.length;
        });

        QList<TextSpan> merged;
        merged.reserve(spans.size());
        merged.append(spans.first());
        for (qsizetype i = 1; i < spans.size(); ++i) {
            auto& cur = merged.last();
            const auto& next = spans.at(i);
            const int curEnd = cur.start + cur.length;
            const int nextEnd = next.start + next.length;
            if (next.start <= curEnd) {
                cur.length = qMax(curEnd, nextEnd) - cur.start;
            } else {
                merged.append(next);
            }
        }
        return merged;
    }

    struct CompactListMetrics {
        int colW = 340;
        int rowH = 44;
        int iconSize = 28;
        bool twoLine = true;
        int cols = 1;
        int rowsPerCol = 1;
        int listW = 340;
        int listH = 44;
        int stageW = 0;
        int stageH = 0;
        int panelW = 388;
        int panelH = 120;
        bool splitHorizontal = false;
    };

    /// 计算零滚动自适应多列紧凑列表与预览舞台几何参数（单列三级行高压缩 -> 平衡多列全展示）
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
        const int searchExtraH = searchVisible ? 40 : 0;
        const int footerH = 44;
        const int chromeV = marginTop + footerH + 22;
        const int maxPanelW = qMax(300, availW - 48);
        const int maxPanelH = qMax(260, availH - 48);
        const int maxBodyH = qMax(180, maxPanelH - chromeV);
        const int maxInnerW = qMax(220, maxPanelW - marginLR * 2);

        auto solveListFit = [&](int maxListW, int maxListH, int singleColW) {
            maxListW = qMax(180, maxListW);
            maxListH = qMax(88, maxListH);
            if (effectiveCount * 44 <= maxListH) {
                m.cols = 1;
                m.rowsPerCol = effectiveCount;
                m.rowH = 44;
                m.iconSize = 28;
                m.twoLine = true;
                m.colW = qMin(singleColW, maxListW);
            } else if (effectiveCount * 36 <= maxListH) {
                m.cols = 1;
                m.rowsPerCol = effectiveCount;
                m.rowH = 36;
                m.iconSize = 22;
                m.twoLine = true;
                m.colW = qMin(singleColW, maxListW);
            } else if (effectiveCount * 28 <= maxListH) {
                m.cols = 1;
                m.rowsPerCol = effectiveCount;
                m.rowH = 28;
                m.iconSize = 18;
                m.twoLine = false;
                m.colW = qMin(singleColW, maxListW);
            } else {
                const int maxRows28 = qMax(1, maxListH / 28);
                int cols = (effectiveCount + maxRows28 - 1) / maxRows28;
                constexpr int kMinReadableColW = 190;
                constexpr int kPrefMultiColW = 270;
                if (cols * kMinReadableColW <= maxListW) {
                    const int rowsPerCol = (effectiveCount + cols - 1) / cols;
                    m.cols = cols;
                    m.rowsPerCol = rowsPerCol;
                    if (rowsPerCol * 32 <= maxListH) {
                        m.rowH = 32;
                        m.iconSize = 20;
                    } else {
                        m.rowH = 28;
                        m.iconSize = 18;
                    }
                    m.twoLine = false;
                    m.colW = qMin(kPrefMultiColW, maxListW / cols);
                } else {
                    m.cols = qMax(1, maxListW / 160);
                    m.colW = qMax(140, maxListW / m.cols);
                    m.rowsPerCol = (effectiveCount + m.cols - 1) / m.cols;
                    m.rowH = qMax(22, maxListH / qMax(1, m.rowsPerCol));
                    m.iconSize = qBound(14, m.rowH - 8, 18);
                    m.twoLine = false;
                }
            }
            m.listW = m.cols * m.colW;
            m.listH = m.rowsPerCol * m.rowH;
        };

        if (isIntegrated && availW >= 900) {
            m.splitHorizontal = true;
            constexpr int gap = 18;
            const int singleColW = qBound(290, qRound(availW * 0.23), 420);
            // 与经典图标网格严格统一：以可用屏高 50% 为基准，宽按 1.78 (16:9) 推导（多列让渡底线 38%）
            const int targetStageH = qMin(maxBodyH, qMax(200, qRound(availH * 0.50)));
            const int desiredStageW = qMax(260, qRound(targetStageH * 1.78));
            const int minStageW = qMin(desiredStageW, qMax(260, qRound(availH * 0.38 * 1.78)));
            const int maxListH = qMax(120, maxBodyH - searchExtraH);

            if (effectiveCount * 28 <= maxListH) {
                solveListFit(qMin(singleColW, qMax(180, maxInnerW - minStageW - gap)), maxListH, singleColW);
                m.stageW = qMax(240, qMin(desiredStageW, maxInnerW - m.listW - gap));
            } else {
                solveListFit(qMax(220, maxInnerW - minStageW - gap), maxListH, singleColW);
                m.stageW = qMax(240, qMin(desiredStageW, maxInnerW - m.listW - gap));
            }

            const int minStageH = qMin(maxBodyH, qMin(targetStageH, qMax(200, qRound(m.stageW / 1.78))));
            const int leftColH = m.listH + searchExtraH;
            const int bodyH = qBound(minStageH, leftColH, maxBodyH);
            m.stageH = minStageH;
            m.panelW = qMin(availW, marginLR * 2 + m.listW + gap + m.stageW);
            m.panelH = qMin(availH, chromeV + bodyH);
        } else {
            m.splitHorizontal = false;
            const int singleColW = qMin(maxInnerW, qBound(320, qRound(availW * 0.46), 540));
            if (isIntegrated) {
                m.stageW = qMin(maxInnerW, singleColW);
                m.stageH = qBound(180, qRound(m.stageW / 1.72), qMax(180, qRound(availH * 0.40)));
            }
            const int stageExtraH = m.stageH > 0 ? (m.stageH + 14) : 0;
            const int maxListH = qMax(100, maxBodyH - searchExtraH - stageExtraH);
            solveListFit(maxInnerW, maxListH, singleColW);
            if (isIntegrated) {
                m.stageW = qMin(maxInnerW, qMax(m.stageW, m.listW));
            }
            m.panelW = qMin(availW, qMax(m.listW, m.stageW) + marginLR * 2);
            m.panelH = qMin(availH, chromeV + searchExtraH + stageExtraH + m.listH);
        }
        return m;
    }

} // namespace CoreLogic

#endif // WIN_SWITCHER_CORELOGIC_H
