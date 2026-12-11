#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace rabbitstudio::music {

struct Track {
    std::string id;     // unique key; the file path for local files
    std::string title;  // shown in the list
    std::string path;   // local file path or URL
    friend bool operator==(const Track&, const Track&) = default;
};

enum class RepeatMode { Off, One, All };

// Play queue for the Music tab. Ported from full/src/shared/media-controller.js
// so both players behave the same way.
class Playlist {
public:
    using Random = std::function<double()>;  // returns a value in [0, 1)

    Playlist();

    // Appends tracks whose id is not already queued. Selects the first track
    // if nothing was selected. Returns how many tracks were added.
    std::size_t add(const std::vector<Track>& tracks);
    void remove(int index);
    void clear() noexcept;

    std::optional<Track> current() const;
    std::optional<Track> select(int index);
    // ended = true when called because the current track finished playing.
    std::optional<Track> next(bool ended = false);
    std::optional<Track> previous();

    void set_shuffle(bool on) noexcept { shuffle_ = on; }
    bool shuffle() const noexcept { return shuffle_; }
    void set_repeat_mode(RepeatMode mode) noexcept { repeat_ = mode; }
    RepeatMode repeat_mode() const noexcept { return repeat_; }
    void set_random(Random random);

    const std::vector<Track>& tracks() const noexcept { return tracks_; }
    int index() const noexcept { return index_; }
    std::size_t size() const noexcept { return tracks_.size(); }
    bool empty() const noexcept { return tracks_.empty(); }

private:
    std::optional<Track> at(int index) const;

    std::vector<Track> tracks_;
    int index_ = -1;
    bool shuffle_ = false;
    RepeatMode repeat_ = RepeatMode::Off;
    Random random_;
};

}  // namespace rabbitstudio::music
