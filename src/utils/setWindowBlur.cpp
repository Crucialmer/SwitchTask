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
    const QRectF physRect(0.0, 0.0, logicalRect.width() * scale, logicalRect.height() * scale);
    const QPainterPath path = Util::continuousRoundedRectPath(physRect, logicalRadius * scale);
    const QPolygonF poly = path.toFillPolygon();
    if (poly.size() < 3) return;

    std::vector<POINT> pts;
    pts.reserve(static_cast<size_t>(poly.size()));
    for (const QPointF& pt : poly) {
        pts.push_back(POINT{qRound(pt.x()), qRound(pt.y())});
    }

    HRGN rgn = CreatePolygonRgn(pts.data(), static_cast<int>(pts.size()), WINDING);
    if (!rgn) return;

    // SetWindowRgn 成功后系统接管 rgn 所有权；失败时必须自行释放防止 GDI 句柄泄漏
    if (!SetWindowRgn(hWnd, rgn, TRUE)) {
        DeleteObject(rgn);
    }
}

