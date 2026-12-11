#include "rabbitstudio/music/playlist.hpp"

#include <algorithm>
#include <random>

namespace rabbitstudio::music {

Playlist::Playlist() { set_random({}); }

void Playlist::set_random(Random random) {
    if (random) {
        random_ = std::move(random);
        return;
    }
    random_ = [engine = std::mt19937{std::random_device{}()}]() mutable {
        return std::uniform_real_distribution<double>{0.0, 1.0}(engine);
    };
}

std::size_t Playlist::add(const std::vector<Track>& tracks) {
    std::size_t added = 0;
    for (const auto& track : tracks) {
        const bool known = std::any_of(tracks_.begin(), tracks_.end(),
                                       [&](const Track& t) { return t.id == track.id; });
        if (known) continue;
        tracks_.push_back(track);
        ++added;
    }
    if (index_ < 0 && !tracks_.empty()) index_ = 0;
    return added;
}

void Playlist::remove(int index) {
    if (index < 0 || index >= static_cast<int>(tracks_.size())) return;
    tracks_.erase(tracks_.begin() + index);
    if (tracks_.empty()) {
        index_ = -1;
    } else if (index < index_ || index_ >= static_cast<int>(tracks_.size())) {
        index_ = std::max(0, index_ - 1);
    }
}

void Playlist::clear() noexcept {
    tracks_.clear();
    index_ = -1;
}

std::optional<Track> Playlist::at(int index) const {
    if (index < 0 || index >= static_cast<int>(tracks_.size())) return std::nullopt;
    return tracks_[static_cast<std::size_t>(index)];
}

std::optional<Track> Playlist::current() const { return at(index_); }

std::optional<Track> Playlist::select(int index) {
    if (index < 0 || index >= static_cast<int>(tracks_.size())) return std::nullopt;
    index_ = index;
    return current();
}

std::optional<Track> Playlist::next(bool ended) {
    const int count = static_cast<int>(tracks_.size());
    if (count == 0) return std::nullopt;
    if (ended && repeat_ == RepeatMode::One) return current();
    if (shuffle_ && count > 1) {
        int pick = index_;
        while (pick == index_) {
            pick = std::clamp(static_cast<int>(random_() * count), 0, count - 1);
        }
        index_ = pick;
        return current();
    }
    if (index_ + 1 < count) return select(index_ + 1);
    if (repeat_ == RepeatMode::All) return select(0);
    return std::nullopt;
}

std::optional<Track> Playlist::previous() {
    const int count = static_cast<int>(tracks_.size());
    if (count == 0) return std::nullopt;
    if (index_ > 0) return select(index_ - 1);
    if (repeat_ == RepeatMode::All) return select(count - 1);
    return std::nullopt;
}

}  // namespace rabbitstudio::music
