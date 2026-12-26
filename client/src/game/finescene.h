#pragma once

// For a picture (F8) the scene is drawn with up to twice as many points each way and made as small as the window again:
// edges, leaves and signs far away come out clean. It takes a few frames, and the card's memory for them.
namespace sampde::finescene {

// In percent of the window each way: `now` when it cannot be finer. free: megabytes of the card, 0 when not known.
float scale_for(float now, int width, int height, int free);

// Any thread. True when the scene gets finer; false puts back what was there.
bool set(bool on, int width, int height);

}  // namespace sampde::finescene
