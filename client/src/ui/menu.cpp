#include "ui/menu.h"

#include <algorithm>
#include <bitset>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "settings.h"
#include "ui/chat.h"
#include "ui/classselect.h"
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

using settings::Key;

enum class Page { None, Help, Commands, Settings, Choice, Colour, Rcon, Quit };  // Colour: the palette

// What a page was opened for. Game thread only.
Page g_page = Page::None;
Page g_from = Page::Settings;  // where a choice goes back to
Key g_key = Key::Accent;       // what is chosen on Page::Choice
int g_row[2] = {};             // the row last used in the commands and in the settings
std::bitset<256> g_swallowed;

struct HelpRow {
    const char* keys;
    const char* what;
    int key;  // what the first button presses, 0 = nothing
};
constexpr HelpRow kHelp[] = {
    {"T или F6", "написать в чат или ввести команду, F6 ещё раз - закрыть", 'T'},
    {"TAB", "список игроков (нажать и сразу отпустить)", VK_TAB},
    {"F1", "эта справка", 0},
    {"F2", "команды клиента", VK_F2},
    {"F3", "настройки клиента", VK_F3},
    {"F4", "после следующей смерти снова выбрать персонажа", VK_F4},
    {"F5 (держать)", "пинг, потери пакетов и FPS вместо чата", VK_F5},
    {"F7", "сделать чат прозрачнее или скрыть", VK_F7},
    {"F8", "снимок экрана", VK_F8},
    {"PageUp, PageDown", "листать чат", 0},
    {"Вверх и вниз в чате", "прошлые сообщения и команды", 0},
    {"Y, N, H", "клавиши, которые читает сервер", 0},
};

struct CommandRow {
    const char* name;
    const char* what;
    Key key;  // the setting it changes; Count = none, it is just run
};
constexpr CommandRow kCommands[] = {
    {"/timestamp", "время перед сообщениями чата", Key::Timestamp},
    {"/fontsize", "размер текста, от -3 до 5", Key::FontStep},
    {"/pagesize", "сколько строк чата видно, от 10 до 20", Key::ChatLines},
    {"/fpslimit", "ограничение FPS, 0 - без него", Key::FpsLimit},
    {"/nametagstatus", "песочные часы у тех, кто свернул игру", Key::PausedSign},
    {"/dl", "данные машин рядом", Key::VehicleLabels},
    {"/save", "записать место в savedpositions.txt", Key::Count},
    {"/rs", "записать координаты в rawpositions.txt", Key::Count},
    {"/interior", "номер интерьера", Key::Count},
    {"/mem", "сколько памяти занимает игра", Key::Count},
    {"/rcon", "команда администратора сервера", Key::Count},
    {"/q", "выйти из игры", Key::Count},
};

struct SettingRow {
    const char* name;
    Key key;  // Count = back to the delivered settings
};
constexpr SettingRow kSettings[] = {
    {"Цвет кнопок", Key::Accent},
    {"Прозрачность окон", Key::WindowOpacity},
    {"Размер текста", Key::FontStep},
    {"Строк в чате", Key::ChatLines},
    {"Прозрачность чата (F7)", Key::ChatOpacity},
    {"Время в чате", Key::Timestamp},
    {"Ники над головой", Key::NameTags},
    {"Песочные часы у свернувших игру", Key::PausedSign},
    {"Ограничение FPS", Key::FpsLimit},
    {"Вернуть как было", Key::Count},
};

constexpr int kChatSteps[] = {100, 60, 30, 0};

bool is_switch(Key key) {
    return key == Key::Timestamp || key == Key::NameTags || key == Key::PausedSign || key == Key::VehicleLabels;
}

std::vector<int> choices(Key key) {
    switch (key) {
    case Key::WindowOpacity: return {100, 94, 85, 75, 65, 55, 40};
    case Key::FontStep: return {-3, -2, -1, 0, 1, 2, 3, 4, 5};
    case Key::ChatLines: return {10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20};
    case Key::ChatOpacity: return {std::begin(kChatSteps), std::end(kChatSteps)};
    case Key::FpsLimit: return {0, 30, 60, 75, 90, 120, 144, 165, 240};
    default: return {};
    }
}

std::string value_name(Key key, int value) {
    switch (key) {
    case Key::Accent: {
        for (const palette::Named& c : palette::kReady) {
            if (static_cast<int>(c.rgb) == value) return c.name;
        }
        char hex[8];
        snprintf(hex, sizeof(hex), "%06X", value);
        return hex;
    }
    case Key::WindowOpacity: return value == 100 ? "непрозрачные" : std::to_string(value) + " %";
    case Key::ChatOpacity: return value == 100 ? "обычный" : value == 0 ? "скрыт" : std::to_string(value) + " %";
    case Key::FontStep: return value == 0 ? "обычный" : (value > 0 ? "+" : "") + std::to_string(value);
    case Key::FpsLimit: return value == 0 ? "нет" : std::to_string(value);
    case Key::ChatLines: return std::to_string(value);
    default: return value ? "вкл" : "выкл";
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

constexpr uint32_t kTitle = 0xFFFFFF, kHead = 0x9AA0A8, kKeys = 0xFFFFFF;

void show(Page page, int style, const std::string& title, const char* button1, const char* button2, const std::string& body,
          int selected = 0) {
    g_page = page;
    dialog::show(dialog::kLocal + static_cast<int>(page), style, text::to_server(coloured(kTitle, title)),
                 text::to_server(button1), text::to_server(button2), text::to_server(body), selected);
}

void open(Page page, int selected = 0) {
    std::string body;
    switch (page) {
    case Page::Help:
        body = coloured(kHead, "Клавиша") + "\t" + coloured(kHead, "Что делает") + "\n";
        for (const HelpRow& r : kHelp) body += coloured(kKeys, r.keys) + "\t" + r.what + "\n";
        show(page, dialog::kTabListHeaders, "Что можно нажать", "Нажать", "Закрыть", body, selected);
        break;
    case Page::Commands:
        body = coloured(kHead, "Команда") + "\t" + coloured(kHead, "Что делает") + "\t" + coloured(kHead, "Сейчас") + "\n";
        for (const CommandRow& r : kCommands)
            body += coloured(kKeys, r.name) + "\t" + r.what + "\t" + (r.key == Key::Count ? " " : shown_value(r.key)) + "\n";
        show(page, dialog::kTabListHeaders, "Команды клиента", "Выполнить", "Закрыть", body, selected);
        break;
    case Page::Settings:
        body = coloured(kHead, "Настройка") + "\t" + coloured(kHead, "Сейчас") + "\n";
        for (const SettingRow& r : kSettings)
            body += coloured(kKeys, r.name) + "\t" + (r.key == Key::Count ? " " : shown_value(r.key)) + "\n";
        show(page, dialog::kTabListHeaders, "Настройки клиента", "Изменить", "Закрыть", body, selected);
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
            if (r.key == g_key) title = r.name;
        }
        if (title.empty()) {
            for (const CommandRow& r : kCommands) {
                if (r.key == g_key) title = r.name;
            }
        }
        show(page, dialog::kList, title, "Выбрать", "Назад", body, static_cast<int>(at));
        break;
    }
    case Page::Colour:
        g_page = page;
        palette::open(static_cast<uint32_t>(settings::get(Key::Accent)), "Цвет кнопок");
        break;
    case Page::Rcon:
        show(page, dialog::kInput, "RCON", "Отправить", "Назад", "Команда серверу, например: login пароль");
        break;
    case Page::Quit:
        show(page, dialog::kMessageBox, "Выход", "Выйти", "Остаться", "Выйти из игры?");
        break;
    default: break;
    }
}

int row_of(Page page) { return g_row[page == Page::Settings ? 1 : 0]; }

void change(Key key, Page from) {
    g_from = from;
    if (key == Key::Accent) {
        open(Page::Colour);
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
        break;
    }
    case VK_F4: classselect::ask_again(); break;
    case VK_F8: screenshot::request(); break;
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
    if (msg.message != WM_KEYDOWN || !overlay::active() || !overlay::hud_visible() || !loading::finished() || chat::typing()) return false;
    const Page page = page_of(key);
    if (page == Page::None && key != VK_F4 && key != VK_F5 && key != VK_F7 && key != VK_F8) return false;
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
