#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

struct ImDrawList;
struct ImFont;
struct ImVec2;

namespace sampde::ui {

bool copy(const std::wstring& text);  // to the clipboard of Windows

// One line of text being typed, with a caret, a selection and the clipboard: the chat and the dialogs use it.
// It has no lock of its own.
class TextField {
public:
    explicit TextField(size_t limit) : limit_(limit) {}

    void clear() { set(std::wstring()); }
    void set(std::wstring text);  // the caret goes to its end
    const std::wstring& text() const { return text_; }
    bool empty() const { return text_.empty(); }
    size_t limit() const { return limit_; }

    void type(wchar_t c);  // control characters are ignored
    std::wstring before() const;     // what stands in front of the next character
    void put(size_t at, wchar_t c);  // another character in the place of the one there
    // Caret keys, Backspace, Delete, Ctrl+A/C/X/V. False: the key means nothing here. A hidden text is not copied.
    bool key(int vk, bool ctrl, bool shift, bool hidden = false);

    struct Look {
        ImFont* font = nullptr;
        float size = 0;
        uint32_t colour = 0xFFFFFFFF;     // 0xAABBGGRR, like ImGui's
        uint32_t selection = 0;
        uint32_t caret = 0xFFFFFFFF;      // no alpha: no caret
        bool hidden = false;              // a password: dots
    };
    // Render thread: the text between a and b, scrolled so that the caret is always in view.
    void draw(ImDrawList* list, const ImVec2& a, const ImVec2& b, const Look& look, double time);
    // The mouse at x, after draw: puts the caret there; extend keeps the other end of the selection.
    void point(float x, const Look& look, bool extend);

private:
    void erase_selection();
    void insert(const std::wstring& text);
    size_t word_from(size_t at, int step) const;
    std::wstring shown(bool hidden) const;
    float offset(const Look& look, size_t at) const;  // pixels from the start of the text to its character

    std::wstring text_;
    size_t limit_;
    size_t caret_ = 0;
    size_t anchor_ = 0;      // the other end of the selection
    float scroll_ = 0;       // pixels
    float origin_ = 0;       // where the text started when it was drawn last
    double moved_at_ = 0;    // the caret stays lit for a moment after it moved
    bool moved_ = true;
};

}  // namespace sampde::ui
