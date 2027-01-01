#include "utils/setWindowBlur.h"
#include "utils/Util.h"
#include <QPainterPath>
#include <QPolygonF>
#include <QtMath>
#include <vector>

void setWindowBlur(HWND hWnd, bool enable) {
    if (!hWnd || !IsWindow(hWnd)) return;
    // 采用 SetWindowCompositionAttribute(ACCENT_ENABLE_BLURBEHIND) 磨砂模糊；
    // 当系统关闭「透明效果」时切换至 ACCENT_DISABLED，避免实体底色下仍叠加强制模糊。
    HMODULE hUser = GetModuleHandleW(L"user32.dll");
    if (hUser) {
        auto setWindowCompositionAttribute = (pfnSetWindowCompositionAttribute) GetProcAddress(hUser, "SetWindowCompositionAttribute");
        if (setWindowCompositionAttribute) {
            ACCENT_POLICY accent = {enable ? ACCENT_ENABLE_BLURBEHIND : ACCENT_DISABLED, 0, 0, 0};
            WINDOWCOMPOSITIONATTRIBDATA data;
            data.Attrib = WCA_ACCENT_POLICY;
            data.pvData = &accent;
            data.cbData = sizeof(accent);
            setWindowCompositionAttribute(hWnd, &data);
        }
    }
}

void applyWindowContinuousRegion(HWND hWnd, const QRectF& logicalRect, qreal logicalRadius, qreal dpr, bool enableClip) {
    if (!hWnd || !IsWindow(hWnd)) return;
    if (!enableClip || logicalRect.width() <= 2.0 || logicalRect.height() <= 2.0) {
        SetWindowRgn(hWnd, nullptr, TRUE);
        return;
    }

    const qreal scale = qMax<qreal>(1.0, dpr);
    const qreal w = logicalRect.width() * scale;
    const qreal h = logicalRect.height() * scale;
    const qreal halfMin = qMin(w, h) * 0.5;
    const qreal r = qBound<qreal>(0.0, logicalRadius * scale, halfMin);

    std::vector<POINT> pts;
    if (r <= 0.0) {
        pts = {
            POINT{0, 0},
            POINT{qRound(w), 0},
            POINT{qRound(w), qRound(h)},
            POINT{0, qRound(h)}
        };
    } else {
        // 与 Util::continuousRoundedRectPath 完全一致的 Apple continuous corner 参数（e=1.20r, k=0.32e）
        // 直接按每角 24 段高精度采样三次贝塞尔曲线，消除 100%~400% DPI 下 toFillPolygon 折线棱角
        const qreal e = qMin(r * 1.20, halfMin);
        const qreal k = e * 0.32;
        constexpr int kCornerSteps = 24;
        pts.reserve(static_cast<size_t>((kCornerSteps + 1) * 4));

        auto sampleCubic = [&](QPointF p0, QPointF p1, QPointF p2, QPointF p3) {
            for (int i = 0; i <= kCornerSteps; ++i) {
                const qreal t = static_cast<qreal>(i) / kCornerSteps;
                const qreal mt = 1.0 - t;
                const qreal x = mt * mt * mt * p0.x() + 3.0 * mt * mt * t * p1.x()
                              + 3.0 * mt * t * t * p2.x() + t * t * t * p3.x();
                const qreal y = mt * mt * mt * p0.y() + 3.0 * mt * mt * t * p1.y()
                              + 3.0 * mt * t * t * p2.y() + t * t * t * p3.y();
                const POINT pt{qRound(x), qRound(y)};
                if (pts.empty() || pts.back().x != pt.x || pts.back().y != pt.y)
                    pts.push_back(pt);
            }
        };

        sampleCubic({w - e, 0.0}, {w - k, 0.0}, {w, k}, {w, e});         // 右上
        sampleCubic({w, h - e}, {w, h - k}, {w - k, h}, {w - e, h});     // 右下
        sampleCubic({e, h}, {k, h}, {0.0, h - k}, {0.0, h - e});         // 左下
        sampleCubic({0.0, e}, {0.0, k}, {k, 0.0}, {e, 0.0});             // 左上
    }

    if (pts.size() < 3) return;

    HRGN rgn = CreatePolygonRgn(pts.data(), static_cast<int>(pts.size()), WINDING);
    if (!rgn) return;

    // SetWindowRgn 成功后系统接管 rgn 所有权；失败时必须自行释放防止 GDI 句柄泄漏
    if (!SetWindowRgn(hWnd, rgn, TRUE)) {
        DeleteObject(rgn);
    }
}

