#include "Kit.h"
#include "UnitsCore.h"
#include "WorkView.h"
#include <string.h>

namespace {
using namespace school;
using namespace calc::units;

enum class Page { Main, Type, From, To, Base, Work };
Page page;
Screen screen;
Keypad keypad;
lv_obj_t *parent, *inputLabel, *answerLabel, *statusLabel;
int type, prefixUnit, targetUnit;
std::array<std::array<int, 2>, 10> selections;
std::string input;
Result answer;
const char *const numberKeys[] = {
    "7","8","9",LV_SYMBOL_BACKSPACE,"\n","4","5","6","×10^","\n","1","2","3","−","\n","0",".","Clear",""
};

int from() { return selections[type][0]; }
int to() { return selections[type][1]; }

std::string raiseDigits(const std::string &s) {
    static const char *const raised[] = {"⁰","¹","²","³","⁴","⁵","⁶","⁷","⁸","⁹"};
    string out;
    for (char c : s) out += digit(c) ? raised[c - '0'] : c == '-' ? "⁻" : "⁺";
    return out;
}

std::string displayNumber(const string &s) {
    const auto exp = s.find("x10^");
    if (!s.empty() && s[0] == '-') return "−" + displayNumber(s.substr(1));
    if (exp != string::npos) return s.substr(0, exp) + " × 10" + raiseDigits(s.substr(exp + 4));
    const auto e = s.find_first_of("eE");
    if (e != string::npos) return s.substr(0, e) + " × 10" + (e + 1 == s.size() ? "^" : raiseDigits(s.substr(e + 1)));
    const auto caret = s.find('^');
    if (caret != string::npos) return s.substr(0, caret) + raiseDigits(s.substr(caret + 1));
    return s;
}

std::string superscriptUnit(const char *symbol, int power) {
    string out = symbol;
    if (out.front() == 'u') out.replace(0, 1, "µ");
    return out + (power == 2 ? "²" : power == 3 ? "³" : "");
}

string prefixLabel(int pi, int ui) {
    const auto &u = prefixUnits[ui];
    return superscriptUnit((string(prefixes[pi].symbol) + u.symbol).c_str(), u.power);
}

string unitLabel(int index) {
    const auto &u = types[type].units[index];
    if (type == temperature && index < 2) return string("°") + u.symbol;
    return superscriptUnit(u.symbol, u.power);
}

string swapText(string s, const char *from, const char *to) {
    for (size_t at = s.find(from); at != string::npos; at = s.find(from, at + strlen(to))) s.replace(at, strlen(from), to);
    return s;
}

string pretty(string s) {
    return swapText(swapText(swapText(s, "x ", "× "), "- ", "− "), " s.f.", " sig figs");
}

string sideLabel(bool right) {
    const int index = right ? to() : from();
    return type ? unitLabel(index) : prefixLabel(index, right ? targetUnit : prefixUnit);
}

lv_obj_t *openPage(Page next, bool scroll = false) {
    page = next;
    keypad.forget();
    inputLabel = answerLabel = statusLabel = nullptr;
    return screen.open(parent, scroll);
}

void calculate() {
    if (input.empty()) { answer = {}; return; }
    answer = type ? convert(input, type, from(), to()) : convertPrefix(input, from(), to(), prefixUnit, targetUnit);
}

void refresh() {
    setText(inputLabel, input.empty() ? "Type a value" : displayNumber(input) + " " + sideLabel(false));
    calculate();
    setText(answerLabel, input.empty() || !answer.error.empty() ? "" : "= " + displayNumber(best(answer.value)) + " " + sideLabel(true));
    setText(statusLabel, input.empty() ? "" : !answer.error.empty() ? answer.error :
            "");
    const auto ink = answer.error.empty() ? Ink::Muted : Ink::Danger;
    const auto c = color(ink);
    if (lv_obj_get_style_text_color(statusLabel, 0).full != c.full) lv_obj_set_style_text_color(statusLabel, c, 0);
}

void numberKey(const char *key) {
    const string k(key);
    if (k == "Clear") input.clear();
    else if (k == "×10^") {
        if (!input.empty() && input.find('E') == string::npos) editText(input, "E", 18);
    } else if (k == "−") {
        const auto pos = input.find('E');
        const auto at = pos == string::npos ? 0 : pos + 1;
        if (at < input.size() && input[at] == '-') input.erase(at, 1);
        else if (input.size() < 18) input.insert(at, 1, '-');
    } else editText(input, key, 18);
    refresh();
}

void showMain();
void showTypes();
void showOptions(Page which);
void showWork();

void showMain() {
    auto *p = openPage(Page::Main);
    button(p, 8, 4, 110, 31, types[type].name, [](lv_event_t *) { showTypes(); });
    if (!type) {
        button(p, 122, 4, 110, 31, ("Base: " + prefixLabel(base, prefixUnit)).c_str(),
               [](lv_event_t *) { showOptions(Page::Base); });
    }
    button(p, 8, 39, 110, 31, ("From: " + sideLabel(false)).c_str(), [](lv_event_t *) { showOptions(Page::From); });
    button(p, 122, 39, 110, 31, ("To: " + sideLabel(true)).c_str(), [](lv_event_t *) { showOptions(Page::To); });
    inputLabel = text(p, 9, 72, 222, "", &school_font_14);
    answerLabel = text(p, 9, 92, 222, "", &school_font_16, Ink::High);
    statusLabel = text(p, 9, 94, 222, "", &school_font_12, Ink::Muted);
    button(p, 8, 114, 70, 31, "Swap", [](lv_event_t *) {
        std::swap(selections[type][0], selections[type][1]);
        if (!type) std::swap(prefixUnit, targetUnit);
        showMain();
    });
    if (!type && partner(targetUnit) != targetUnit)
        button(p, 83, 114, 73, 31, (prefixLabel(base, targetUnit) + " ↔ " + prefixLabel(base, partner(targetUnit))).c_str(),
               [](lv_event_t *) { targetUnit = partner(targetUnit); showMain(); });
    button(p, 162, 114, 70, 31, "Work", [](lv_event_t *) {
        if (input.empty()) setText(statusLabel, "Type a value to see the work");
        else if (answer.error.empty()) showWork();
    }, nullptr, true);
    keypad.open(p, numberKeys, numberKey, nullptr, 145);
    refresh();
}

void showTypes() {
    auto *p = openPage(Page::Type);
    text(p, 9, 8, 222, "Conversion type", &school_font_16, Ink::High);
    for (int i = 0; i < 10; ++i)
        button(p, 8 + i % 2 * 114, 37 + i / 2 * 43, 110, 38, types[i].name, [](lv_event_t *e) {
            type = int(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
            showMain();
        }, reinterpret_cast<void *>(intptr_t(i)), i == type);
}

void showOptions(Page which) {
    auto *p = openPage(which);
    text(p, 9, 8, 222, which == Page::Base ? "Base unit" : which == Page::To ? "Convert to" : "Convert from",
         &school_font_16, Ink::High);
    const int count = which == Page::Base ? 8 : type ? types[type].count : 13;
    const int selected = which == Page::Base ? prefixUnit : which == Page::To ? to() : from();
    for (int i = 0; i < count; ++i) {
        const string label = which == Page::Base ? prefixLabel(base, i) : type ? unitLabel(i) :
                             prefixLabel(i, which == Page::To ? targetUnit : prefixUnit);
        button(p, 8 + i % 3 * 76, 37 + i / 3 * 44, 72, 38, label.c_str(), [](lv_event_t *e) {
            const int i = int(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
            if (page == Page::Base) prefixUnit = targetUnit = i;
            else selections[type][page == Page::To] = i;
            showMain();
        }, reinterpret_cast<void *>(intptr_t(i)), i == selected);
    }
    if (which != Page::Base) {
        const string name = type ? types[type].units[selected].name :
                            string(selected == base ? "" : prefixes[selected].name) +
                            prefixUnits[which == Page::To ? targetUnit : prefixUnit].name;
        text(p, 9, 267, 222, name.c_str(), &school_font_12, Ink::Muted);
    }
}

void showWork() {
    if (type == temperature) {
        auto *p = openPage(Page::Work, true);
        text(p, 9, 8, 222, "Conversion work", &school_font_16, Ink::High);
        auto *first = text(p, 9, 31, 222, (displayNumber(input) + " " + sideLabel(false)).c_str());
        lv_obj_update_layout(first);
        int y = 41 + lv_obj_get_height(first);
        std::vector<TempStep> work;
        convert(input, type, from(), to(), &work);
        if (from() != to()) {
            text(p, 9, y, 222, pretty(tempFormulas[from()][to()]).c_str(), &school_font_14, Ink::High);
            y += 26;
        }
        for (const auto &s : work) {
            auto *step = text(p, 9, y, 222, (pretty(s.operation) + " = " + displayNumber(best(s.value))).c_str());
            lv_obj_update_layout(step);
            y += lv_obj_get_height(step) + 3;
            text(p, 9, y, 222, ("Keeps " + pretty(s.note)).c_str(), &school_font_12, Ink::Muted);
            y += 24;
        }
        text(p, 9, y + 4, 222, ("= " + displayNumber(best(answer.value)) + " " + sideLabel(true)).c_str(),
             &school_font_16, Ink::High);
        return;
    }

    auto *p = openPage(Page::Work, false);
    text(p, 9, 8, 222, "Conversion work", &school_font_16, Ink::High);
    int y = 34;
    WorkSpec spec;
    if (!type) {
        const int shift = answer.shift;
        const string direction = shift == 0 ? "The decimal stays in place" :
                                 "Move the decimal " + std::to_string(std::abs(shift)) + (shift > 0 ? " right" : " left");
        text(p, 9, 30, 222, direction.c_str(), &school_font_12, Ink::Muted);
        y = 50;
        const auto steps = prefixSteps(from(), to(), prefixUnit, targetUnit);
        spec.given = {displayNumber(input), sideLabel(false), !steps.empty()};
        for (size_t i = 0; i < steps.size(); ++i) {
            const auto &s = steps[i];
            spec.factors.push_back({
                {displayNumber(powerText(s.numerator)), prefixLabel(s.np, s.nu), i + 1 < steps.size()},
                {displayNumber(powerText(s.denominator)), prefixLabel(s.dp, s.du), true}
            });
        }
    } else {
        const auto steps = chain(type, from(), to());
        spec.given = {displayNumber(input), sideLabel(false), !steps.empty()};
        for (size_t i = 0; i < steps.size(); ++i) {
            const auto &s = steps[i];
            spec.factors.push_back({
                {displayNumber(s.numerator), unitLabel(s.from), i + 1 < steps.size()},
                {displayNumber(s.denominator), unitLabel(s.to), true}
            });
        }
    }
    spec.answer = {displayNumber(best(answer.value)), sideLabel(true), false};
    lv_obj_t *wv = workView(p, 8, y, 224, spec);
    y += lv_obj_get_height(wv) + 8;
    panel(p, 8, y, 224, 1, ui::theme.line);
    y += 7;
    lv_obj_t *ansBox = panel(p, 8, y, 224, 36, ui::theme.panel, 8);
    lv_obj_set_style_border_width(ansBox, 1, 0);
    lv_obj_set_style_border_color(ansBox, lv_color_hex(ui::theme.accent), 0);
    lv_obj_t *ansLbl = text(ansBox, 9, 7, 206, ("= " + displayNumber(best(answer.value)) + " " + sideLabel(true)).c_str(),
                            &school_font_16, Ink::High);
    lv_obj_update_layout(ansLbl);
    const int boxH = lv_obj_get_height(ansLbl) + 14;
    lv_obj_set_height(ansBox, boxH);
    const int bottom = y + boxH + 8;
    if (bottom > kHeight) {
        panel(p, 0, bottom, 1, 6, ui::theme.body);
        lv_obj_add_flag(p, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(p, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(p, LV_SCROLLBAR_MODE_ACTIVE);
        lv_obj_set_style_width(p, 4, LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_color(p, lv_color_hex(ui::theme.hi), LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_opa(p, LV_OPA_60, LV_PART_SCROLLBAR);
    }
}

void open(lv_obj_t *p) {
    parent = p;
    type = prefixUnit = targetUnit = 0;
    for (int i = 0; i < 10; ++i) selections[i] = {types[i].from, types[i].to};
    input.clear();
    showMain();
}

void close() {
    screen.forget(); keypad.forget();
    parent = inputLabel = answerLabel = statusLabel = nullptr;
    answer = {};
    string().swap(input);
}

bool back() {
    if (page == Page::Main) return false;
    showMain();
    return true;
}
}

namespace games {
extern const App kUnitsApp{"units", "Units", "Conversions", open, close, true, back};
}
