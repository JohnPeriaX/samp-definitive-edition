#include "game/followcam.h"

#include <algorithm>
#include <cmath>

namespace sampde::followcam {
namespace {

constexpr float kPi = 3.14159265f;

struct Rule {
    float height, back, height_off;  // the view aims at height * top of the box - height_off, `back` farther away
    float shortest;                  // times the length: never nearer than this when the vehicle comes at the camera
    float trail;                     // at least so far behind lies the point that is drawn along
    float tilt_keep, tilt_step;      // the tilt closes up on the trail
    float turn_keep, turn_step;      // the turn has inertia
    float swing, swing_step;         // from sliding sideways back behind the vehicle
    float mouse;
    float highest, lowest;
};

// Behind a car, a bike, a helicopter, a plane, a boat, an RC car and an RC helicopter.
constexpr Rule kRules[kRows] = {
    {1.3f, 1.0f, 0.4f, 10, 15, 0.5f, 1.0f, 0.85f, 0.2f, 0.075f, 0.05f, 0.8f, 0.785398185f, 1.55334306f},
    {1.1f, 1.0f, 0.1f, 10, 11, 0.5f, 1.0f, 0.85f, 0.2f, 0.075f, 0.05f, 0.75f, 0.785398185f, 1.55334306f},
    {1.1f, 1.0f, 0.2f, 10, 15, 0.05f, 0.05f, 0.9f, 0.05f, 0.01f, 0.05f, 1.0f, 0.174532935f, 1.22173047f},
    {1.1f, 3.5f, 0.2f, 10, 25, 0.5f, 1.0f, 0.75f, 0.1f, 0.005f, 0.2f, 1.0f, 1.55334306f, 1.55334306f},
    {1.3f, 1.0f, 0.4f, 10, 15, 0.5f, 1.0f, 0.9f, 0.05f, 0.005f, 0.05f, 1.0f, 0.34906587f, 1.22173047f},
    {1.1f, 1.0f, 0.2f, 10, 5, 0.5f, 1.0f, 0.75f, 0.1f, 0.005f, 0.2f, 1.0f, 0.785398185f, 1.55334306f},
    {1.1f, 1.0f, 0.2f, 10, 5, 0.5f, 1.0f, 0.75f, 0.1f, 0.005f, 0.2f, 1.0f, 0.34906587f, 1.22173047f},
};

constexpr float kCarZoom[3][kLooks] = {
    {-1.0f, -0.2f, -3.2f, 0.05f, -2.41f}, {1.0f, 1.4f, 0.65f, 1.9f, 6.49f}, {6.0f, 6.0f, 15.9f, 15.9f, 15.0f}};
constexpr float kCarPitch[3][kLooks] = {
    {0.08f, 0.08f, 0.15f, 0.08f, 0.08f}, {0.07f, 0.08f, 0.3f, 0.08f, 0.08f}, {0.055f, 0.05f, 0.15f, 0.06f, 0.08f}};

constexpr float kHold = 50;          // 1/50 s: a second after the last move of the mouse
constexpr float kLoadStep = 0.02f;
constexpr float kPassenger = 0.4f;   // metres higher with somebody behind
constexpr float kMoves = 0.02f;      // metres in 1/50 s: slower than this it has no direction
constexpr float kStands = 0.04f;     // the square of it: a slower vehicle does not hide the road below it
constexpr float kSmall = 0.0001f;

Vec operator+(const Vec& a, const Vec& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(const Vec& a, const Vec& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(const Vec& a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float dot(const Vec& a, const Vec& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(const Vec& a, const Vec& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
float length(const Vec& a) { return std::sqrt(dot(a, a)); }
Vec normal(const Vec& a) {
    const float n = length(a);
    return n > 0 ? a * (1 / n) : Vec{1, 0, 0};
}
float within(float v, float limit) { return std::clamp(v, -limit, limit); }

// The view that looks along the angles.
Vec along(float alpha, float beta) {
    const float flat = std::cos(alpha);
    return {-std::cos(beta) * flat, -std::sin(beta) * flat, std::sin(alpha)};
}

float heading(const Vec& v) { return std::atan2(-v.x, v.y) - kPi / 2; }

// The same angle, the nearest to another one.
float nearest(float angle, float to) {
    if (angle > to + kPi) return angle - 2 * kPi;
    if (angle < to - kPi) return angle + 2 * kPi;
    return angle;
}

// From below, a vehicle that stands on a slope must not hide everything: how high the view may look.
float highest(const Rule& rule, const Car& car, const Vec& front, const Vec& target, float beta) {
    if (dot(car.speed, car.speed) >= kStands || car.flies || (car.two_wheels && car.wheels < 4)) return rule.highest;
    const Vec aside = normal(cross(car.forward, {0, 0, 1}));
    if (dot(normal(cross(aside, car.forward)), front) <= 0) return rule.highest;
    const float height = target.z - car.position.z + car.above_road;
    const float to = beta - heading(car.forward);
    const float side = std::asin(std::min(1.0f, std::fabs(std::sin(to))));
    const float corner = std::atan2(car.box_max.x, -car.box_min.y);
    const float reach = corner < side ? (car.box_max.x + 1.2f) / std::cos(std::max(0.0f, kPi / 2 - side))
                                      : (1.5f - car.box_min.y) / std::cos(side);
    float limit = std::atan2(car.forward.z, std::hypot(car.forward.x, car.forward.y)) * std::cos(to) +
                  std::atan2(height, reach * 1.2f);
    if (car.four_wheels && car.wheels > 1 && std::fabs(dot(car.spin, car.forward)) < 0.05f)
        limit += std::atan2(car.right.z, std::hypot(car.right.x, car.right.y)) * std::cos(to + kPi / 2);
    return limit;
}

}  // namespace

float car_zoom(int step, Look look) { return step >= 1 && step <= 3 ? kCarZoom[step - 1][look] : 0; }
float car_pitch(int step, Look look) { return step >= 1 && step <= 3 ? kCarPitch[step - 1][look] : 0; }

float ped_zoom(int step) {
    constexpr float kZoom[3] = {0.25f, 1.5f, 2.9f};
    return kZoom[std::clamp(step, 1, 3) - 1];
}

float ped_pitch(int step, bool interior) {
    if (step == 1) return 0.15f + 0.06f;
    if (step == 2) return 0.15f - (interior ? 0.0f : 0.1f);
    return 0.15f - 0.07f;
}

float glide(float value, float to, float dt) {
    const float way = 0.12f * dt;
    return value < to ? std::min(value + way, to) : std::max(value - way, to);
}

float wide_angle(float fov, float aspect) {
    const float half = fov * kPi / 360;
    return std::atan(std::tan(half) * aspect * 0.75f) * 360 / kPi;
}

float nearest_drawn(float own, float across, float aspect) {
    constexpr float kFarthest = 16.6f;  // times 1e18: a tenth below the root of the largest float
    const float side = std::tan(across * kPi / 360), up = side / aspect;
    return std::min(own, kFarthest / std::sqrt(1 + side * side + up * up));
}

View behind_car(State& s, const Car& car, const Frame& f) {
    const Rule& rule = kRules[car.row];
    const float dt = f.dt;

    // The size of the vehicle, with whoever sits behind or whatever is pulled.
    float top = car.box_max.z;
    float size = std::fabs(car.box_min.y) * 2;
    Vec target = f.target;
    if (car.pulls) {
        s.load = std::min(1.0f, s.load + dt * kLoadStep);
        size += length(car.pulled_max - car.pulled_min) * 0.5f * s.load;
        top += (std::max(top, car.pulled_max.z) - top) * s.load;
        const float share = s.load * 0.5f;
        target = target * (1 - share) + car.pulled_position * share;
    } else if (car.row == kBike) {
        s.load = car.carries ? std::min(1.0f, s.load + dt * kLoadStep) : std::max(0.0f, s.load - dt * kLoadStep);
        top += kPassenger * s.load;
    } else {
        s.load = 0;
    }

    float pitch = car_pitch(f.remote ? 2 : f.step, car.look);
    float distance = f.zoom + rule.back + size;
    if (car.look == kLookHeli && !f.remote) {
        target = target + car.up * (0.6f * top);
    } else if (const float above = rule.height * top - rule.height_off; above > 0) {
        target.z += above;
        distance += above;
        pitch += 0.3f * above / distance;
    }
    pitch += f.more_pitch;
    const float trail = std::max(distance, rule.trail * (f.step == 1 && car.row <= kBike ? 0.65f : 1.0f));

    if (f.restart) {
        if (!f.keep_angles) {
            s.alpha = 0;
            s.beta = heading(car.forward) + (f.in_front ? kPi : 0);
        }
        s.alpha_speed = s.beta_speed = 0;
        const Vec front = along(s.alpha, s.beta);
        s.trail[0] = target - front * trail;
        s.trail[1] = target - front * distance;
        if (!f.keep_angles) s.alpha = -pitch;
    }

    // The camera is drawn along by the point behind the vehicle: this is where it would look.
    const Vec front = normal(target - s.trail[0]);
    const float gap = length(target - s.trail[1]);
    float trailing = heading(front);
    if (trailing < -kPi) trailing += 2 * kPi;

    // Sliding sideways swings it to where the vehicle goes.
    const float course = std::hypot(car.speed.x, car.speed.y) > kMoves ? nearest(heading(car.speed), trailing) : trailing;
    const float sideways = length(car.speed - front * dot(car.speed, front));
    const float swing = std::min(1.0f, dt * rule.swing * sideways) * (course - trailing);
    const float wanted = nearest(trailing + within(swing, dt * rule.swing_step), s.beta);
    const float off = (wanted - s.beta) / std::max(1.0f, dt);

    // The vehicle comes at the camera: that does not back away at once.
    if (const float shortest = size * rule.shortest; gap < distance && distance > shortest)
        distance = std::max(shortest, gap);

    const float ceiling = highest(rule, car, front, target, s.beta);
    float tilt = std::asin(within(front.z, 1)) - pitch;
    tilt = tilt > ceiling ? ceiling : std::max(tilt, -rule.lowest);
    const float close_up = within((1 - std::pow(rule.tilt_keep, dt)) * (tilt - s.alpha), rule.tilt_step * dt);

    // The mouse turns the camera at once, and what it chose is kept for a while.
    float by_x = 0, by_y = 0;
    bool held = false;
    if (f.turned) {
        by_x = f.turn;
        by_y = f.tilt;
        s.hold = kHold;
        held = true;
    } else if (s.hold > 0) {
        s.hold = std::max(0.0f, s.hold - dt);
        held = true;
    }
    if (held) {
        s.alpha_speed = s.beta_speed = 0;
        tilt = s.alpha;
    }
    if (car.own_controls) {
        if (f.entered) s.levelled = false;
        if (!s.levelled && std::fabs(pitch + s.alpha) > 0.05f)
            by_y = (-pitch - s.alpha) * 0.05f;
        else
            s.levelled = true;
    }
    by_x *= rule.mouse;
    by_y *= rule.mouse;

    const float keep = std::pow(rule.turn_keep, dt);
    s.beta_speed = keep * s.beta_speed + (1 - keep) * within(by_x + off, rule.turn_step);
    if (std::fabs(s.beta_speed) < kSmall) s.beta_speed = 0;
    s.beta += held ? by_x : dt * s.beta_speed;
    if (f.drawn) s.beta = heading(front);
    if (s.beta < -kPi) s.beta += 2 * kPi;
    else if (s.beta > kPi) s.beta -= 2 * kPi;

    if (car.row <= kBike && tilt < s.alpha && gap >= distance && car.counts_wheels && car.wheels > 1)
        by_y += (tilt - s.alpha) * 0.075f;
    s.alpha_speed = within((1 - keep) * by_y + keep * s.alpha_speed, by_y > 0 ? rule.turn_step * 0.5f : rule.turn_step);
    if (std::fabs(s.alpha_speed) < kSmall) s.alpha_speed = 0;
    if (held) {
        tilt += by_y;
        s.alpha += by_y;
    } else {
        tilt += dt * s.alpha_speed;
        s.alpha += close_up;
    }
    if (s.alpha > ceiling) {
        s.alpha = ceiling;
        s.alpha_speed = 0;
    } else if (s.alpha < -rule.lowest) {
        s.alpha = -rule.lowest;
        s.alpha_speed = 0;
    }

    // It does not tremble.
    if (std::fabs(s.last_alpha - s.alpha) < kSmall) s.alpha = s.last_alpha;
    s.last_alpha = s.alpha;
    if (std::fabs(s.last_beta - s.beta) < kSmall) s.beta = s.last_beta;
    s.last_beta = s.beta;

    View v;
    v.front = along(s.alpha, s.beta);
    v.source = target - v.front * distance;
    v.target = target;
    v.distance = distance;
    const Vec back = along(tilt + pitch, s.beta);
    s.trail[0] = target - back * trail;
    s.trail[1] = target - back * distance;
    return v;
}

}  // namespace sampde::followcam
