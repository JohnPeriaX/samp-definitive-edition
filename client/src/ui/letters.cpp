#include "ui/letters.h"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include FT_BBOX_H
#include FT_SIZES_H

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_map>

#include "log.h"
#include "ui/letterart.h"
#include "ui/overlay.h"

namespace sampde::letters {
namespace {

constexpr int kPhases = 4;          // a letter begins at one of so many places in a pixel
constexpr int kMostPixels = 640;    // larger ones are drawn that large and stretched
constexpr int kPageSize = 1024;
constexpr size_t kMostPages = 6;    // 4 MB each; with more it starts anew
constexpr float kSmallLetter = 26;  // pixels of a capital: below this its horizontal parts are laid on whole pixels

FT_Library g_library = nullptr;

struct Face {
    const std::vector<uint8_t>* file = nullptr;
    size_t size = 0;  // of the file, when it was opened
    FT_Face ft = nullptr;
    float height = 1;   // of the font, in its units
    float capital = 0;  // the height of an E in heights of the font
};

struct Font {
    Face faces[2];  // [1]: Cyrillic
    std::map<uint16_t, Shape> shapes;
};
Font g_fonts[4];
int g_generation = 1;

struct Page {
    overlay::Texture texture;
    int x = 0, y = 0, row = 0;  // where the next one goes, and how high the row is
};
std::vector<Page> g_pages;

struct Key {
    int32_t what = 0, kx = 0, ky = 0, edge = 0;
    bool operator==(const Key& o) const { return what == o.what && kx == o.kx && ky == o.ky && edge == o.edge; }
};
struct Hash {
    size_t operator()(const Key& k) const {
        uint64_t h = 1469598103934665603ull;
        for (const int32_t v : {k.what, k.kx, k.ky, k.edge}) h = (h ^ static_cast<uint32_t>(v)) * 1099511628211ull;
        return static_cast<size_t>(h ^ (h >> 32));
    }
};
struct Picture {
    void* view = nullptr;       // null: nothing to see
    float x = 0, y = 0;         // of its corner, from the whole pixel the letter begins at; y down
    float width = 0, height = 0;
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
};
std::unordered_map<Key, Picture, Hash> g_pictures;

void close(Face& face) {
    if (face.ft) FT_Done_Face(face.ft);
    face = Face{};
}

bool is_cyrillic(uint16_t letter) { return letter >= 0x400 && letter < 0x530; }

bool open(Face& face, const std::vector<uint8_t>* file) {
    close(face);
    face.file = file;
    face.size = file ? file->size() : 0;
    if (!face.size) return false;
    if (!g_library && FT_Init_FreeType(&g_library)) {
        g_library = nullptr;
        return false;
    }
    if (FT_New_Memory_Face(g_library, file->data(), static_cast<FT_Long>(file->size()), 0, &face.ft)) {
        face.ft = nullptr;
        return false;
    }
    FT_Select_Charmap(face.ft, FT_ENCODING_UNICODE);
    face.height = static_cast<float>(std::max(1, face.ft->ascender - face.ft->descender));
    return FT_IS_SCALABLE(face.ft);
}

Face& face_of(Font& font, uint16_t letter) { return font.faces[is_cyrillic(letter) && font.faces[1].ft ? 1 : 0]; }

// The outline of a letter at that many pixels for a unit of its font, times `fine`, moved by a part of a pixel.
// 26.6 pixels, y up. False: it has none.
bool outline(const Face& face, uint16_t letter, float kx, float ky, bool snapped, int fine, float move) {
    const FT_UInt index = FT_Get_Char_Index(face.ft, letter);
    if (!index) return false;
    const auto fixed = [](float v) { return static_cast<FT_Fixed>(std::lround(static_cast<double>(v) * 65536.0)); };
    float grow_x = kx * 64, grow_y = ky * 64;
    if (snapped) {
        FT_Size_RequestRec size = {};
        size.type = FT_SIZE_REQUEST_TYPE_SCALES;
        size.width = fixed(grow_x);
        size.height = fixed(grow_y);
        snapped = !FT_Request_Size(face.ft, &size) &&
                  !FT_Load_Glyph(face.ft, index, FT_LOAD_TARGET_LIGHT | FT_LOAD_FORCE_AUTOHINT | FT_LOAD_NO_BITMAP);
        grow_x = grow_y = 1;
    }
    if (!snapped) {
        grow_x = kx * 64;
        grow_y = ky * 64;
        if (FT_Load_Glyph(face.ft, index, FT_LOAD_NO_SCALE | FT_LOAD_NO_BITMAP)) return false;
    }
    FT_Outline& o = face.ft->glyph->outline;
    if (face.ft->glyph->format != FT_GLYPH_FORMAT_OUTLINE || o.n_points <= 0) return false;
    const FT_Matrix matrix = {fixed(grow_x * static_cast<float>(fine)), 0, 0, fixed(grow_y * static_cast<float>(fine))};
    FT_Outline_Transform(&o, &matrix);
    FT_Outline_Translate(&o, std::lround(move * 64 * static_cast<float>(fine)), 0);
    return true;
}

// Its picture, with room for the edge round it. x, y: of the corner, pixels of the screen, y down.
bool paint(const Face& face, uint16_t letter, float kx, float ky, bool snapped, float move, float edge_x, float edge_y,
           Cover& out, int& x, int& y) {
    const bool edge = edge_x > 0 || edge_y > 0;
    int fine = 1;
    if (edge) {
        if (!outline(face, letter, kx, ky, snapped, 1, move)) return false;
        FT_BBox box;
        FT_Outline_Get_CBox(&face.ft->glyph->outline, &box);
        const float area = (static_cast<float>(box.xMax - box.xMin) / 64 + 2 * edge_x) * (static_cast<float>(box.yMax - box.yMin) / 64 + 2 * edge_y);
        fine = area < 6000 ? 4 : 2;
    }
    if (!outline(face, letter, kx, ky, snapped, fine, move)) return false;
    FT_Outline& o = face.ft->glyph->outline;
    FT_BBox box;
    FT_Outline_Get_CBox(&o, &box);
    const auto whole = [&](FT_Pos v, bool up) {  // pixels of the screen
        const double p = static_cast<double>(v) / (64.0 * fine);
        return static_cast<int>(up ? std::ceil(p) : std::floor(p));
    };
    const int more_x = edge ? static_cast<int>(std::ceil(edge_x)) + 1 : 0, more_y = edge ? static_cast<int>(std::ceil(edge_y)) + 1 : 0;
    const int x0 = whole(box.xMin, false) - more_x, x1 = whole(box.xMax, true) + more_x;
    const int y0 = whole(box.yMin, false) - more_y, y1 = whole(box.yMax, true) + more_y;
    if (x1 <= x0 || y1 <= y0) return false;
    Cover big;
    big.width = (x1 - x0) * fine;
    big.height = (y1 - y0) * fine;
    big.data.resize(static_cast<size_t>(big.width) * static_cast<size_t>(big.height));
    FT_Outline_Translate(&o, -static_cast<FT_Pos>(x0) * 64 * fine, -static_cast<FT_Pos>(y0) * 64 * fine);
    FT_Bitmap bitmap = {};
    bitmap.rows = static_cast<unsigned>(big.height);
    bitmap.width = static_cast<unsigned>(big.width);
    bitmap.pitch = big.width;
    bitmap.buffer = big.data.data();
    bitmap.num_grays = 256;
    bitmap.pixel_mode = FT_PIXEL_MODE_GRAY;
    if (FT_Outline_Get_Bitmap(g_library, &o, &bitmap)) return false;
    out = edge ? edged(big, fine, edge_x, edge_y) : std::move(big);
    x = x0;
    y = -y1;
    return true;
}

// A place for a picture of that size, with a free pixel round it.
Page* room_for(int width, int height, int& x, int& y) {
    const int w = width + 1, h = height + 1;
    for (Page& p : g_pages) {
        if (p.x + w > kPageSize) {
            if (p.y + p.row + h > kPageSize) continue;
            p.x = 1;
            p.y += p.row;
            p.row = 0;
        }
        if (p.y + h > kPageSize) continue;
        x = p.x;
        y = p.y;
        p.x += w;
        p.row = std::max(p.row, h);
        return &p;
    }
    if (g_pages.size() >= kMostPages * 4) return nullptr;
    txd::Image image;
    image.name = "letters";
    image.format = txd::Format::BGRA8;
    image.width = image.height = kPageSize;
    image.pitch = kPageSize * 4;
    image.data.assign(static_cast<size_t>(image.pitch) * kPageSize, 0xFF);
    for (size_t i = 3; i < image.data.size(); i += 4) image.data[i] = 0;
    Page page;
    page.texture = overlay::create_texture(image);
    if (!page.texture.view) return nullptr;
    page.x = page.y = 1;
    g_pages.push_back(page);
    return width + 2 <= kPageSize && height + 2 <= kPageSize ? room_for(width, height, x, y) : nullptr;
}

Picture make(const Face& face, uint16_t letter, float kx, float ky, bool snapped, float move, float edge_x, float edge_y) {
    Cover cover;
    int x = 0, y = 0, at_x = 0, at_y = 0;
    if (!paint(face, letter, kx, ky, snapped, move, edge_x, edge_y, cover, x, y)) return {};
    Page* page = room_for(cover.width, cover.height, at_x, at_y);
    if (!page) return {};
    std::vector<uint8_t> pixels(cover.data.size() * 4, 0xFF);
    for (size_t i = 0; i < cover.data.size(); ++i) pixels[i * 4 + 3] = cover.data[i];
    overlay::update_texture(page->texture, at_x, at_y, cover.width, cover.height, pixels.data());
    Picture p;
    p.view = page->texture.view;
    p.x = static_cast<float>(x);
    p.y = static_cast<float>(y);
    p.width = static_cast<float>(cover.width);
    p.height = static_cast<float>(cover.height);
    p.u0 = static_cast<float>(at_x) / kPageSize;
    p.v0 = static_cast<float>(at_y) / kPageSize;
    p.u1 = static_cast<float>(at_x + cover.width) / kPageSize;
    p.v1 = static_cast<float>(at_y + cover.height) / kPageSize;
    return p;
}

void forget_pictures() {
    g_pictures.clear();
    for (Page& p : g_pages) overlay::free_texture(p.texture);
    g_pages.clear();
}

}  // namespace

void set_font(int font, const std::vector<uint8_t>* latin, const std::vector<uint8_t>* cyrillic) {
    Font& f = g_fonts[font];
    const std::vector<uint8_t>* files[2] = {latin, cyrillic == latin ? nullptr : cyrillic};
    bool changed = false;
    for (int i = 0; i < 2; ++i) {
        const size_t size = files[i] ? files[i]->size() : 0;
        if (f.faces[i].file == files[i] && f.faces[i].size == size) continue;
        changed = true;
        if (size && !open(f.faces[i], files[i])) SLOG("letters: font %d has a file that cannot be read", font);
        if (!size) close(f.faces[i]);
    }
    if (!changed) return;
    f.shapes.clear();
    ++g_generation;
    for (Face& face : f.faces) {
        FT_BBox box = {};
        if (face.ft && outline(face, face.ft == f.faces[0].ft ? 'E' : 0x415, 1.0f / 64, 1.0f / 64, false, 1, 0))
            FT_Outline_Get_BBox(&face.ft->glyph->outline, &box);
        face.capital = static_cast<float>(box.yMax - box.yMin) / face.height;
    }
}

int generation() { return g_generation; }

const Shape* shape(int font, uint16_t letter) {
    Font& f = g_fonts[std::clamp(font, 0, 3)];
    const auto known = f.shapes.find(letter);
    if (known != f.shapes.end()) return known->second.advance > 0 ? &known->second : nullptr;
    Shape s;
    const Face& face = face_of(f, letter);
    const FT_UInt index = face.ft ? FT_Get_Char_Index(face.ft, letter) : 0;
    if (index && !FT_Load_Glyph(face.ft, index, FT_LOAD_NO_SCALE | FT_LOAD_NO_BITMAP)) {
        s.advance = static_cast<float>(face.ft->glyph->metrics.horiAdvance) / face.height;
        FT_BBox box = {};
        if (face.ft->glyph->outline.n_points > 0 && !FT_Outline_Get_BBox(&face.ft->glyph->outline, &box)) {
            s.x0 = static_cast<float>(box.xMin) / face.height;
            s.x1 = static_cast<float>(box.xMax) / face.height;
            s.y0 = static_cast<float>(box.yMin) / face.height;
            s.y1 = static_cast<float>(box.yMax) / face.height;
        }
    }
    const Shape& kept = f.shapes.emplace(letter, s).first->second;
    return kept.advance > 0 ? &kept : nullptr;
}

void draw(ImDrawList* list, int font, uint16_t letter, float x, float y, float kx, float ky, uint32_t colour, float edge_x,
          float edge_y) {
    font = std::clamp(font, 0, 3);
    const Shape* s = shape(font, letter);
    if (!s || !s->visible() || kx == 0 || ky == 0 || !(colour >> 24)) return;
    const bool mirrored = kx < 0, upside_down = ky < 0;  // by a negative letter size
    kx = std::fabs(kx), ky = std::fabs(ky);
    const Face& face = face_of(g_fonts[font], letter);
    // A giant is drawn smaller and stretched.
    const float size = std::max((s->x1 - s->x0) * kx, (s->y1 - s->y0) * ky);
    const float stretch = std::max(1.0f, size / kMostPixels);
    kx /= stretch, ky /= stretch, edge_x /= stretch, edge_y /= stretch;
    const bool snapped = stretch == 1 && face.capital * ky < kSmallLetter;
    float px = x, py = y, move = 0;
    int phase = 0;
    if (stretch == 1 && !mirrored && !upside_down) {  // on whole pixels, the rest is in the picture
        const float at = std::floor(x * kPhases + 0.5f);
        px = std::floor(at / kPhases);
        phase = static_cast<int>(at - px * kPhases);
        move = static_cast<float>(phase) / kPhases;
        py = std::floor(y + 0.5f);
    }
    const auto steps = [](float v, float of_one) { return static_cast<int32_t>(std::lround(v * of_one)); };
    Key key;
    key.what = letter | font << 16 | phase << 18 | snapped << 21;
    key.kx = steps(kx, 64);
    key.ky = steps(ky, 64);
    key.edge = steps(edge_x, 16) << 16 | steps(edge_y, 16);
    auto found = g_pictures.find(key);
    if (found == g_pictures.end())
        found = g_pictures.emplace(key, make(face, letter, kx / face.height, ky / face.height, snapped, move, edge_x, edge_y)).first;
    const Picture& p = found->second;
    if (!p.view) return;
    const float to_x = mirrored ? -stretch : stretch, to_y = upside_down ? -stretch : stretch;
    list->AddImage(reinterpret_cast<ImTextureID>(p.view), ImVec2(px + p.x * to_x, py + p.y * to_y),
                   ImVec2(px + (p.x + p.width) * to_x, py + (p.y + p.height) * to_y), ImVec2(p.u0, p.v0), ImVec2(p.u1, p.v1), colour);
}

void before_frame() {
    static int made_for = 0;
    if (made_for == g_generation && g_pages.size() <= kMostPages) return;
    made_for = g_generation;
    forget_pictures();
}

Counts counts() { return {g_pictures.size(), g_pages.size()}; }

}  // namespace sampde::letters
