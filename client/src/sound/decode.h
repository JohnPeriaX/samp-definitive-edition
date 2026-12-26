#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

// Sound out of a stream of bytes: MP3 (and its older layers), Ogg Vorbis and WAV, what SA-MP's music takes. The bytes come
// from anywhere a server says: whatever they are, they end in sound or in `Result`, never in a fault.
namespace sampde::sound {

// Bytes as they come; less than asked for at any time, 0 at the end.
using Read = std::function<size_t(uint8_t* to, size_t most)>;
using Titled = std::function<void(const std::string& title)>;  // "artist - title"

// Where the sound goes. A false: no more is wanted.
class Sink {
public:
    virtual ~Sink() = default;
    virtual bool format(int rate, int channels) = 0;                  // before the first sound, and when it changes
    virtual bool write(const int16_t* samples, size_t frames) = 0;    // may wait until there is room
};

enum class Result { Ended, Stopped, Unknown };  // Unknown: nothing of it is sound we know

Result decode(const Read& read, Sink& sink, const Titled& titled);

// SHOUTcast's titles between the sound: after every `every` bytes one with a length by 16 and a text of so many bytes.
class IcyFilter {
public:
    IcyFilter(Read from, size_t every, Titled titled) : from_(std::move(from)), titled_(std::move(titled)), every_(every), left_(every) {}
    size_t operator()(uint8_t* to, size_t most);

private:
    bool whole(uint8_t* to, size_t bytes);

    Read from_;
    Titled titled_;
    size_t every_, left_;
};

// The title in "StreamTitle='…';StreamUrl='…';"; false: there is none in it.
bool icy_title(std::string_view text, std::string& out);

// A list of addresses (.pls, .m3u) instead of sound: the first of them, or empty. It may stand there as seen from the
// list itself ("songs/1.mp3"), see resolve() in download.h.
bool is_playlist(std::string_view url, std::string_view content_type);
std::string first_of_playlist(std::string_view text);

}  // namespace sampde::sound
