#include "obs-preview-widget.hpp"

#include <graphics/graphics.h>
#include <obs.h>

#include <QHideEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QShowEvent>
#include <QSizePolicy>

#include <algorithm>
#include <cmath>

namespace obs_switcher {

namespace {

constexpr uint32_t kPreviewBackgroundColor = 0xFF14161A;

uint32_t scaledDimension(int logicalPixels, qreal dpr) {
    const double scaled = std::round(static_cast<double>(logicalPixels) *
                                     static_cast<double>(dpr));
    return static_cast<uint32_t>(std::max(1.0, scaled));
}

} // namespace

ObsPreviewWidget::ObsPreviewWidget(QWidget *parent) : QWidget(parent) {
    setAttribute(Qt::WA_PaintOnScreen, true);
    setAttribute(Qt::WA_StaticContents, true);
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAttribute(Qt::WA_NativeWindow, true);
    setUpdatesEnabled(false);

    setMinimumSize(128, 72);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    setCursor(Qt::PointingHandCursor);
}

ObsPreviewWidget::~ObsPreviewWidget() {
    shutdownDisplay();
}

QSize ObsPreviewWidget::sizeHint() const {
    return QSize(240, 135);
}

int ObsPreviewWidget::heightForWidth(int width) const {
    return std::max(72, (width * 9) / 16);
}

void ObsPreviewWidget::setSourceByName(const QString &sourceName) {
    const QString trimmed = sourceName.trimmed();
    if (trimmed.isEmpty() || shuttingDown_ || !obs_initialized()) {
        clearSource();
        return;
    }

    // Skip redundant re-attachment if the same source is already alive and attached.
    if (trimmed == currentSourceName_) {
        obs_source_t *existing = nullptr;
        {
            std::lock_guard<std::mutex> lock(sourceMutex_);
            if (weakSource_) {
                existing = obs_weak_source_get_source(weakSource_);
            }
        }
        if (existing) {
            obs_source_release(existing);
            return;
        }
    }

    const QByteArray utf8 = trimmed.toUtf8();
    obs_source_t *newSource = obs_get_source_by_name(utf8.constData());
    obs_weak_source_t *newWeak = nullptr;
    if (newSource) {
        newWeak = obs_source_get_weak_source(newSource);
        if (newWeak) {
            obs_source_inc_showing(newSource);
        }
        obs_source_release(newSource);
    }

    obs_weak_source_t *oldWeak = nullptr;
    bool oldShowing = false;
    {
        std::lock_guard<std::mutex> lock(sourceMutex_);
        oldWeak = weakSource_;
        oldShowing = showingIncremented_;
        weakSource_ = newWeak;
        showingIncremented_ = (newWeak != nullptr);
    }

    currentSourceName_ = (newWeak != nullptr) ? trimmed : QString();

    if (oldWeak) {
        if (oldShowing && obs_initialized()) {
            obs_source_t *oldSource = obs_weak_source_get_source(oldWeak);
            if (oldSource) {
                obs_source_dec_showing(oldSource);
                obs_source_release(oldSource);
            }
        }
        obs_weak_source_release(oldWeak);
    }
}

void ObsPreviewWidget::clearSource() {
    obs_weak_source_t *oldWeak = nullptr;
    bool oldShowing = false;
    {
        std::lock_guard<std::mutex> lock(sourceMutex_);
        oldWeak = weakSource_;
        oldShowing = showingIncremented_;
        weakSource_ = nullptr;
        showingIncremented_ = false;
    }

    currentSourceName_.clear();

    if (oldWeak) {
        if (oldShowing && obs_initialized()) {
            obs_source_t *oldSource = obs_weak_source_get_source(oldWeak);
            if (oldSource) {
                obs_source_dec_showing(oldSource);
                obs_source_release(oldSource);
            }
        }
        obs_weak_source_release(oldWeak);
    }
}

void ObsPreviewWidget::ensureDisplay() {
    if (display_ || shuttingDown_ || !isVisible() || !obs_initialized()) {
        return;
    }
    if (width() <= 0 || height() <= 0) {
        return;
    }

    const qreal dpr = devicePixelRatioF();
    gs_init_data initData{};
    initData.cx = scaledDimension(width(), dpr);
    initData.cy = scaledDimension(height(), dpr);
    initData.format = GS_BGRA;
    initData.zsformat = GS_ZS_NONE;
    initData.num_backbuffers = 1;

#ifdef _WIN32
    initData.window.hwnd = reinterpret_cast<void *>(winId());
#elif defined(__APPLE__)
    initData.window.view = reinterpret_cast<id>(winId());
#else
    initData.window.id = static_cast<uint32_t>(winId());
#endif

    display_ = obs_display_create(&initData, kPreviewBackgroundColor);
    if (display_) {
        obs_display_add_draw_callback(display_, &ObsPreviewWidget::drawCallback, this);
    }
}

void ObsPreviewWidget::destroyDisplay() {
    if (!display_) {
        return;
    }
    obs_display_remove_draw_callback(display_, &ObsPreviewWidget::drawCallback, this);
    obs_display_destroy(display_);
    display_ = nullptr;
}

void ObsPreviewWidget::shutdownDisplay() {
    shuttingDown_ = true;
    destroyDisplay();
    clearSource();
}

void ObsPreviewWidget::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    ensureDisplay();
}

void ObsPreviewWidget::hideEvent(QHideEvent *event) {
    QWidget::hideEvent(event);
    destroyDisplay();
}

void ObsPreviewWidget::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    if (shuttingDown_ || !isVisible() || width() <= 0 || height() <= 0) {
        return;
    }
    if (!display_) {
        ensureDisplay();
        return;
    }
    const qreal dpr = devicePixelRatioF();
    obs_display_resize(display_,
                       scaledDimension(width(), dpr),
                       scaledDimension(height(), dpr));
}

void ObsPreviewWidget::paintEvent(QPaintEvent *event) {
    (void)event;
}

void ObsPreviewWidget::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        emit clicked();
    }
    QWidget::mousePressEvent(event);
}

void ObsPreviewWidget::mouseDoubleClickEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        emit doubleClicked();
    }
    QWidget::mouseDoubleClickEvent(event);
}

void ObsPreviewWidget::drawCallback(void *data, uint32_t cx, uint32_t cy) {
    auto *self = static_cast<ObsPreviewWidget *>(data);
    if (!self || cx == 0 || cy == 0) {
        return;
    }

    obs_source_t *source = nullptr;
    {
        std::lock_guard<std::mutex> lock(self->sourceMutex_);
        if (self->weakSource_) {
            source = obs_weak_source_get_source(self->weakSource_);
        }
    }

    if (!source) {
        return;
    }

    const uint32_t sourceWidth = obs_source_get_width(source);
    const uint32_t sourceHeight = obs_source_get_height(source);

    if (sourceWidth > 0 && sourceHeight > 0) {
        const double srcAspect =
            static_cast<double>(sourceWidth) / static_cast<double>(sourceHeight);
        const double dstAspect =
            static_cast<double>(cx) / static_cast<double>(cy);

        int vpWidth = static_cast<int>(cx);
        int vpHeight = static_cast<int>(cy);
        int vpX = 0;
        int vpY = 0;

        if (dstAspect > srcAspect) {
            vpWidth = std::max(
                1, static_cast<int>(std::lround(static_cast<double>(cy) * srcAspect)));
            vpX = (static_cast<int>(cx) - vpWidth) / 2;
        } else {
            vpHeight = std::max(
                1, static_cast<int>(std::lround(static_cast<double>(cx) / srcAspect)));
            vpY = (static_cast<int>(cy) - vpHeight) / 2;
        }

        gs_viewport_push();
        gs_projection_push();
        gs_ortho(0.0f, static_cast<float>(sourceWidth),
                 0.0f, static_cast<float>(sourceHeight),
                 -100.0f, 100.0f);
        gs_set_viewport(vpX, vpY, vpWidth, vpHeight);

        obs_source_video_render(source);

        gs_projection_pop();
        gs_viewport_pop();
    }

    obs_source_release(source);
}

} // namespace obs_switcher
