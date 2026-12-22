#pragma once

#include <QString>
#include <QWidget>

#include <cstdint>
#include <mutex>

struct obs_display;
struct obs_weak_source;
using obs_display_t = struct obs_display;
using obs_weak_source_t = struct obs_weak_source;

class QHideEvent;
class QMouseEvent;
class QPaintEngine;
class QPaintEvent;
class QResizeEvent;
class QShowEvent;

namespace obs_switcher {

// Native OBS Studio live video preview widget backed by obs_display_t.
// Renders any OBS scene or source with aspect-ratio-preserving letterboxing
// on the OBS graphics thread, while keeping hidden sources active via
// balanced obs_source_inc_showing / obs_source_dec_showing refcounts.
class ObsPreviewWidget : public QWidget {
    Q_OBJECT

public:
    explicit ObsPreviewWidget(QWidget *parent = nullptr);
    ~ObsPreviewWidget() override;

    QPaintEngine *paintEngine() const override { return nullptr; }
    QSize sizeHint() const override;
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override;

    QString sourceName() const { return currentSourceName_; }

public slots:
    void setSourceByName(const QString &sourceName);
    void clearSource();
    void destroyDisplay();
    void shutdownDisplay();

signals:
    void clicked();
    void doubleClicked();

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    void ensureDisplay();
    static void drawCallback(void *data, uint32_t cx, uint32_t cy);

    obs_display_t *display_ = nullptr;
    mutable std::mutex sourceMutex_;
    obs_weak_source_t *weakSource_ = nullptr;
    bool showingIncremented_ = false;
    bool shuttingDown_ = false;
    QString currentSourceName_;
};

} // namespace obs_switcher
