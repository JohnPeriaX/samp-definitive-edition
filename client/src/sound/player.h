#pragma once

#include <memory>
#include <string>

// One piece of music from the net, as BASS plays it for SA-MP: a file or a radio station. A thread of its own loads and
// decodes it and hands it to XAudio2 of Windows, so play() and stop() return at once. Any one thread.
namespace sampde::sound {

class Player {
public:
    Player();
    ~Player();
    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

    void play(const std::string& url);  // instead of what plays now
    void stop();
    void volume(float v);  // 0..1, of the loudness the music has

    struct State {
        bool on = false;     // it loads or plays; false after its end, or when there was nothing to play
        bool heard = false;  // there is sound
        std::string title, station;  // as they came, in the server's letters
    };
    State state() const;

private:
    struct Music;
    std::shared_ptr<Music> music_;
    float volume_ = 0;
};

// Whether the buffer handed to Windows on this thread now is the music's: asked once for each, by whoever keeps the rest
// of the game silent.
bool is_music();

}  // namespace sampde::sound
