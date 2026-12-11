#pragma once

#include <vector>

#include <QWidget>

class QTimer;

namespace rabbitstudio {

// Winamp-style bar visualizer: green to yellow to red bars with falling peak caps.
class SpectrumWidget : public QWidget {
public:
    explicit SpectrumWidget(int bars = 20, QWidget* parent = nullptr);

    // New bar heights (0..1). Bars rise at once and fall back smoothly.
    void set_levels(const std::vector<float>& levels);
    const std::vector<float>& levels() const noexcept { return levels_; }
    // Lets the bars fall to rest (e.g. when playback pauses).
    void clear();

protected:
    void paintEvent(QPaintEvent* event) override;
    QSize sizeHint() const override { return {240, 56}; }
    QSize minimumSizeHint() const override { return {60, 24}; }

private:
    void fall();

    std::vector<float> levels_;
    std::vector<float> peaks_;
    QTimer* fall_timer_ = nullptr;
};

}  // namespace rabbitstudio
