#pragma once

// The world's time and weather as SA-MP's client has them (samp.dll 0.3.7 0x1009c0a0, 0x1009c130, 0x1009ca00): time
// stands still where the server put it, and no clock is on the screen, until the server lets it run (TogglePlayerClock).
// Weather is there at once; only while the clock runs the game goes over to it with the next hour. Game thread only.
namespace sampde::sky {

bool install();

void begin();                         // a session: 12:00, weather 1, the clock stands
void set_time(int hour, int minute);  // SetPlayerTime
void set_hour(int hour);              // SetWorldTime: changes nothing while the clock runs
void set_weather(int id);
void let_run(bool runs);              // TogglePlayerClock

void update();  // every frame of a session, among the scripts

}  // namespace sampde::sky
