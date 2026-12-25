#pragma once

#include <windows.h>

// The mouse of our own UI: dialogs and text draws that can be clicked. The game turns its camera by how far the
// cursor is from the middle of the window, where it puts the cursor back every frame. While our UI has the mouse
// these calls of the game get nowhere, so the cursor moves as Windows moves it and the camera stands still.
namespace sampde::pointer {

// Replaces the calls in the import table of `exe`. Once, before the first frame.
bool install(HMODULE exe);

void set_window(HWND window);  // the window the picture is shown in

// Game thread.
void take(bool on);                   // every frame: whether our UI wants the mouse
bool handle_message(const MSG& msg);  // true: the game must not see it
// Something is dragged: the cursor stays where it is, unseen, so that the way has no end at the edge of the screen. way():
// how far the mouse has gone since the last time, false = the window is not in front. In the end the cursor comes back at
// that pixel of the window.
void grab();
bool way(float& dx, float& dy);
void let_go(float x, float y);

// Render thread, before ImGui::NewFrame: hands the mouse to ImGui, or takes it away.
void before_frame(float width, float height);

}  // namespace sampde::pointer
