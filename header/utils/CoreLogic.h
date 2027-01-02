#ifndef WIN_SWITCHER_CORELOGIC_H
#define WIN_SWITCHER_CORELOGIC_H

#include <QRegularExpression>
#include <QList>
#include <QRect>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QStringView>
#include <QVersionNumber>
#include <QtGlobal>
#include <QtMath>
#include <algorithm>
#include <climits>
#include <QHash>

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

    struct PillCardGridMetrics {
        int cardW = 228;
        int cardH = 44;
        int iconSize = 24;
        int cols = 1;
        int rows = 1;
        int listW = 228;
        int listH = 44;
        int stageW = 0;
        int stageH = 0;
        int panelW = 276;
        int panelH = 120;
    };

    /// 计算中轴对称「上方 50% 大舞台 + 下方胶囊标题卡片」几何参数（全场景零滚动自适应）
    inline PillCardGridMetrics computePillCardMetrics(
        int availW,
        int availH,
        int count,
        bool isIntegrated,
        int marginLR,
        int marginTop,
        int cellLabelGap,
        bool searchVisible
    ) {
        PillCardGridMetrics m;
        if (availW <= 0 || availH <= 0)
            return m;

        const int effectiveCount = qMax(1, count);
        const int searchExtraH = searchVisible ? 42 : 0;
        const int maxPanelW = qMax(300, availW - 48);
        const int maxInnerW = qMax(220, maxPanelW - marginLR * 2);

        auto solveForStageRatio = [&](double ratio) {
            PillCardGridMetrics res;
            if (isIntegrated) {
                const int rawH = qMax(180, qRound(availH * ratio));
                const int maxHByW = qMax(160, qRound(maxInnerW / 1.78));
                res.stageH = qMin(rawH, maxHByW);
                res.stageW = qMin(maxInnerW, qRound(res.stageH * 1.78));
            }
            const int stageGap = res.stageH > 0 ? (res.stageH + 16) : 0;
            const int chromeH = marginTop + searchExtraH + stageGap + cellLabelGap + 48;
            const int availListH = qMax(44, availH - 48 - chromeH);
            const int anchorW = (res.stageW > 0) ? res.stageW : qMin(maxInnerW, qBound(480, qRound(availW * 0.62), 1080));

            bool fitted = false;
            struct Tier { int cardH; int icon; };
            constexpr Tier kTiers[3] = {{44, 24}, {36, 20}, {30, 18}};

            const int baseCols = qBound(1, qRound(anchorW / 228.0), qMax(1, anchorW / 184));
            const int maxCols = qMax(baseCols, maxInnerW / 168);

            for (const auto& tier : kTiers) {
                for (int c = baseCols; c <= maxCols; ++c) {
                    const int useCols = qMin(c, effectiveCount);
                    const int r = (effectiveCount + useCols - 1) / useCols;
                    if (r * tier.cardH <= availListH) {
                        res.cols = useCols;
                        res.rows = r;
                        res.cardH = tier.cardH;
                        res.iconSize = tier.icon;
                        fitted = true;
                        break;
                    }
                }
                if (fitted) break;
            }

            if (!fitted) {
                res.cols = qMin(effectiveCount, qMax(1, maxCols));
                res.rows = (effectiveCount + res.cols - 1) / res.cols;
                res.cardH = qMax(26, availListH / qMax(1, res.rows));
                res.iconSize = qBound(14, res.cardH - 12, 18);
            }

            const int maxCardW = qMax(120, maxInnerW / qMax(1, res.cols));
            const int prefCardW = (res.cols == effectiveCount && effectiveCount <= 4)
                ? qMin(240, maxCardW)
                : qMin(256, qMax(anchorW, res.cols * 184) / qMax(1, res.cols));
            res.cardW = qBound(qMin(160, maxCardW), prefCardW, maxCardW);
            res.listW = res.cols * res.cardW;
            res.listH = res.rows * res.cardH;
            res.panelW = qMin(availW, qMax(res.listW, res.stageW) + marginLR * 2);
            res.panelH = qMin(availH, chromeH + res.listH);
            return res;
        };

        m = solveForStageRatio(0.50);
        if (isIntegrated && (m.rows > 2 || m.cardH < 44)) {
            m = solveForStageRatio(0.38);
            if (m.cardH <= 30 && m.rows > 4) {
                m = solveForStageRatio(0.28);
            }
        }
        return m;
    }

    struct ThumbCardGridMetrics {
        int cardW = 320;
        int cardH = 220;
        int headerH = 36;
        int cols = 1;
        int rows = 1;
        int listW = 320;
        int listH = 220;
        int panelW = 368;
        int panelH = 300;
    };

    /// 按显示器逻辑可用宽度返回缩略图卡片的「黄金单行上限」
    inline int preferredThumbMaxCols(int availW) {
        if (availW < 800)  return 2; // 窄竖屏副屏
        if (availW < 1100) return 3; // 标准竖屏副屏
        if (availW < 2300) return 4; // 笔记本与主流 1080p / 4K@200%
        if (availW < 3200) return 5; // 2K@100% / 4K@150%
        return 6;                    // 21:9 带鱼屏 / 4K@100%+
    }

    /// 计算 macOS 26 同心实时缩略图卡片矩阵几何参数（分辨率自适应固定每行上限 + 末行居中、零滚动自适应）
    inline ThumbCardGridMetrics computeThumbCardMetrics(
        int availW,
        int availH,
        int count,
        int marginLR,
        int marginTop,
        int cellLabelGap,
        bool searchVisible
    ) {
        ThumbCardGridMetrics m;
        if (availW <= 0 || availH <= 0)
            return m;

        const int effectiveCount = qMax(1, count);
        const int searchExtraH = searchVisible ? 42 : 0;
        const int maxPanelW = qMax(300, availW - 64);
        const int maxInnerW = qMax(240, maxPanelW - marginLR * 2);
        const int chromeH = marginTop + searchExtraH + cellLabelGap + 50;
        const int maxInnerH = qMax(160, availH - 64 - chromeH);
        const int maxCardW = qBound(260, qRound(availW * 0.28), 520);

        auto evalCols = [&](int c) {
            ThumbCardGridMetrics res;
            const int useC = qBound(1, c, effectiveCount);
            const int r = (effectiveCount + useC - 1) / useC;
            const int wByCols = qMin(maxCardW, maxInnerW / useC);
            const int hByRows = maxInnerH / r;
            const int hdrH = (wByCols >= 260 && hByRows >= 190) ? 36
                           : (wByCols >= 180 && hByRows >= 125) ? 32
                           : 26;
            const int availThumbH = qMax(40, hByRows - hdrH);
            const int wByH = qRound(availThumbH * 1.68);
            res.cols = useC;
            res.rows = r;
            res.cardW = qMax(100, qMin(wByCols, wByH));
            res.cardH = qMin(hByRows, hdrH + qMax(40, qRound(res.cardW / 1.68)));
            res.headerH = hdrH;
            return res;
        };

        const int baseCols = qMin(effectiveCount, preferredThumbMaxCols(availW));
        if (effectiveCount <= baseCols) {
            // 未超过单行上限：始终单行舒展排开（不提前拆行）
            m = evalCols(effectiveCount);
        } else {
            // 超过单行上限：只要行高与卡宽保持舒适可读，严格锁定每行上限不拆分前排（末行由视图居中）
            const auto fixedM = evalCols(baseCols);
            const int fixedHByRows = maxInnerH / fixedM.rows;
            if (fixedHByRows >= 190 && fixedM.cardW >= 200) {
                m = fixedM;
            } else {
                // 超多窗口（17~50+）：放宽列数追求最大单卡可视面积，保住完全无滚动
                const int maxTryCols = qMin(effectiveCount, effectiveCount > 40 ? 10 : 8);
                double bestScore = -1.0;
                bool found = false;
                for (int c = baseCols; c <= maxTryCols; ++c) {
                    const auto cand = evalCols(c);
                    const int wByCols = qMin(maxCardW, maxInnerW / cand.cols);
                    const int hByRows = maxInnerH / cand.rows;
                    if (found && (wByCols < 110 || hByRows < 80))
                        continue;
                    double score = static_cast<double>(cand.cardW) * static_cast<double>(cand.cardH);
                    if (cand.cols >= cand.rows)
                        score *= 1.04;
                    if (score > bestScore) {
                        bestScore = score;
                        m = cand;
                        found = true;
                    }
                }
                if (!found) {
                    m = fixedM;
                }
            }
        }

        m.listW = m.cols * m.cardW;
        m.listH = m.rows * m.cardH;
        m.panelW = qMin(availW, m.listW + marginLR * 2);
        m.panelH = qMin(availH, chromeH + m.listH);
        return m;
    }

    /// 计算末行水平居中网格中单个条目的局部矩形（前排严格保持固定列宽与横坐标不抖动）
    inline QRect computeCenteredGridItemRect(int index, int count, int cols, int cellW, int cellH) {
        if (index < 0 || index >= count || cols <= 0 || cellW <= 0 || cellH <= 0)
            return {};
        const int totalRows = (count + cols - 1) / cols;
        const int row = index / cols;
        const int col = index % cols;
        int xOffset = 0;
        if (totalRows > 1 && row == totalRows - 1) {
            const int itemsInLastRow = count - (totalRows - 1) * cols;
            if (itemsInLastRow > 0 && itemsInLastRow < cols) {
                xOffset = ((cols - itemsInLastRow) * cellW) / 2;
            }
        }
        return QRect(xOffset + col * cellW, row * cellH, cellW, cellH);
    }

    /// 末行居中网格下按「视觉中心 X 最近」计算 ↑ / ↓ 方向键目标索引
    inline int findVerticalNeighborRow(int cur, int count, int cols, int cellW, int cellH, bool down) {
        if (count <= 0 || cols <= 0)
            return 0;
        const int safeCur = qBound(0, cur, count - 1);
        const int totalRows = (count + cols - 1) / cols;
        if (totalRows <= 1)
            return safeCur;

        const int curRow = safeCur / cols;
        const int targetRow = (curRow + (down ? 1 : -1) + totalRows) % totalRows;
        const int curCenterX = computeCenteredGridItemRect(safeCur, count, cols, cellW, cellH).center().x();

        const int startIdx = targetRow * cols;
        const int endIdx = qMin(count, startIdx + cols);
        int bestIdx = startIdx;
        int bestDist = INT_MAX;
        for (int i = startIdx; i < endIdx; ++i) {
            const int cx = computeCenteredGridItemRect(i, count, cols, cellW, cellH).center().x();
            const int dist = qAbs(cx - curCenterX);
            if (dist < bestDist) {
                bestDist = dist;
                bestIdx = i;
            }
        }
        return bestIdx;
    }

    struct TaskbarOrderEntry {
        QString appId;   // 规范化（去除 "Appid:" 前缀、'/'→'\\'、全小写）
        QString exeName; // 若 appId 以 .exe 结尾，则为不含扩展名的小写基础名
        QString label;   // 按钮无障碍名称（全小写）
        int rank = 0;    // 从左到右（竖排从上到下）序号
    };

    /// 规范化 Windows 11/10 任务栏按钮 AutomationId（去除 "Appid:" 前缀、斜杠统一为反斜杠、小写）
    inline QString normalizeTaskbarAppId(const QString& raw) {
        QString s = raw.trimmed();
        if (s.startsWith(QStringLiteral("appid:"), Qt::CaseInsensitive)) {
            s = s.mid(6).trimmed();
        }
        s.replace(QLatin1Char('/'), QLatin1Char('\\'));
        return s.toLower();
    }

    /// 若规范化 appId 以 .exe 结尾，提取小写基础文件名（不含扩展名）
    inline QString extractExeNameFromAppId(const QString& normalizedAppId) {
        if (!normalizedAppId.endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive))
            return {};
        return extractExeBaseName(normalizedAppId).toLower();
    }

    /// 剥离任务栏分组按钮的窗口数量后缀（中英文：" - 3 个运行窗口" / " - 2 running windows"）
    inline QString stripTaskbarWindowCountSuffix(const QString& label) {
        static const QRegularExpression kSuffix(
            QStringLiteral(R"(\s*[-–—]\s*\d+\s*(?:running\s+windows?|个运行窗口)\s*$)"),
            QRegularExpression::CaseInsensitiveOption
        );
        QString s = label;
        s.remove(kSuffix);
        return s.trimmed().toLower();
    }

    /// 按 4 级优先级匹配窗口对应的任务栏序号：AUMID → 完整路径 → exe 名 → 按钮标题
    inline int matchTaskbarRank(
        const QList<TaskbarOrderEntry>& entries,
        const QString& aumid,
        const QString& exePath,
        const QString& appName,
        const QString& title
    ) {
        if (entries.isEmpty())
            return INT_MAX;

        const QString aumidL = aumid.trimmed().toLower();
        QString exeL = exePath.trimmed().toLower();
        exeL.replace(QLatin1Char('/'), QLatin1Char('\\'));
        const QString appL = appName.trimmed().toLower();
        const QString titleL = title.trimmed().toLower();

        auto pickBestByTitle = [&](const QList<const TaskbarOrderEntry*>& matches) -> int {
            if (matches.size() == 1 || titleL.isEmpty())
                return matches.first()->rank;

            const TaskbarOrderEntry* best = matches.first();
            int bestScore = -1;
            for (const TaskbarOrderEntry* e : matches) {
                if (e->label.isEmpty())
                    continue;
                const QString cleanLabel = stripTaskbarWindowCountSuffix(e->label);
                if (cleanLabel.size() < 2)
                    continue;
                int score = -1;
                if (cleanLabel == titleL) {
                    score = 100000 + static_cast<int>(cleanLabel.size());
                } else if (titleL.contains(cleanLabel) || cleanLabel.contains(titleL)) {
                    score = static_cast<int>(qMin(cleanLabel.size(), titleL.size()));
                }
                if (score > bestScore) {
                    bestScore = score;
                    best = e;
                }
            }
            return best->rank;
        };

        QList<const TaskbarOrderEntry*> matches;

        // 1. 精确 AUMID 匹配（若任务栏未合并存在多个同 Appid 按钮，按标题细分精确 rank）
        if (!aumidL.isEmpty()) {
            for (const auto& e : entries) {
                if (!e.appId.isEmpty() && e.appId == aumidL)
                    matches.append(&e);
            }
            if (!matches.isEmpty())
                return pickBestByTitle(matches);
        }

        // 2. 完整可执行路径匹配（兼容 Windows KnownFolder {GUID}\... 格式）
        if (!exeL.isEmpty()) {
            for (const auto& e : entries) {
                if (e.appId.isEmpty())
                    continue;
                if (e.appId == exeL) {
                    matches.append(&e);
                } else if (e.appId.startsWith(QLatin1Char('{'))) {
                    const qsizetype braceEnd = e.appId.indexOf(QStringLiteral("}\\"));
                    if (braceEnd > 0) {
                        const QString suffix = e.appId.mid(braceEnd + 1); // 以 '\' 开头
                        if (!suffix.isEmpty() && exeL.endsWith(suffix))
                            matches.append(&e);
                    }
                }
            }
            if (!matches.isEmpty())
                return pickBestByTitle(matches);
        }

        // 3. 可执行文件基础名匹配
        if (!appL.isEmpty()) {
            const QString dotApp = QLatin1Char('.') + appL + QLatin1Char('_');
            const QString appDot = appL + QLatin1Char('.');
            const QString tailExe = QLatin1Char('\\') + appL + QStringLiteral(".exe");
            for (const auto& e : entries) {
                if (e.exeName == appL ||
                    e.appId == appL ||
                    e.appId.startsWith(appDot) ||
                    e.appId.contains(dotApp) ||
                    e.appId.endsWith(tailExe)) {
                    matches.append(&e);
                }
            }
            if (!matches.isEmpty())
                return pickBestByTitle(matches);
        }

        // 4. 任务栏按钮标题兜底匹配（长度 >= 2，防单字误命中）
        if (!titleL.isEmpty()) {
            for (const auto& e : entries) {
                if (e.label.isEmpty())
                    continue;
                const QString cleanLabel = stripTaskbarWindowCountSuffix(e.label);
                if (cleanLabel.size() >= 2 && (titleL.contains(cleanLabel) || cleanLabel.contains(titleL)))
                    return e.rank;
            }
        }

        return INT_MAX;
    }

    struct WindowSortKey {
        int originalIndex = 0;
        QString groupKey;
        int taskbarRank = INT_MAX;
        quint64 appFirstSeen = 0;
        quint64 winFirstSeen = 0;
    };

    /// 按「任务栏顺序 → 同软件首次出现序 → 组内窗口首次出现序」输出稳定索引排序（空间记忆核心）
    inline QList<int> sortIndicesTaskbarOrder(const QList<WindowSortKey>& keys) {
        QHash<QString, int> groupMinRank;
        QHash<QString, quint64> groupMinAppSeen;
        for (const auto& k : keys) {
            auto rIt = groupMinRank.find(k.groupKey);
            if (rIt == groupMinRank.end())
                groupMinRank.insert(k.groupKey, k.taskbarRank);
            else if (k.taskbarRank < rIt.value())
                rIt.value() = k.taskbarRank;

            auto sIt = groupMinAppSeen.find(k.groupKey);
            if (sIt == groupMinAppSeen.end())
                groupMinAppSeen.insert(k.groupKey, k.appFirstSeen);
            else if (k.appFirstSeen < sIt.value())
                sIt.value() = k.appFirstSeen;
        }

        QList<int> indices;
        indices.reserve(keys.size());
        for (int i = 0; i < keys.size(); ++i)
            indices.append(i);

        std::sort(indices.begin(), indices.end(), [&](int aIdx, int bIdx) {
            const auto& a = keys.at(aIdx);
            const auto& b = keys.at(bIdx);
            const int rankA = groupMinRank.value(a.groupKey, INT_MAX);
            const int rankB = groupMinRank.value(b.groupKey, INT_MAX);
            if (rankA != rankB) return rankA < rankB;
            const quint64 seenA = groupMinAppSeen.value(a.groupKey, 0);
            const quint64 seenB = groupMinAppSeen.value(b.groupKey, 0);
            if (seenA != seenB) return seenA < seenB;
            if (a.groupKey != b.groupKey) return a.groupKey < b.groupKey;
            if (a.taskbarRank != b.taskbarRank) return a.taskbarRank < b.taskbarRank;
            if (a.winFirstSeen != b.winFirstSeen) return a.winFirstSeen < b.winFirstSeen;
            return a.originalIndex < b.originalIndex;
        });
        return indices;
    }

    /// 固定排序下呼出时自动将选中框落到「上一个活跃窗口」所在的卡片位置（卡片不动，光标智能落位）
    inline int pickInitialFocusRow(
        const QList<quintptr>& orderedHwnds,
        quintptr foregroundHwnd,
        quintptr mruTopHwnd,
        quintptr mruSecondHwnd
    ) {
        const int n = orderedHwnds.size();
        if (n <= 1)
            return 0;
        if (mruTopHwnd != 0 && mruTopHwnd != foregroundHwnd) {
            const int idx = orderedHwnds.indexOf(mruTopHwnd);
            if (idx >= 0) return idx;
        }
        if (mruSecondHwnd != 0 && mruSecondHwnd != foregroundHwnd) {
            const int idx = orderedHwnds.indexOf(mruSecondHwnd);
            if (idx >= 0) return idx;
        }
        for (int i = 0; i < n; ++i) {
            if (orderedHwnds.at(i) != foregroundHwnd)
                return i;
        }
        return 0;
    }

} // namespace CoreLogic

#endif // WIN_SWITCHER_CORELOGIC_H
