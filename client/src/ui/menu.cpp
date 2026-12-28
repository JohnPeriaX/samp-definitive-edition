#include "ui/menu.h"

#include <algorithm>
#include <bitset>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "lang.h"
#include "langfiles.h"
#include "settings.h"
#include "ui/chat.h"
#include "ui/classselect.h"
#include "ui/kills.h"
#include "ui/loading.h"
#include "ui/netstats.h"
#include "ui/overlay.h"
#include "ui/palette.h"
#include "ui/scoreboard.h"
#include "ui/screenshot.h"
#include "ui/text.h"
#include "ui/theme.h"

namespace sampde::menu {
namespace {

using lang::Id;
using lang::tr;
using settings::Key;

enum class Page { None, Help, Commands, Settings, Choice, Colour, Language, Rcon, Quit };  // Colour: the palette

// What a page was opened for. Game thread only.
Page g_page = Page::None;
Page g_from = Page::Settings;  // where a choice goes back to
Key g_key = Key::Accent;       // what is chosen on Page::Choice
int g_row[2] = {};             // the row last used in the commands and in the settings
std::vector<std::string> g_languages;  // on Page::Language after the first row, which is "as the game"
std::bitset<256> g_swallowed;

struct HelpRow {
    const char* keys;  // null: they have words in them, named
    Id named;
    Id what;
    int key;  // what the first button presses, 0 = nothing
};
constexpr HelpRow kHelp[] = {
    {nullptr, Id::key_chat, Id::help_chat, 'T'},
    {"TAB", {}, Id::help_players, VK_TAB},
    {"F1", {}, Id::help_help, 0},
    {"F2", {}, Id::help_commands, VK_F2},
    {"F3", {}, Id::help_settings, VK_F3},
    {"F4", {}, Id::help_class, VK_F4},
    {nullptr, Id::key_network, Id::help_network, VK_F5},
    {"F7", {}, Id::help_fade, VK_F7},
    {"F8", {}, Id::help_screenshot, VK_F8},
    {"F9", {}, Id::help_kills, VK_F9},
    {"PageUp, PageDown", {}, Id::help_scroll, 0},
    {nullptr, Id::key_history, Id::help_history, 0},
    {"G", {}, Id::help_passenger, 0},
    {nullptr, Id::key_lean, Id::help_lean, 0},
    {"Y, N, H", {}, Id::help_server_keys, 0},
};

struct CommandRow {
    const char* name;
    Id what;
    Key key;  // the setting it changes; Count = none, it is just run
};
constexpr CommandRow kCommands[] = {
    {"/timestamp", Id::command_timestamp, Key::Timestamp},
    {"/fontsize", Id::command_fontsize, Key::FontStep},
    {"/pagesize", Id::command_pagesize, Key::ChatLines},
    {"/fpslimit", Id::command_fpslimit, Key::FpsLimit},
    {"/nametagstatus", Id::command_nametagstatus, Key::PausedSign},
    {"/headmove", Id::command_headmove, Key::HeadMove},
    {"/dl", Id::command_dl, Key::VehicleLabels},
    {"/ctd", Id::command_ctd, Key::CameraTarget},
    {"/save", Id::command_save, Key::Count},
    {"/rs", Id::command_rs, Key::Count},
    {"/interior", Id::command_interior, Key::Count},
    {"/mem", Id::command_mem, Key::Count},
    {"/rcon", Id::command_rcon, Key::Count},
    {"/q", Id::command_q, Key::Count},
};

struct SettingRow {
    Id name;
    Key key;  // Count = none: the language, and back to the delivered settings
};
constexpr SettingRow kSettings[] = {
    {Id::setting_language, Key::Count},
    {Id::setting_accent, Key::Accent},
    {Id::setting_window_opacity, Key::WindowOpacity},
    {Id::setting_font_size, Key::FontStep},
    {Id::setting_chat_lines, Key::ChatLines},
    {Id::setting_chat_opacity, Key::ChatOpacity},
    {Id::setting_timestamp, Key::Timestamp},
    {Id::setting_name_tags, Key::NameTags},
    {Id::setting_paused_sign, Key::PausedSign},
    {Id::setting_fps_limit, Key::FpsLimit},
    {Id::setting_stream_volume, Key::StreamVolume},
    {Id::setting_heli_keys, Key::HeliKeys},
    {Id::setting_list_memory, Key::ListMemory},
    {Id::setting_reset, Key::Count},
};

constexpr int kChatSteps[] = {100, 60, 30, 0};

bool is_switch(Key key) {
    return key == Key::Timestamp || key == Key::NameTags || key == Key::PausedSign || key == Key::VehicleLabels ||
           key == Key::HeadMove || key == Key::CameraTarget || key == Key::ListMemory;
}

std::vector<int> choices(Key key) {
    switch (key) {
    case Key::WindowOpacity: return {100, 94, 85, 75, 65, 55, 40};
    case Key::FontStep: return {-3, -2, -1, 0, 1, 2, 3, 4, 5};
    case Key::ChatLines: return {10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20};
    case Key::ChatOpacity: return {std::begin(kChatSteps), std::end(kChatSteps)};
    case Key::FpsLimit: return {0, 30, 60, 75, 90, 120, 144, 165, 240, 360};
    case Key::StreamVolume: return {0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100};
    case Key::HeliKeys: return {0, 1};
    default: return {};
    }
}

std::string percent(int value) { return tr(Id::percent, {{"number", std::to_string(value)}}); }

std::string value_name(Key key, int value) {
    switch (key) {
    case Key::Accent: {
        for (const palette::Named& c : palette::kReady) {
            if (static_cast<int>(c.rgb) == value) return tr(c.name);
        }
        char hex[8];
        snprintf(hex, sizeof(hex), "%06X", value);
        return hex;
    }
    case Key::WindowOpacity: return value == 100 ? tr(Id::value_solid) : percent(value);
    case Key::ChatOpacity: return value == 100 ? tr(Id::value_normal) : value == 0 ? tr(Id::value_hidden) : percent(value);
    case Key::FontStep: return value == 0 ? tr(Id::value_normal) : (value > 0 ? "+" : "") + std::to_string(value);
    case Key::FpsLimit: return value == 0 ? tr(Id::value_no_limit) : std::to_string(value);
    case Key::ChatLines: return std::to_string(value);
    case Key::StreamVolume: return percent(value);
    case Key::HeliKeys: return tr(value ? Id::value_keys_original : Id::value_keys_game);
    default: return tr(value ? Id::word_on : Id::word_off);
    }
}

std::string coloured(uint32_t rgb, const std::string& text) {
    char code[16];
    snprintf(code, sizeof(code), "{%06X}", rgb & 0xFFFFFF);
    return code + text;
}

// A colour as a word, readable on the dark window.
std::string colour_text(uint32_t rgb, const std::string& text) { return coloured(theme::mix(rgb, 0xFFFFFF, 0.25f), text); }

std::string shown_value(Key key) {
    const int value = settings::get(key);
    if (key == Key::Accent) return colour_text(static_cast<uint32_t>(value), value_name(key, value));
    if (is_switch(key)) {  // "on" in the colour of the buttons
        const uint32_t on = theme::mix(static_cast<uint32_t>(settings::get(Key::Accent)), 0xFFFFFF, 0.3f);
        return coloured(value ? on : 0x8A9099, value_name(key, value));
    }
    return coloured(0xFFFFFF, value_name(key, value));
}

std::string setting_value(const SettingRow& row) {
    if (row.key == Key::StreamVolume) return coloured(0x8A9099, tr(Id::value_temporarily_disabled));
    if (row.key != Key::Count) return shown_value(row.key);
    if (row.name != Id::setting_language) return " ";
    const std::string name = tr(Id::language_name);
    return coloured(0xFFFFFF, langfiles::chosen().empty() ? tr(Id::value_as_the_game, {{"language", name}}) : name);
}

constexpr uint32_t kTitle = 0xFFFFFF, kHead = 0x9AA0A8, kKeys = 0xFFFFFF;

void show(Page page, int style, const std::string& title, Id button1, Id button2, const std::string& body, int selected = 0) {
    g_page = page;
    dialog::show(dialog::kLocal + static_cast<int>(page), style, coloured(kTitle, title), tr(button1), tr(button2), body, selected);
}

void open(Page page, int selected = 0) {
    std::string body;
    switch (page) {
    case Page::Help:
        body = coloured(kHead, tr(Id::help_key)) + "\t" + coloured(kHead, tr(Id::help_what)) + "\n";
        for (const HelpRow& r : kHelp) body += coloured(kKeys, r.keys ? r.keys : tr(r.named)) + "\t" + tr(r.what) + "\n";
        show(page, dialog::kTabListHeaders, tr(Id::help_title), Id::help_press, Id::button_close, body, selected);
        break;
    case Page::Commands:
        body = coloured(kHead, tr(Id::commands_name)) + "\t" + coloured(kHead, tr(Id::help_what)) + "\t" +
               coloured(kHead, tr(Id::commands_now)) + "\n";
        for (const CommandRow& r : kCommands)
            body += coloured(kKeys, r.name) + "\t" + tr(r.what) + "\t" + (r.key == Key::Count ? " " : shown_value(r.key)) + "\n";
        show(page, dialog::kTabListHeaders, tr(Id::commands_title), Id::commands_run, Id::button_close, body, selected);
        break;
    case Page::Settings:
        body = coloured(kHead, tr(Id::settings_name)) + "\t" + coloured(kHead, tr(Id::commands_now)) + "\n";
        for (const SettingRow& r : kSettings) body += coloured(kKeys, tr(r.name)) + "\t" + setting_value(r) + "\n";
        show(page, dialog::kTabListHeaders, tr(Id::settings_title), Id::settings_change, Id::button_close, body, selected);
        break;
    case Page::Choice: {
        const std::vector<int> all = choices(g_key);
        const int now = settings::get(g_key);
        size_t at = 0;
        for (size_t i = 0; i < all.size(); ++i) {
            body += coloured(kKeys, value_name(g_key, all[i])) + "\n";
            if (std::abs(all[i] - now) < std::abs(all[at] - now)) at = i;
        }
        std::string title;
        for (const SettingRow& r : kSettings) {
            if (r.key == g_key) title = tr(r.name);
        }
        if (title.empty()) {
            for (const CommandRow& r : kCommands) {
                if (r.key == g_key) title = r.name;
            }
        }
        show(page, dialog::kList, title, Id::button_choose, Id::button_back, body, static_cast<int>(at));
        break;
    }
    case Page::Colour:
        g_page = page;
        palette::open(static_cast<uint32_t>(settings::get(Key::Accent)), tr(Id::setting_accent));
        break;
    case Page::Language: {
        overlay::name_every_language();
        const std::string now = langfiles::chosen();
        body = coloured(kKeys, tr(Id::value_as_the_game, {{"language", langfiles::name_as_the_game()}})) + "\n";
        g_languages.clear();
        int at = 0;
        for (const langfiles::Language& l : langfiles::all()) {
            g_languages.push_back(l.tag);
            if (l.tag == now) at = static_cast<int>(g_languages.size());
            body += coloured(kKeys, l.name) + coloured(kHead, "  " + l.tag) + "\n";
        }
        show(page, dialog::kList, tr(Id::setting_language), Id::button_choose, Id::button_back, body, at);
        break;
    }
    case Page::Rcon:
        show(page, dialog::kInput, "RCON", Id::rcon_send, Id::button_back, tr(Id::rcon_text));
        break;
    case Page::Quit:
        show(page, dialog::kMessageBox, tr(Id::quit_title), Id::quit_leave, Id::quit_stay, tr(Id::quit_text));
        break;
    default: break;
    }
}

int row_of(Page page) { return g_row[page == Page::Settings ? 1 : 0]; }

void change(Key key, Page from) {
    g_from = from;
    if (key == Key::Accent) {
        open(Page::Colour);
    } else if (key == Key::StreamVolume) {
        open(from, row_of(from));
    } else if (is_switch(key)) {
        settings::toggle(key);
        open(from, row_of(from));
    } else {
        g_key = key;
        open(Page::Choice);
    }
}

// A function key, or the row of the help for it.
void press(int key) {
    switch (key) {
    case VK_F1: open(Page::Help); break;
    case VK_F2: open(Page::Commands, g_row[0]); break;
    case VK_F3: open(Page::Settings, g_row[1]); break;
    case VK_F5:
        if (GetAsyncKeyState(VK_F5) & 0x8000) netstats::hold(true);  // shown while it is held
        else netstats::toggle();                                      // from the help
        break;
    case VK_F7: {
        const int now = settings::get(Key::ChatOpacity);
        int next = kChatSteps[0];
        for (const int step : kChatSteps) {
            if (step < now) {
                next = step;
                break;
            }
        }
        settings::set(Key::ChatOpacity, next);
        // The key lies between F6 and F8: who hits it by chance sees why the chat has gone.
        chat::note(std::string(tr(Id::setting_chat_opacity)) + ": " + value_name(Key::ChatOpacity, next));
        break;
    }
    case VK_F4: classselect::ask_again(); break;
    case VK_F8: screenshot::request(); break;
    case VK_F9: kills::toggle(); break;
    case VK_TAB: scoreboard::open(); break;
    case 'T': chat::open(); break;
    default: break;
    }
}

Page page_of(size_t key) {
    return key == VK_F1 ? Page::Help : key == VK_F2 ? Page::Commands : key == VK_F3 ? Page::Settings : Page::None;
}

}  // namespace

bool handle_message(const MSG& msg) {
    const size_t key = msg.wParam & 0xFF;
    if (msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP) {
        if (key == VK_F5) netstats::hold(false);
        const bool hide = g_swallowed.test(key);
        g_swallowed.reset(key);
        return hide;
    }
    if ((msg.message != WM_KEYDOWN && msg.message != WM_SYSKEYDOWN) || !overlay::active() || !overlay::hud_visible() || !loading::finished() || chat::typing()) return false;
    const Page page = page_of(key);
    if (page == Page::None && key != VK_F4 && key != VK_F5 && key != VK_F7 && key != VK_F8 && key != VK_F9) return false;
    g_swallowed.set(key);
    if (msg.lParam & 0x40000000) return true;  // held
    if (page != Page::None && palette::is_open()) {
        palette::close();
        g_page = Page::None;
        if (page == Page::Settings) return true;  // the palette is a part of the settings: F3 closes it
    }
    if (page != Page::None && dialog::is_open()) {
        if (!dialog::is_local()) return true;  // the server waits for an answer
        if (g_page == page) {  // the same key again closes it
            g_page = Page::None;
            dialog::hide();
            return true;
        }
    }
    if (page != Page::None) scoreboard::close();
    press(static_cast<int>(key));
    return true;
}

void answered(const dialog::Response& answer) {
    const Page page = g_page;
    if (answer.id != dialog::kLocal + static_cast<int>(page)) return;  // another one has been opened since
    g_page = Page::None;
    const bool yes = answer.button == 1;
    const size_t row = static_cast<size_t>(std::max(answer.list_item, 0));
    switch (page) {
    case Page::Help:
        if (!yes || row >= std::size(kHelp)) break;
        if (kHelp[row].key) press(kHelp[row].key);
        else open(Page::Help, static_cast<int>(row));
        break;
    case Page::Commands:
        if (!yes || row >= std::size(kCommands)) break;
        g_row[0] = static_cast<int>(row);
        if (kCommands[row].key != Key::Count) change(kCommands[row].key, Page::Commands);
        else if (kCommands[row].name == std::string("/rcon")) open(Page::Rcon);
        else if (kCommands[row].name == std::string("/q")) open(Page::Quit);
        else chat::submit(kCommands[row].name);
        break;
    case Page::Settings:
        if (!yes || row >= std::size(kSettings)) break;
        g_row[1] = static_cast<int>(row);
        if (kSettings[row].key != Key::Count) {
            change(kSettings[row].key, Page::Settings);
        } else if (kSettings[row].name == Id::setting_language) {
            open(Page::Language);
        } else {
            settings::reset();
            open(Page::Settings, static_cast<int>(row));
        }
        break;
    case Page::Choice: {
        const std::vector<int> all = choices(g_key);
        if (yes && row < all.size()) settings::set(g_key, all[row]);
        open(g_from, row_of(g_from));
        break;
    }
    case Page::Language:
        if (yes && row <= g_languages.size()) langfiles::choose(row ? g_languages[row - 1] : std::string());
        open(Page::Settings, g_row[1]);
        break;
    case Page::Rcon:
        if (yes && !answer.text.empty()) chat::submit("/rcon " + answer.text);
        else open(Page::Commands, g_row[0]);
        break;
    case Page::Quit:
        if (yes) chat::submit("/q");
        else open(Page::Commands, g_row[0]);
        break;
    default: break;
    }
}

void tick() {
    palette::Result result;
    if (palette::take_result(result)) {
        if (result.chosen) settings::set(Key::Accent, static_cast<int>(result.rgb));
        if (g_page == Page::Colour) open(g_from, row_of(g_from));
    }
    if (palette::is_open() && dialog::is_open() && !dialog::is_local()) {  // the server wants an answer first
        palette::close();
        if (g_page == Page::Colour) g_page = Page::None;
    }
}

}  // namespace sampde::menu
