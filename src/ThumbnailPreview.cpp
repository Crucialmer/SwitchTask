#include "ThumbnailPreview.h"
#include "utils/Util.h"
#include "utils/Theme.h"
#include "utils/setWindowBlur.h"
#include <QPainter>
#include <QResizeEvent>
#include <QShowEvent>
#include <QHideEvent>
#include <QMouseEvent>
#include <QEnterEvent>
#include <QEvent>
#include <QEasingCurve>
#include <QVariantAnimation>
#include <QApplication>
#include <QDebug>
#include <QTimer>

// ============================================================================
// ThumbnailPopupWidget: 方案 1 macOS 26 Liquid Glass 悬浮微型卡片（Floating Preview Island）
// ============================================================================

ThumbnailPopupWidget::ThumbnailPopupWidget(QWidget* parent)
    : QWidget(parent, Qt::ToolTip | Qt::FramelessWindowHint) {
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setWindowTitle("SwitchTask Preview");
    setCursor(Qt::PointingHandCursor);

    HWND hwnd = (HWND)winId();
    if (hwnd) {
        LONG_PTR exStyle = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
        SetWindowLongPtr(hwnd, GWL_EXSTYLE, exStyle | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW);
        Util::setWindowRoundCorner(hwnd);
    }

    m_posAnim = new QPropertyAnimation(this, "geometry", this);
    m_posAnim->setDuration(110);
    m_posAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_posAnim, &QPropertyAnimation::valueChanged, this, [this](const QVariant&) {
        updateThumbnailProperties();
    });

    m_hoverAnim = new QVariantAnimation(this);
    m_hoverAnim->setDuration(140);
    m_hoverAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_hoverAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_hoverProgress = v.toReal();
        update();
    });

    m_nudgeTimer = new QTimer(this);
    m_nudgeTimer->setSingleShot(true);
    connect(m_nudgeTimer, &QTimer::timeout, this, [this] {
        if (!m_targetHwnd || !m_hThumbnail || !IsWindow(m_targetHwnd)) return;
        Util::nudgeWindowRendering(m_targetHwnd);
        updateThumbnailProperties(true);
        if (m_nudgeStep == 0) {
            m_nudgeStep = 1;
            m_nudgeTimer->start(70); // 首轮 50ms + 70ms = 120ms 复核脉冲
        }
    });

    applyTheme();
}

ThumbnailPopupWidget::~ThumbnailPopupWidget() {
    releaseThumbnail();
}

void ThumbnailPopupWidget::applyTheme() {
    m_isDark = Theme::isSwitcherDark();
    m_transparent = Theme::isTransparencyEnabled();
    if (HWND hwnd = hWnd()) {
        setWindowBlur(hwnd, m_transparent);
        applyWindowContinuousRegion(hwnd, QRectF(rect()), 18.0, devicePixelRatioF(), m_transparent);
    }
    update();
}

void ThumbnailPopupWidget::releaseThumbnail() {
    if (m_nudgeTimer) m_nudgeTimer->stop();
    m_nudgeStep = 0;
    m_hasLastDestRect = false;
    if (m_hThumbnail) {
        DwmUnregisterThumbnail(m_hThumbnail);
        m_hThumbnail = nullptr;
    }
}

void ThumbnailPopupWidget::scheduleRenderNudge(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return;
    Util::nudgeWindowRendering(hwnd);
    if (m_nudgeTimer) {
        m_nudgeStep = 0;
        m_nudgeTimer->start(50);
    }
}

QSize ThumbnailPopupWidget::querySourceSize() const {
    if (!m_targetHwnd || !IsWindow(m_targetHwnd)) return {};

    if (m_hThumbnail) {
        SIZE srcSize = {0, 0};
        if (SUCCEEDED(DwmQueryThumbnailSourceSize(m_hThumbnail, &srcSize)) && srcSize.cx > 0 && srcSize.cy > 0) {
            const RECT rcSrc = Util::computeThumbnailSourceRect(m_targetHwnd, srcSize);
            return {static_cast<int>(rcSrc.right - rcSrc.left), static_cast<int>(rcSrc.bottom - rcSrc.top)};
        }
    }

    RECT rc;
    if (GetWindowRect(m_targetHwnd, &rc)) {
        const SIZE fallbackSize{rc.right - rc.left, rc.bottom - rc.top};
        const RECT rcSrc = Util::computeThumbnailSourceRect(m_targetHwnd, fallbackSize);
        int w = static_cast<int>(rcSrc.right - rcSrc.left);
        int h = static_cast<int>(rcSrc.bottom - rcSrc.top);
        if (w > 0 && h > 0) return {w, h};
    }
    return {};
}

void ThumbnailPopupWidget::showForWindow(HWND targetHwnd, const QRect& iconGlobalRect, QScreen* screen) {
    if (!targetHwnd || !IsWindow(targetHwnd)) {
        hidePopup();
        return;
    }

    m_lastIconGlobalRect = iconGlobalRect;
    m_targetScreen = screen ? screen : QGuiApplication::primaryScreen();

    const bool windowChanged = (m_targetHwnd != targetHwnd);
    if (windowChanged) {
        releaseThumbnail();
        m_targetHwnd = targetHwnd;
    }

    // 先确保注册了 DWM 缩略图，以便 updatePopupGeometry() 中的 querySourceSize() 立即获取 DWM 真实源尺寸
    if (!m_hThumbnail && m_targetHwnd && IsWindow(m_targetHwnd)) {
        HRESULT hr = DwmRegisterThumbnail(hWnd(), m_targetHwnd, &m_hThumbnail);
        qInfo() << "Popup DwmRegisterThumbnail:" << Qt::hex << hr << "dest:" << hWnd() << "src:" << m_targetHwnd;
        scheduleRenderNudge(m_targetHwnd);
    }

    updatePopupGeometry(iconGlobalRect, m_targetScreen);

    if (!isVisible()) {
        show();
        HWND hwnd = (HWND)winId();
        if (hwnd) {
            SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW | SWP_NOACTIVATE);
        }
    }

    updateThumbnailProperties(true);
    update();
}

void ThumbnailPopupWidget::setTargetWindow(HWND targetHwnd) {
    if (m_targetHwnd == targetHwnd) return;
    releaseThumbnail();
    m_targetHwnd = targetHwnd;

    if (isVisible() && m_targetScreen) {
        if (m_targetHwnd && IsWindow(m_targetHwnd)) {
            HRESULT hr = DwmRegisterThumbnail(hWnd(), m_targetHwnd, &m_hThumbnail);
            qInfo() << "Popup DwmRegisterThumbnail:" << Qt::hex << hr << "dest:" << hWnd() << "src:" << m_targetHwnd;
            scheduleRenderNudge(m_targetHwnd);
        }
        updatePopupGeometry(m_lastIconGlobalRect, m_targetScreen);
        updateThumbnailProperties(true);
        update();
    }
}

void ThumbnailPopupWidget::hidePopup() {
    if (m_posAnim) m_posAnim->stop();
    if (m_hoverAnim) m_hoverAnim->stop();
    m_hovered = false;
    m_hoverProgress = 0.0;
    hide();
    releaseThumbnail();
    m_targetHwnd = nullptr;
}

void ThumbnailPopupWidget::updateThumbnailProperties(bool force) {
    if (!m_hThumbnail || !m_targetHwnd || !IsWindow(m_targetHwnd) || !isVisible()) {
        return;
    }

    SIZE srcSize = {0, 0};
    if (FAILED(DwmQueryThumbnailSourceSize(m_hThumbnail, &srcSize)) || srcSize.cx <= 0 || srcSize.cy <= 0) {
        RECT rc;
        if (GetWindowRect(m_targetHwnd, &rc)) {
            srcSize.cx = rc.right - rc.left;
            srcSize.cy = rc.bottom - rc.top;
        }
    }

    const RECT rcSource = Util::computeThumbnailSourceRect(m_targetHwnd, srcSize);
    const LONG srcW = rcSource.right - rcSource.left;
    const LONG srcH = rcSource.bottom - rcSource.top;

    // 10px 留白与外圆角 r=18 + 内井 r=10 同心呼应
    QRect contentRect = rect().adjusted(10, 10, -10, -10);
    if (contentRect.width() <= 0 || contentRect.height() <= 0) return;

    QRect fitRect = contentRect;
    if (srcW > 0 && srcH > 0) {
        double aspect = static_cast<double>(srcW) / static_cast<double>(srcH);
        int targetW = contentRect.width();
        int targetH = qRound(targetW / aspect);
        if (targetH > contentRect.height()) {
            targetH = contentRect.height();
            targetW = qRound(targetH * aspect);
        }
        int x = contentRect.left() + (contentRect.width() - targetW) / 2;
        int y = contentRect.top() + (contentRect.height() - targetH) / 2;
        fitRect = QRect(x, y, targetW, targetH);
    }
    m_lastFitRect = fitRect;

    // Per-Monitor V2 物理像素坐标映射（使用排他式 right/bottom：left + width / top + height，消除 QRect::right() -1px 偏移）
    const qreal dpr = devicePixelRatioF();
    RECT rcDest;
    rcDest.left   = qRound(fitRect.left() * dpr);
    rcDest.top    = qRound(fitRect.top() * dpr);
    rcDest.right  = qRound((fitRect.left() + fitRect.width()) * dpr);
    rcDest.bottom = qRound((fitRect.top() + fitRect.height()) * dpr);

    if (rcDest.right <= rcDest.left || rcDest.bottom <= rcDest.top) return;
    if (!force && m_hasLastDestRect &&
        m_lastDestRect.left == rcDest.left && m_lastDestRect.top == rcDest.top &&
        m_lastDestRect.right == rcDest.right && m_lastDestRect.bottom == rcDest.bottom) {
        return; // 去重：m_posAnim 与 resizeEvent 同帧触发时免重复 DWM IPC
    }
    m_lastDestRect = rcDest;
    m_hasLastDestRect = true;

    DWM_THUMBNAIL_PROPERTIES props = {};
    props.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_OPACITY;
    props.rcDestination = rcDest;
    props.opacity = 255;
    props.fVisible = TRUE;
    if (srcW > 0 && srcH > 0) {
        props.dwFlags |= DWM_TNP_RECTSOURCE;
        props.rcSource = rcSource;
    }

    DwmUpdateThumbnailProperties(m_hThumbnail, &props);
}

void ThumbnailPopupWidget::updatePopupGeometry(const QRect& iconGlobalRect, QScreen* screen) {
    if (!screen) screen = QGuiApplication::primaryScreen();
    if (!screen) return;

    const QRect avail = screen->availableGeometry();
    const int kMaxW = qBound(420, qRound(avail.width() * 0.35), 2400);
    const int kMaxH = qBound(260, qRound(avail.height() * 0.35), 1500);
    const int kMinW = qRound(kMaxW * 0.45);
    const int kMinH = qRound(kMaxH * 0.45);
    constexpr int kPadding = 20;

    QSize srcSize = querySourceSize();
    int cardW = kMaxW;
    int cardH = kMaxH;

    if (srcSize.width() > 0 && srcSize.height() > 0) {
        double aspect = static_cast<double>(srcSize.width()) / static_cast<double>(srcSize.height());
        int availW = kMaxW - kPadding;
        int availH = kMaxH - kPadding;
        int fitW = availW;
        int fitH = qRound(fitW / aspect);
        if (fitH > availH) {
            fitH = availH;
            fitW = qRound(fitH * aspect);
        }
        cardW = qBound(kMinW, fitW + kPadding, kMaxW);
        cardH = qBound(kMinH, fitH + kPadding, kMaxH);
    }

    const int iconCenterX = iconGlobalRect.center().x();
    int x = iconCenterX - cardW / 2;
    int y = iconGlobalRect.top() - cardH - 12;

    if (x < avail.left() + 8) x = avail.left() + 8;
    if (x + cardW > avail.right() - 8) x = avail.right() - 8 - cardW;
    if (y < avail.top() + 8) {
        // 向下翻转时跳过底部居中任务标题区（约 44px）并夹取屏幕底边
        y = iconGlobalRect.bottom() + 44;
        if (y + cardH > avail.bottom() - 8)
            y = avail.bottom() - 8 - cardH;
        y = qMax(avail.top() + 8, y);
    }

    QRect targetGeo(x, y, cardW, cardH);

    if (isVisible() && !Theme::isReduceMotionEnabled()) {
        m_posAnim->stop();
        m_posAnim->setStartValue(geometry());
        m_posAnim->setEndValue(targetGeo);
        m_posAnim->start();
    } else {
        if (m_posAnim) m_posAnim->stop();
        setGeometry(targetGeo);
    }
}

bool ThumbnailPopupWidget::event(QEvent* event) {
    if (event->type() == QEvent::DevicePixelRatioChange) {
        applyWindowContinuousRegion(hWnd(), QRectF(rect()), 18.0, devicePixelRatioF(), m_transparent);
        updateThumbnailProperties(true);
    }
    return QWidget::event(event);
}

void ThumbnailPopupWidget::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    setWindowBlur(hWnd(), m_transparent);
    applyWindowContinuousRegion(hWnd(), QRectF(rect()), 18.0, devicePixelRatioF(), m_transparent);
}

void ThumbnailPopupWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    applyWindowContinuousRegion(hWnd(), QRectF(rect()), 18.0, devicePixelRatioF(), m_transparent);
    updateThumbnailProperties();
}

void ThumbnailPopupWidget::hideEvent(QHideEvent* event) {
    QWidget::hideEvent(event);
    releaseThumbnail();
}

void ThumbnailPopupWidget::setHovered(bool hovered) {
    if (m_hovered == hovered) return;
    m_hovered = hovered;
    if (m_hoverAnim && isVisible() && !Theme::isReduceMotionEnabled()) {
        m_hoverAnim->stop();
        m_hoverAnim->setStartValue(m_hoverProgress);
        m_hoverAnim->setEndValue(m_hovered ? 1.0 : 0.0);
        m_hoverAnim->start();
    } else {
        if (m_hoverAnim) m_hoverAnim->stop();
        m_hoverProgress = m_hovered ? 1.0 : 0.0;
        update();
    }
}

void ThumbnailPopupWidget::enterEvent(QEnterEvent* event) {
    QWidget::enterEvent(event);
    setHovered(true);
}

void ThumbnailPopupWidget::leaveEvent(QEvent* event) {
    QWidget::leaveEvent(event);
    setHovered(false);
}

void ThumbnailPopupWidget::mousePressEvent(QMouseEvent* event) {
    if (m_targetHwnd && IsWindow(m_targetHwnd)) {
        if (event->button() == Qt::LeftButton) {
            emit windowActivated(m_targetHwnd);
            event->accept();
            return;
        } else if (event->button() == Qt::MiddleButton) {
            emit windowCloseRequested(m_targetHwnd);
            event->accept();
            return;
        }
    }
    QWidget::mousePressEvent(event);
}

void ThumbnailPopupWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    // macOS 26 Liquid Glass 外壳（r=18 连续超椭圆）+ 同心内凹光学井（r=10，18 - 8 = 10 严格同心）
    Theme::paintLiquidGlassSurface(painter, QRectF(rect()), 18.0, m_isDark, m_transparent);
    Theme::paintLiquidGlassStageWell(painter, QRectF(rect()).adjusted(8.0, 8.0, -8.0, -8.0), 10.0, m_hoverProgress, m_isDark);

    // 若缩略图尚未就绪（如窗口不可见或最小化），优雅居中提示
    if (!m_hThumbnail || !m_targetHwnd || !IsWindow(m_targetHwnd)) {
        painter.setPen(Theme::stageEmptyText(m_isDark));
        QFont f = painter.font();
        f.setPointSize(9);
        painter.setFont(f);
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("窗口已最小化或暂无画面"));
    }
}
