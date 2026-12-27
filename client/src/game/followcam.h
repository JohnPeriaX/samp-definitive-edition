#pragma once

// The camera of the old game behind a vehicle (CCam::Process_FollowCar_SA): the mouse turns it at once, a second later
// it swings back behind the vehicle by itself, and it lags in the bends. Arithmetic only, nothing here touches the game.
namespace sampde::followcam {

struct Vec {
    float x = 0, y = 0, z = 0;
};

// How a vehicle is followed.
enum Row { kCar, kBike, kHeli, kPlane, kBoat, kRcCar, kRcHeli, kRows };

// What a vehicle looks like: the zoom steps go by it.
enum Look { kLookCar, kLookBike, kLookHeli, kLookPlane, kLookBoat, kLooks };

// The zoom steps are 1 near, 2 middle and 3 far; 0 is the view from inside.
float car_zoom(int step, Look look);   // metres added to the distance
float car_pitch(int step, Look look);  // how far the view looks down on the vehicle, radians

// On foot: the distance, and how far the view looks down when it is set behind the player.
float ped_zoom(int step);
float ped_pitch(int step, bool interior);

// A zoom goes to its new step at 6 metres a second. dt is in 1/50 s, as everywhere here.
float glide(float value, float to, float dt);

// Degrees across a picture of any shape for an angle meant for one of 4:3: its height shows the same.
float wide_angle(float fov, float aspect);

// From how near on Unreal is to draw a view that many degrees across, cm; `own` is what the game itself sets. The rain it
// has for DLSS takes the empty sky for a point 1e18 times as far and squares the way there. In the corners of a wide view
// that is more than a float holds: no rain falls outside a circle, and all of it flashes at once.
float nearest_drawn(float own, float across, float aspect);

struct Car {
    Row row = kCar;
    Look look = kLookCar;
    Vec right, forward, up, position;
    Vec speed;  // metres in 1/50 s
    Vec spin;
    Vec box_min, box_max;
    float above_road = 0;       // the height of its middle over the road
    bool counts_wheels = false; // a car or a bike: `wheels` of it touch the ground
    int wheels = 0;
    bool two_wheels = false;    // a bike
    bool four_wheels = false;   // a car: its lean counts too
    bool flies = false;         // a helicopter, or a plane in the air
    bool own_controls = false;  // a blade, a crane or hydraulics: the view is levelled when it is entered
    bool carries = false;       // a bike or a quad with a passenger
    bool pulls = false;
    Vec pulled_position, pulled_min, pulled_max;
};

struct Frame {
    float dt = 1;
    int step = 2;          // of the zoom
    float zoom = 1;        // metres, on its way to the step
    Vec target;            // the place of the vehicle
    float turn = 0, tilt = 0;  // what the mouse asks for, radians
    bool turned = false;       // the mouse moved
    bool restart = false;      // set the view behind the vehicle
    bool in_front = false;     // or before it
    bool keep_angles = false;  // or where it looks already
    bool drawn = false;        // the turn comes from the trail alone
    bool entered = false;      // the camera did not follow a vehicle until now
    bool remote = false;       // a toy driven from outside
    float more_pitch = 0;
};

// What is kept from one frame to the next.
struct State {
    float alpha = 0, alpha_speed = 0;
    float beta = 0, beta_speed = 0;
    Vec trail[2];      // where the camera was drawn along
    float hold = 0;    // for how long the view of the mouse is kept
    float load = 0;    // 0..1: a trailer or a passenger is taken into account by and by
    float last_alpha = -9999, last_beta = -9999;
    bool levelled = false;
};

struct View {
    Vec front, source, target;
    float distance = 0;
};

View behind_car(State& s, const Car& car, const Frame& f);

}  // namespace sampde::followcam
