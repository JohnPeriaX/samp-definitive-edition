#pragma once

// Where the time of a frame goes: our own parts, timed every frame, written to the log every 10 s as the mean and the
// worst in milliseconds, with the frame rate the player saw. Any thread; cheap.
namespace sampde::perf {

enum class Part { Vehicles, Players, Objects, Actors, Worn, Buildings, Pickups, Entrances, Walks, Camera, Orders, Local, Arrival,
                  Overlay, Frame, Count };

void add(Part part, double ms);
void frame();  // once a picture is shown: also writes the log when it is time
void went_ahead();  // a picture was begun without the wait for the one before (see game/ahead)

class Scope {
public:
    explicit Scope(Part part);
    ~Scope();
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

private:
    Part part_;
    long long start_;
};

}  // namespace sampde::perf
