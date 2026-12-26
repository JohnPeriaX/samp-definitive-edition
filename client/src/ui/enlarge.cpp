#include "ui/enlarge.h"

#include <emmintrin.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace sampde::enlarge {
namespace {

constexpr int kRim = 6;  // texels repeated round the picture, so that no reading has to look where it ends

struct Field {
    int w = 0, h = 0, across = 0;
    std::vector<__m128> t;
    void size(int width, int height) {
        w = width, h = height, across = width + 2 * kRim;
        t.assign(static_cast<size_t>(across) * (height + 2 * kRim), _mm_setzero_ps());
    }
    __m128* at(int x, int y) { return &t[static_cast<size_t>(y + kRim) * across + x + kRim]; }
    const __m128* at(int x, int y) const { return &t[static_cast<size_t>(y + kRim) * across + x + kRim]; }
    void repeat_rim() {
        for (int y = -kRim; y < h + kRim; ++y) {
            for (int x = -kRim; x < w + kRim; ++x) {
                if (x < 0 || y < 0 || x >= w || y >= h) *at(x, y) = *at(std::clamp(x, 0, w - 1), std::clamp(y, 0, h - 1));
            }
        }
    }
};

float sum(__m128 v) {
    const __m128 a = _mm_add_ps(v, _mm_movehl_ps(v, v));
    return _mm_cvtss_f32(_mm_add_ss(a, _mm_shuffle_ps(a, a, 1)));
}
float dot(__m128 a, __m128 b) { return sum(_mm_mul_ps(a, b)); }
float most(__m128 v) {
    const __m128 a = _mm_max_ps(v, _mm_movehl_ps(v, v));
    return _mm_cvtss_f32(_mm_max_ss(a, _mm_shuffle_ps(a, a, 1)));
}
__m128 times(__m128 v, float f) { return _mm_mul_ps(v, _mm_set1_ps(f)); }
__m128 between(__m128 v, __m128 lo, __m128 hi) { return _mm_min_ps(_mm_max_ps(v, lo), hi); }
float soft(float from, float to, float x) {
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

// A place in the picture: texel centres are whole numbers.
struct Spot {
    const __m128* first;  // the texel up and to the left of the four round it, one further out
    int across;
    float tx, ty;
    Spot(const Field& f, float x, float y) : across(f.across) {
        x = std::clamp(x, -3.0f, static_cast<float>(f.w) + 2.0f);
        y = std::clamp(y, -3.0f, static_cast<float>(f.h) + 2.0f);
        const float fx = std::floor(x), fy = std::floor(y);
        tx = x - fx, ty = y - fy;
        first = f.at(static_cast<int>(fx) - 1, static_cast<int>(fy) - 1);
    }
    __m128 row(int j, const float (&w)[4]) const {
        const __m128* p = first + static_cast<ptrdiff_t>(j) * across;
        return _mm_add_ps(_mm_add_ps(times(p[0], w[0]), times(p[1], w[1])), _mm_add_ps(times(p[2], w[2]), times(p[3], w[3])));
    }
    __m128 read(const float (&wx)[4], const float (&wy)[4]) const {
        return _mm_add_ps(_mm_add_ps(times(row(0, wx), wy[0]), times(row(1, wx), wy[1])),
                          _mm_add_ps(times(row(2, wx), wy[2]), times(row(3, wx), wy[3])));
    }
};

void spline(float t, float (&w)[4]) {
    const float r = 1 - t, t2 = t * t, t3 = t2 * t;
    w[0] = r * r * r / 6, w[1] = (3 * t3 - 6 * t2 + 4) / 6, w[2] = (-3 * t3 + 3 * t2 + 3 * t + 1) / 6, w[3] = t3 / 6;
}
void spline_slope(float t, float (&w)[4]) {
    const float r = 1 - t, t2 = t * t;
    w[0] = -r * r / 2, w[1] = (3 * t2 - 4 * t) / 2, w[2] = (-3 * t2 + 2 * t + 1) / 2, w[3] = t2 / 2;
}

// Without the steps of the texels, but softer than the picture.
__m128 smooth(const Field& f, float x, float y) {
    const Spot s(f, x, y);
    float wx[4], wy[4];
    spline(s.tx, wx);
    spline(s.ty, wy);
    return s.read(wx, wy);
}

// Through the texels themselves (Catmull and Rom's), never past the four round the place: no echo beside an edge.
__m128 exact(const Field& f, float x, float y) {
    const Spot s(f, x, y);
    const auto weigh = [](float t, float(&w)[4]) {
        const float t2 = t * t, t3 = t2 * t;
        w[0] = (-t3 + 2 * t2 - t) / 2, w[1] = (3 * t3 - 5 * t2 + 2) / 2, w[2] = (-3 * t3 + 4 * t2 + t) / 2, w[3] = (t3 - t2) / 2;
    };
    float wx[4], wy[4];
    weigh(s.tx, wx);
    weigh(s.ty, wy);
    const __m128 *a = s.first + s.across, *b = a + s.across;
    return between(s.read(wx, wy), _mm_min_ps(_mm_min_ps(a[1], a[2]), _mm_min_ps(b[1], b[2])),
                   _mm_max_ps(_mm_max_ps(a[1], a[2]), _mm_max_ps(b[1], b[2])));
}

// How steep the picture is over the neighbours of each texel, and which way: the sums of dx*dx, dy*dy and dx*dy.
Field ways(const Field& f) {
    Field a, b;
    a.size(f.w, f.h);
    b.size(f.w, f.h);
    const __m128 k3 = _mm_set1_ps(3.0f / 32), k10 = _mm_set1_ps(10.0f / 32);
    for (int y = 0; y < f.h; ++y) {
        for (int x = 0; x < f.w; ++x) {
            const auto across = [&](int j) { return _mm_sub_ps(*f.at(x + 1, y + j), *f.at(x - 1, y + j)); };
            const auto down = [&](int i) { return _mm_sub_ps(*f.at(x + i, y + 1), *f.at(x + i, y - 1)); };
            const __m128 gx = _mm_add_ps(_mm_mul_ps(k10, across(0)), _mm_mul_ps(k3, _mm_add_ps(across(-1), across(1))));
            const __m128 gy = _mm_add_ps(_mm_mul_ps(k10, down(0)), _mm_mul_ps(k3, _mm_add_ps(down(-1), down(1))));
            *a.at(x, y) = _mm_setr_ps(dot(gx, gx), dot(gy, gy), dot(gx, gy), 0);
        }
    }
    for (int pass = 0; pass < 2; ++pass) {
        a.repeat_rim();
        for (int y = 0; y < f.h; ++y) {
            for (int x = 0; x < f.w; ++x) {
                const auto line = [&](int j) {
                    return _mm_add_ps(times(*a.at(x, y + j), 0.5f), times(_mm_add_ps(*a.at(x - 1, y + j), *a.at(x + 1, y + j)), 0.25f));
                };
                *b.at(x, y) = _mm_add_ps(times(line(0), 0.5f), times(_mm_add_ps(line(-1), line(1)), 0.25f));
            }
        }
        std::swap(a, b);
    }
    a.repeat_rim();
    return a;
}

__m128 linear(const Field& f, float x, float y) {
    const Spot s(f, std::clamp(x, 0.0f, static_cast<float>(f.w - 1)), std::clamp(y, 0.0f, static_cast<float>(f.h - 1)));
    const __m128 *a = s.first + s.across, *b = a + s.across;
    return _mm_add_ps(times(_mm_add_ps(times(a[1], 1 - s.tx), times(a[2], s.tx)), 1 - s.ty),
                      times(_mm_add_ps(times(b[1], 1 - s.tx), times(b[2], s.tx)), s.ty));
}

// What counts as an edge (its height, from and to where it counts in full) and as more than the steps of a compression.
struct Rules {
    float edge_from, edge_to, detail_from, detail_to;
};
constexpr Rules kColours{0.08f, 0.2f, 0.12f, 0.3f}, kAlpha{0.35f, 0.65f, 0.25f, 0.5f}, kSurface{0.22f, 0.5f, 0.12f, 0.3f};

// How a picture is read: its colours by which rules, and from which alpha on a colour is one to go by.
struct Manner {
    Rules colours;
    float seen;
};
constexpr Manner kSprite{kColours, 0.1f}, kInTheWorld{kSurface, 0.5f};

// One place of the picture at the new size; sx, sy: texels to a pixel.
__m128 seen_at(const Field& f, const Field& way, float x, float y, float sx, float sy, const Rules& rules) {
    const Spot spot(f, x, y);
    float wx[4], wy[4], dx[4], dy[4];
    spline(spot.tx, wx);
    spline(spot.ty, wy);
    spline_slope(spot.tx, dx);
    spline_slope(spot.ty, dy);
    const __m128 even_reading = spot.read(wx, wy), gx = spot.read(dx, wy), gy = spot.read(wx, dy);
    __m128 lo = spot.first[0], hi = lo;
    for (int j = 0; j < 4; ++j) {
        for (int i = 0; i < 4; ++i) {
            const __m128 t = spot.first[static_cast<ptrdiff_t>(j) * spot.across + i];
            lo = _mm_min_ps(lo, t), hi = _mm_max_ps(hi, t);
        }
    }
    const float much = most(_mm_sub_ps(hi, lo));
    if (much <= 0) return lo;
    const __m128 base = _mm_add_ps(even_reading, times(_mm_sub_ps(exact(f, x, y), even_reading), soft(rules.detail_from, rules.detail_to, much)));
    if (much * 1.75f <= rules.edge_from) return between(base, lo, hi);  // no edge can be that high here

    // across the edge, as the neighbourhood says
    alignas(16) float e[4];
    _mm_store_ps(e, linear(way, x, y));
    const float half = (e[0] - e[1]) / 2, root = std::sqrt(half * half + e[2] * e[2]);
    float nx = 1, ny = 0, clear = 0;
    if (root > 1e-12f) {
        const float c = half / root;
        nx = std::sqrt(std::max(0.0f, (1 + c) / 2)), ny = std::copysign(std::sqrt(std::max(0.0f, (1 - c) / 2)), e[2]);
        clear = 2 * root / std::max(e[0] + e[1], 1e-9f);
        clear *= clear;
    }
    __m128 to = _mm_add_ps(times(gx, nx), times(gy, ny));
    const float slope = std::sqrt(dot(to, to));
    if (slope <= 0.006f) return between(base, lo, hi);
    to = times(to, 1 / slope);
    const float here = dot(even_reading, to);

    // the two ends of the slope the place lies on
    constexpr float kStep = 0.25f, kLeast = 0.0015f;
    constexpr int kSteps = 7;
    float place[2] = {}, value[2] = {here, here}, last_slope[2] = {slope, slope}, steepest = slope;
    for (int side = 0; side < 2; ++side) {
        const float sign = side ? 1.0f : -1.0f;
        float last = here;
        for (int k = 1; k <= kSteps; ++k) {
            const float t = sign * static_cast<float>(k) * kStep, v = dot(smooth(f, x + nx * t, y + ny * t), to);
            const float gain = (v - last) * sign;
            last_slope[side] = std::max(gain, 0.0f) / kStep;
            steepest = std::max(steepest, gain / kStep);
            if (gain <= kLeast) break;
            place[side] = t, value[side] = v, last = v;
        }
    }
    const float span = std::max(value[1] - value[0], 1e-5f);
    const float flat = 1 - std::max(last_slope[0], last_slope[1]) / std::max(steepest, 1e-5f);
    const float edge = soft(0.2f, 0.6f, flat) * soft(rules.edge_from, rules.edge_to, span);
    if (edge <= 0) return between(base, lo, hi);

    // the steps of a slanting edge, evened out along it
    float even = here * 0.4f, all = 0.4f;
    constexpr float kAlong[3][2] = {{0.7f, 0.33f}, {1.4f, 0.16f}, {2.1f, 0.06f}};
    for (const auto& [k, weight] : kAlong) {
        even += weight * (dot(smooth(f, x - ny * k, y + nx * k), to) + dot(smooth(f, x + ny * k, y - nx * k), to));
        all += 2 * weight;
    }
    const float level = here + (even / all - here) * clear;
    const float a_pixel = slope * std::hypot(nx * sx, ny * sy) / span;  // of the slope, 0 to 1
    const float t = std::clamp(0.5f + ((level - value[0]) / span - 0.5f) / std::max(a_pixel, 1e-4f), 0.0f, 1.0f);
    const __m128 low = exact(f, x + nx * place[0], y + ny * place[0]), high = exact(f, x + nx * place[1], y + ny * place[1]);
    const __m128 sharp = _mm_add_ps(low, times(_mm_sub_ps(high, low), t));
    return between(_mm_add_ps(base, times(_mm_sub_ps(sharp, base), edge)), lo, hi);
}

// The colours under what can hardly be seen are anything (mostly black): those of the nearest that can be seen instead.
// Not where it is no edge but a pane: nothing round it is clearer.
void fill_unseen(Field& colours, const Field& alpha, float from) {
    const int w = colours.w, h = colours.h;
    std::vector<uint8_t> known(static_cast<size_t>(w) * h);
    size_t seen = 0;
    const auto shows = [&](int x, int y) {
        const float a = _mm_cvtss_f32(*alpha.at(x, y));
        if (a > from || a <= 0.1f) return a > from;
        for (int j = -1; j <= 1; ++j) {
            for (int i = -1; i <= 1; ++i) {
                if (_mm_cvtss_f32(*alpha.at(std::clamp(x + i, 0, w - 1), std::clamp(y + j, 0, h - 1))) < a - 0.08f) return false;
            }
        }
        return true;
    };
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) seen += known[static_cast<size_t>(y) * w + x] = shows(x, y);
    }
    if (!seen || seen == known.size()) return;
    std::vector<int> next;
    const auto unknown_round = [&](int at, std::vector<int>& out) {
        for (int j = -1; j <= 1; ++j) {
            for (int i = -1; i <= 1; ++i) {
                const int x = at % w + i, y = at / w + j;
                if (x < 0 || y < 0 || x >= w || y >= h || known[static_cast<size_t>(y) * w + x]) continue;
                known[static_cast<size_t>(y) * w + x] = 2;  // in the list
                out.push_back(y * w + x);
            }
        }
    };
    for (int at = 0; at < w * h; ++at) {
        if (known[at] == 1) unknown_round(at, next);
    }
    while (!next.empty()) {
        for (const int at : next) {
            __m128 all = _mm_setzero_ps();
            float count = 0;
            for (int j = -1; j <= 1; ++j) {
                for (int i = -1; i <= 1; ++i) {
                    const int x = at % w + i, y = at / w + j;
                    if (x < 0 || y < 0 || x >= w || y >= h || known[static_cast<size_t>(y) * w + x] != 1) continue;
                    all = _mm_add_ps(all, *colours.at(x, y));
                    ++count;
                }
            }
            *colours.at(at % w, at / w) = times(all, 1 / std::max(count, 1.0f));
        }
        for (const int at : next) known[at] = 1;
        std::vector<int> after;
        for (const int at : next) unknown_round(at, after);
        next.swap(after);
    }
}

struct Disc {
    float x = 0, y = 0, r = 0;
};

// The outline is one plain disc, SA-MP's favourite: then it is known exactly.
bool is_disc(const Field& alpha, Disc& disc) {
    double all = 0, sx = 0, sy = 0;
    float top = 0;
    for (int y = 0; y < alpha.h; ++y) {
        for (int x = 0; x < alpha.w; ++x) {
            const float a = _mm_cvtss_f32(*alpha.at(x, y));
            all += a, sx += a * x, sy += a * y, top = std::max(top, a);
        }
    }
    if (all < 50 || top < 0.99f) return false;
    disc.x = static_cast<float>(sx / all), disc.y = static_cast<float>(sy / all);
    disc.r = static_cast<float>(std::sqrt(all / 3.14159265358979));
    double off = 0;
    int rim = 0;
    for (int y = 0; y < alpha.h; ++y) {
        for (int x = 0; x < alpha.w; ++x) {
            const float d = std::hypot(static_cast<float>(x) - disc.x, static_cast<float>(y) - disc.y);
            const float wrong = std::abs(std::clamp(disc.r - d + 0.5f, 0.0f, 1.0f) - _mm_cvtss_f32(*alpha.at(x, y)));
            if (wrong > 0.3f) return false;
            if (std::abs(d - disc.r) < 1.5f) off += wrong, ++rim;
        }
    }
    return rim && off / rim < 0.08;
}

}  // namespace

bool plain(const txd::Image& picture) {
    const size_t count = static_cast<size_t>(picture.width) * picture.height;
    if (picture.format != txd::Format::BGRA8 || !count || picture.data.size() < count * 4) return true;
    const uint32_t* p = reinterpret_cast<const uint32_t*>(picture.data.data());
    return std::all_of(p, p + count, [first = *p](uint32_t v) { return v == first; });
}

bool worth_it(const txd::Image& picture, float width, float height) {
    const float x = width / static_cast<float>(picture.width), y = height / static_cast<float>(picture.height);
    return std::max(x, y) > 1.15f && std::min(x, y) > 0.9f;
}

static txd::Image draw(const txd::Image& picture, const Place& place, const Manner& manner) {
    const int w = picture.width, h = picture.height;
    Field colours, alpha;
    colours.size(w, h);
    alpha.size(w, h);
    bool one_alpha = true;
    for (int y = 0; y < h; ++y) {
        const uint8_t* p = &picture.data[static_cast<size_t>(y) * picture.pitch];
        for (int x = 0; x < w; ++x, p += 4) {
            *colours.at(x, y) = _mm_mul_ps(_mm_setr_ps(p[0], p[1], p[2], 0), _mm_set1_ps(1.0f / 255));
            *alpha.at(x, y) = _mm_set_ss(static_cast<float>(p[3]) / 255);
            one_alpha &= p[3] == picture.data[3];
        }
    }
    if (!one_alpha) fill_unseen(colours, alpha, manner.seen);
    colours.repeat_rim();
    alpha.repeat_rim();
    bool one_colour = true;
    for (const __m128& t : colours.t) one_colour &= _mm_movemask_ps(_mm_cmpneq_ps(t, colours.t[0])) == 0;
    Disc disc;
    const bool round = !one_alpha && is_disc(alpha, disc);
    const Field colour_ways = one_colour ? Field() : ways(colours), alpha_ways = one_alpha || round ? Field() : ways(alpha);

    txd::Image out;
    out.name = picture.name;
    out.format = txd::Format::BGRA8;
    out.width = std::max(1, static_cast<int>(std::ceil(place.x1 - 0.001f)));
    out.height = std::max(1, static_cast<int>(std::ceil(place.y1 - 0.001f)));
    out.pitch = static_cast<uint32_t>(out.width) * 4;
    out.alpha = picture.alpha;
    out.data.resize(static_cast<size_t>(out.pitch) * out.height);
    const float sx = static_cast<float>(w) / (place.x1 - place.x0), sy = static_cast<float>(h) / (place.y1 - place.y0);
    const __m128 top = _mm_set1_ps(255), half = _mm_set1_ps(0.5f);
    for (int py = 0; py < out.height; ++py) {
        float v = (static_cast<float>(py) + 0.5f - place.y0) * sy;
        if (place.flip_y) v = static_cast<float>(h) - v;
        const float y = std::clamp(v, 0.0f, static_cast<float>(h)) - 0.5f;
        uint8_t* p = &out.data[static_cast<size_t>(py) * out.pitch];
        for (int px = 0; px < out.width; ++px, p += 4) {
            float u = (static_cast<float>(px) + 0.5f - place.x0) * sx;
            if (place.flip_x) u = static_cast<float>(w) - u;
            const float x = std::clamp(u, 0.0f, static_cast<float>(w)) - 0.5f;
            float a = _mm_cvtss_f32(*alpha.at(0, 0));
            if (round) {
                const float dx = x - disc.x, dy = y - disc.y, d = std::max(std::hypot(dx, dy), 1e-6f);
                a = std::clamp(0.5f + (disc.r - d) / std::max(std::hypot(dx / d * sx, dy / d * sy), 1e-6f), 0.0f, 1.0f);
            } else if (!one_alpha) {
                a = _mm_cvtss_f32(seen_at(alpha, alpha_ways, x, y, sx, sy, kAlpha));
            }
            const __m128 c = one_colour || a <= 0 ? exact(colours, x, y) : seen_at(colours, colour_ways, x, y, sx, sy, manner.colours);
            const __m128i whole = _mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(between(c, _mm_setzero_ps(), _mm_set1_ps(1)), top), half));
            const __m128i bytes = _mm_packus_epi16(_mm_packs_epi32(whole, whole), whole);
            const int bgr = _mm_cvtsi128_si32(bytes);
            p[0] = static_cast<uint8_t>(bgr), p[1] = static_cast<uint8_t>(bgr >> 8), p[2] = static_cast<uint8_t>(bgr >> 16);
            p[3] = static_cast<uint8_t>(std::clamp(a, 0.0f, 1.0f) * 255 + 0.5f);
        }
    }
    return out;
}

txd::Image at_size(const txd::Image& picture, const Place& place) { return draw(picture, place, kSprite); }

txd::Image larger(const txd::Image& picture, int times) {
    constexpr int kMore = 8;  // texels of the next one, on each side
    const int w = picture.width, h = picture.height, wide = w + 2 * kMore, high = h + 2 * kMore;
    txd::Image round;
    round.name = picture.name;
    round.format = txd::Format::BGRA8;
    round.width = wide;
    round.height = high;
    round.pitch = static_cast<uint32_t>(wide) * 4;
    round.alpha = picture.alpha;
    round.data.resize(static_cast<size_t>(round.pitch) * high);
    for (int y = 0; y < high; ++y) {
        const uint8_t* from = &picture.data[static_cast<size_t>((y - kMore % h + h) % h) * picture.pitch];
        uint8_t* to = &round.data[static_cast<size_t>(y) * round.pitch];
        for (int x = 0; x < wide; ++x) std::memcpy(to + static_cast<size_t>(x) * 4, from + static_cast<size_t>((x - kMore % w + w) % w) * 4, 4);
    }
    const txd::Image all = draw(round, {0, 0, static_cast<float>(wide * times), static_cast<float>(high * times)}, kInTheWorld);
    txd::Image out;
    out.name = picture.name;
    out.format = txd::Format::BGRA8;
    out.width = w * times;
    out.height = h * times;
    out.pitch = static_cast<uint32_t>(out.width) * 4;
    out.alpha = picture.alpha;
    out.data.resize(static_cast<size_t>(out.pitch) * out.height);
    for (int y = 0; y < out.height; ++y)
        std::memcpy(&out.data[static_cast<size_t>(y) * out.pitch],
                    &all.data[static_cast<size_t>(y + kMore * times) * all.pitch + static_cast<size_t>(kMore * times) * 4], out.pitch);
    return out;
}

}  // namespace sampde::enlarge
