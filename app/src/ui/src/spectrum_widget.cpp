#include "rabbitstudio/ui/spectrum_widget.hpp"

#include <algorithm>

#include <QLinearGradient>
#include <QPainter>
#include <QTimer>

namespace rabbitstudio {

SpectrumWidget::SpectrumWidget(int bars, QWidget* parent)
    : QWidget(parent), levels_(static_cast<std::size_t>(std::max(bars, 1)), 0.0f), peaks_(levels_.size(), 0.0f) {
    setObjectName("music-spectrum");
    setAttribute(Qt::WA_OpaquePaintEvent);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFixedHeight(56);
    fall_timer_ = new QTimer(this);
    fall_timer_->setInterval(33);
    connect(fall_timer_, &QTimer::timeout, this, [this] { fall(); });
    fall_timer_->start();
}

void SpectrumWidget::set_levels(const std::vector<float>& levels) {
    const std::size_t count = std::min(levels.size(), levels_.size());
    for (std::size_t i = 0; i < count; ++i) {
        const float value = std::clamp(levels[i], 0.0f, 1.0f);
        levels_[i] = std::max(levels_[i], value);
        peaks_[i] = std::max(peaks_[i], levels_[i]);
    }
    update();
}

void SpectrumWidget::clear() {
    std::fill(levels_.begin(), levels_.end(), 0.0f);
    update();
}

void SpectrumWidget::fall() {
    bool moving = false;
    for (std::size_t i = 0; i < levels_.size(); ++i) {
        if (levels_[i] > 0.0f || peaks_[i] > 0.0f) moving = true;
        levels_[i] = std::max(0.0f, levels_[i] - 0.06f);
        peaks_[i] = std::max(levels_[i], peaks_[i] - 0.015f);
    }
    if (moving) update();
}

void SpectrumWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.fillRect(rect(), QColor(0, 0, 0));

    const int count = static_cast<int>(levels_.size());
    const int gap = 2;
    const int bar_width = std::max(2, (width() - gap * (count + 1)) / count);
    const int usable = height() - 4;

    QLinearGradient gradient(0, height(), 0, 0);
    gradient.setColorAt(0.0, QColor(0, 200, 40));
    gradient.setColorAt(0.6, QColor(230, 220, 0));
    gradient.setColorAt(1.0, QColor(240, 40, 20));

    // Faint dotted grid like the classic analyser.
    painter.setPen(QColor(24, 36, 24));
    for (int y = height() - 2; y > 0; y -= 4) painter.drawLine(0, y, width(), y);

    for (int i = 0; i < count; ++i) {
        const int x = gap + i * (bar_width + gap);
        const int bar = static_cast<int>(levels_[static_cast<std::size_t>(i)] * static_cast<float>(usable));
        if (bar > 0) painter.fillRect(x, height() - 2 - bar, bar_width, bar, gradient);
        const int peak = static_cast<int>(peaks_[static_cast<std::size_t>(i)] * static_cast<float>(usable));
        if (peak > 0) painter.fillRect(x, height() - 3 - peak, bar_width, 2, QColor(200, 200, 200));
    }
}

}  // namespace rabbitstudio
