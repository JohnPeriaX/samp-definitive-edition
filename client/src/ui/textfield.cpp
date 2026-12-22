#include "ui/textfield.h"

#include <windows.h>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cwctype>
#include <utility>

#include "ui/text.h"

namespace sampde::ui {
namespace {

std::wstring from_clipboard() {
    std::wstring out;
    if (!OpenClipboard(nullptr)) return out;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
        if (const auto* text = static_cast<const wchar_t*>(GlobalLock(h))) {
            out.assign(text, wcsnlen(text, std::min<size_t>(GlobalSize(h) / sizeof(wchar_t), 4096)));
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return out;
}

}  // namespace

bool copy(const std::wstring& text) {
    if (text.empty() || !OpenClipboard(nullptr)) return false;
    EmptyClipboard();
    bool there = false;
    const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    if (HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes)) {
        if (void* to = GlobalLock(mem)) {
            memcpy(to, text.c_str(), bytes);
            GlobalUnlock(mem);
        }
        there = SetClipboardData(CF_UNICODETEXT, mem) != nullptr;
        if (!there) GlobalFree(mem);
    }
    CloseClipboard();
    return there;
}

void TextField::set(std::wstring text) {
    text_ = std::move(text);
    if (text_.size() > limit_) text_.resize(limit_);
    caret_ = anchor_ = text_.size();
    scroll_ = 0;
    moved_ = true;
}

void TextField::erase_selection() {
    const size_t from = std::min(caret_, anchor_), to = std::max(caret_, anchor_);
    text_.erase(from, to - from);
    caret_ = anchor_ = from;
}

void TextField::insert(const std::wstring& text) {
    erase_selection();
    for (wchar_t c : text) {
        if (c == L'\n' || c == L'\r' || c == L'\t') c = L' ';
        if (c < 32 || c == 127 || text_.size() >= limit_) continue;
        text_.insert(text_.begin() + static_cast<std::ptrdiff_t>(caret_), c);
        ++caret_;
    }
    anchor_ = caret_;
    moved_ = true;
}

void TextField::type(wchar_t c) {
    if (c >= 32 && c != 127) insert(std::wstring(1, c));
}

std::wstring TextField::before() const { return text_.substr(0, std::min(caret_, anchor_)); }

void TextField::put(size_t at, wchar_t c) {
    if (at < text_.size()) text_[at] = c;
}

// The next start of a word in front of or behind the place.
size_t TextField::word_from(size_t at, int step) const {
    auto space = [&](size_t i) { return iswspace(text_[i]) != 0; };
    if (step < 0) {
        while (at > 0 && space(at - 1)) --at;
        while (at > 0 && !space(at - 1)) --at;
    } else {
        while (at < text_.size() && !space(at)) ++at;
        while (at < text_.size() && space(at)) ++at;
    }
    return at;
}

bool TextField::key(int vk, bool ctrl, bool shift, bool hidden) {
    const size_t end = text_.size();
    auto go = [&](size_t to) {
        caret_ = to;
        if (!shift) anchor_ = to;
    };
    const bool selected = caret_ != anchor_;
    switch (vk) {
    case VK_LEFT:
        if (selected && !shift && !ctrl) go(std::min(caret_, anchor_));
        else go(ctrl ? word_from(caret_, -1) : caret_ > 0 ? caret_ - 1 : 0);
        break;
    case VK_RIGHT:
        if (selected && !shift && !ctrl) go(std::max(caret_, anchor_));
        else go(ctrl ? word_from(caret_, 1) : std::min(caret_ + 1, end));
        break;
    case VK_HOME: go(0); break;
    case VK_END: go(end); break;
    case VK_BACK:
        if (!selected) anchor_ = ctrl ? word_from(caret_, -1) : caret_ > 0 ? caret_ - 1 : 0;
        erase_selection();
        break;
    case VK_DELETE:
        if (!selected) anchor_ = ctrl ? word_from(caret_, 1) : std::min(caret_ + 1, end);
        erase_selection();
        break;
    default:
        if (!ctrl) return false;
        if (vk == 'A') {
            anchor_ = 0;
            caret_ = end;
        } else if (vk == 'V') {
            insert(from_clipboard());
        } else if (vk == 'C' || vk == 'X') {
            if (selected && !hidden) copy(text_.substr(std::min(caret_, anchor_), caret_ > anchor_ ? caret_ - anchor_ : anchor_ - caret_));
            if (vk == 'X' && !hidden) erase_selection();
        } else {
            return false;
        }
        break;
    }
    moved_ = true;
    return true;
}

std::wstring TextField::shown(bool hidden) const { return hidden ? std::wstring(text_.size(), L'\x2022') : text_; }

float TextField::offset(const Look& look, size_t at) const {
    const std::string part = text::utf8(shown(look.hidden).substr(0, at));
    return look.font->CalcTextSizeA(look.size, FLT_MAX, 0.0f, part.c_str()).x;
}

void TextField::draw(ImDrawList* list, const ImVec2& a, const ImVec2& b, const Look& look, double time) {
    if (moved_) {
        moved_ = false;
        moved_at_ = time;
    }
    const float thick = std::max(1.0f, std::round(look.size / 11.0f));
    const float room = std::max(1.0f, b.x - a.x - thick);
    const float caret = std::round(offset(look, caret_)), whole = offset(look, text_.size());
    scroll_ = std::clamp(scroll_, caret - room, caret);
    scroll_ = std::clamp(scroll_, 0.0f, std::max(0.0f, whole - room));
    origin_ = std::round(a.x - scroll_);
    const float y = std::round((a.y + b.y - look.size) / 2);

    list->PushClipRect(a, ImVec2(b.x + thick, b.y), true);
    if (caret_ != anchor_ && look.selection) {
        const float x0 = origin_ + offset(look, std::min(caret_, anchor_)), x1 = origin_ + offset(look, std::max(caret_, anchor_));
        list->AddRectFilled(ImVec2(x0, y - thick), ImVec2(x1, y + look.size + thick), look.selection);
    }
    list->AddText(look.font, look.size, ImVec2(origin_, y), look.colour, text::utf8(shown(look.hidden)).c_str());
    if (look.caret >> 24 && std::fmod(time - moved_at_, 1.06) < 0.53)
        list->AddRectFilled(ImVec2(origin_ + caret, y), ImVec2(origin_ + caret + thick, y + look.size), look.caret);
    list->PopClipRect();
}

void TextField::point(float x, const Look& look, bool extend) {
    size_t at = 0;
    float before = 0;
    for (; at < text_.size(); ++at) {
        const float after = offset(look, at + 1);
        if (x - origin_ < (before + after) / 2) break;
        before = after;
    }
    if (caret_ != at) moved_ = true;
    caret_ = at;
    if (!extend) anchor_ = at;
}

}  // namespace sampde::ui
