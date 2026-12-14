#include "Kit.h"
#include "AtomsCore.h"
#include <string.h>

namespace {
using namespace school;
using namespace calc::atoms;
using std::string;

enum class Page { Main, Letters, Symbols, Sheet };
Screen screen;
Keypad keypad;
lv_obj_t *parent = nullptr, *nameLabel, *massLabel, *massNo, *atomicNo, *symbol, *charge, *message;
std::array<lv_obj_t *, FieldCount> boxes{}, values{};
std::array<string, FieldCount> typed;
std::array<const char *, 36> symbols{};
int selected = Z;
Page page;
Result solved;
const char *const fields[] = {"Element", "Atomic # Z", "Mass # A", "Protons", "Neutrons", "Electrons", "Charge"};
const char *const numberKeys[] = {
    "7","8","9","±",LV_SYMBOL_BACKSPACE,"\n","4","5","6","−1","+1","\n","1","2","3","0","AC",""
};
const char *const alphabet[] = {
    "A","B","C","D","E","F","\n","G","H","I","K","L","M","\n","N","O","P","R","S","T","\n",
    "U","V","W","X","Y","Z",""
};

string swapText(string s, const char *from, const char *to) {
    for (size_t at = s.find(from); at != string::npos; at = s.find(from, at + strlen(to))) s.replace(at, strlen(from), to);
    return s;
}

string raised(const string &s) {
    static const char *const digits[] = {"⁰","¹","²","³","⁴","⁵","⁶","⁷","⁸","⁹"};
    string out;
    for (char c : s) out += c == '-' ? "⁻" : c == '+' ? "⁺" : digits[c - '0'];
    return out;
}

string friendly(string s) {
    s = swapText(s, "Sym says", "Element says");
    s = swapText(s, "p says", "protons say");
    s = swapText(s, "A-n says", "A − neutrons says");
    return swapText(s, "e+chg says", "electrons + charge says");
}

void showMain();
void showLetters();
void showSymbols(char letter);
void showSheet();

lv_obj_t *openPage(Page next) {
    page = next;
    keypad.forget();
    nameLabel = massLabel = massNo = atomicNo = symbol = charge = message = nullptr;
    boxes.fill(nullptr);
    values.fill(nullptr);
    return screen.open(parent);
}

std::optional<int64_t> read(int field) {
    const auto &s = typed[field];
    if (s.empty() || s == "-" || s == "+") return std::nullopt;
    if (field == Symbol) return calc::chem::atomicNumber(s);
    return std::strtoll(s.c_str(), nullptr, 10);
}

string displayField(int field) {
    if (!typed[field].empty()) {
        const auto q = read(field);
        return swapText(field == Charge && q ? chargeText(*q) : typed[field], "-", "−");
    }
    if (!solved.fields[field]) return {};
    const auto n = *solved.fields[field];
    if (field == Symbol) return calc::chem::elements[n - 1].symbol;
    if (field == Charge) return swapText(chargeText(n), "-", "−");
    return std::to_string(n) + (field == A && solved.estimated ? " est" : "");
}

void refresh() {
    Values g;
    for (int i = 0; i < FieldCount; ++i) g[i] = read(i);
    solved = solve(g);
    for (int i = 0; i < FieldCount; ++i) {
        setText(values[i], displayField(i));
        const auto ink = color(typed[i].empty() ? Ink::High : Ink::Normal);
        if (lv_obj_get_style_text_color(values[i], 0).full != ink.full)
            lv_obj_set_style_text_color(values[i], ink, 0);
    }
    if (solved.fields[Z]) {
        const auto z = *solved.fields[Z];
        const auto &el = calc::chem::elements[z - 1];
        setText(nameLabel, el.name);
        setText(massLabel, string(el.classMass) + " u");
        setText(massNo, std::to_string(*solved.fields[A]));
        setText(atomicNo, std::to_string(z));
        setText(symbol, el.symbol);
        setText(charge, raised(chargeSup(*solved.fields[Charge])));
        lv_point_t size;
        lv_txt_get_size(&size, el.symbol, &school_font_20, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        lv_obj_set_x(charge, 38 + size.x);
    } else {
        setText(nameLabel, "Pick an element");
        setText(massLabel, "Atomic mass");
        setText(massNo, "A");
        setText(atomicNo, "Z");
        setText(symbol, "X");
        setText(charge, "");
    }
    setText(message, !solved.error.empty() ? friendly(solved.error) :
            solved.fields[Z] ? kind(*solved.fields[Charge]) :
            "Type anything you know");
    const auto ink = color(solved.error.empty() ? Ink::Muted : Ink::Danger);
    if (lv_obj_get_style_text_color(message, 0).full != ink.full)
        lv_obj_set_style_text_color(message, ink, 0);
}

void selectField(int i) {
    if (i == Symbol) { showLetters(); return; }
    lv_obj_set_style_outline_width(boxes[selected], 0, 0);
    selected = i;
    lv_obj_set_style_outline_width(boxes[selected], 2, 0);
}

void numberKey(const char *key) {
    const string k = key;
    auto &s = typed[selected];
    if (k == "AC") s.clear();
    else if (k == LV_SYMBOL_BACKSPACE) editText(s, key);
    else if (k == "±") {
        if (selected != Charge) return;
        if (!s.empty() && s.front() == '-') s.erase(0, 1);
        else if (!s.empty() && s.front() == '+') s[0] = '-';
        else s.insert(0, 1, '-');
    } else if (k == "+1" || k == "−1") {
        const int64_t n = read(selected).value_or(solved.fields[selected].value_or(0)) + (k == "+1" ? 1 : -1);
        if (selected == Charge ? -99 <= n && n <= 99 : 0 <= n && n <= 999) s = std::to_string(n);
    } else {
        const bool sign = !s.empty() && (s[0] == '-' || s[0] == '+');
        editText(s, key, (selected == Charge ? 2 : 3) + sign);
    }
    refresh();
}

void showMain() {
    auto *p = openPage(Page::Main);
    auto *notation = panel(p, 8, 2, 224, 32, ui::theme.panel, 7);
    massNo = text(notation, 2, 1, 31, "", &school_font_12, Ink::High, LV_TEXT_ALIGN_RIGHT);
    atomicNo = text(notation, 2, 16, 31, "", &school_font_12, Ink::High, LV_TEXT_ALIGN_RIGHT);
    symbol = text(notation, 36, 5, 34, "", &school_font_20);
    charge = text(notation, 69, 3, 36, "", &school_font_16, Ink::High);
    nameLabel = text(notation, 104, 1, 116, "", &school_font_12, Ink::Normal, LV_TEXT_ALIGN_RIGHT);
    massLabel = text(notation, 104, 16, 116, "", &school_font_12, Ink::Muted, LV_TEXT_ALIGN_RIGHT);
    lv_obj_add_flag(notation, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(notation, [](lv_event_t *) { if (solved.fields[Z]) showSheet(); else showLetters(); }, LV_EVENT_CLICKED, nullptr);
    for (int i = 0; i < FieldCount; ++i) {
        auto *box = panel(p, 8 + i % 2 * 114, 37 + i / 2 * 33, 110, 30, ui::theme.panelHi, 8);
        boxes[i] = box;
        lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_outline_color(box, lv_color_hex(ui::theme.accent), 0);
        lv_obj_set_style_outline_pad(box, -2, 0);
        lv_obj_add_event_cb(box, [](lv_event_t *e) {
            selectField(int(reinterpret_cast<intptr_t>(lv_event_get_user_data(e))));
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(intptr_t(i)));
        text(box, 6, 7, 68, fields[i], &school_font_12, Ink::Muted);
        values[i] = text(box, 60, 7, 43, "", &school_font_12, Ink::Normal, LV_TEXT_ALIGN_RIGHT);
    }
    lv_obj_set_style_outline_width(boxes[selected], 2, 0);
    button(p, 122, 136, 110, 30, "Reset", [](lv_event_t *) {
        typed = {};
        selectField(Z);
        refresh();
    });
    message = text(p, 9, 169, 222, "", &school_font_12, Ink::Muted);
    keypad.open(p, numberKeys, numberKey, nullptr, 101);
    refresh();
}

void showLetters() {
    auto *p = openPage(Page::Letters);
    text(p, 9, 8, 222, "Pick the first letter", &school_font_16, Ink::High);
    button(p, 8, 38, 224, 34, "Enter atomic number", [](lv_event_t *) { selected = Z; showMain(); });
    keypad.open(p, alphabet, [](const char *key) { showSymbols(*key); }, nullptr, 182);
}

void showSymbols(char letter) {
    auto *p = openPage(Page::Symbols);
    const string heading = string("Elements starting with ") + letter;
    text(p, 9, 8, 222, heading.c_str(), &school_font_16, Ink::High);
    button(p, 8, 38, 224, 34, "All letters", [](lv_event_t *) { showLetters(); });
    int i = 0, n = 0;
    for (int z : calc::chem::candidates(letter)) {
        if (n && n % 6 == 0) symbols[i++] = "\n";
        symbols[i++] = calc::chem::elements[z - 1].symbol;
        ++n;
    }
    symbols[i] = "";
    keypad.open(p, symbols.data(), [](const char *key) { typed[Symbol] = key; showMain(); }, nullptr,
                std::max(50, ((n + 5) / 6) * 43));
}

void showSheet() {
    auto *p = openPage(Page::Sheet);
    text(p, 9, 8, 222, "Worksheet", &school_font_16, Ink::High);
    if (!solved.fields[Z]) {
        text(p, 9, 42, 222, solved.error.empty() ? "Nothing solved yet" : solved.error.c_str());
        return;
    }
    const int z = int(*solved.fields[Z]);
    const auto &el = calc::chem::elements[z - 1];
    text(p, 9, 35, 222, (string(el.name) + " · " + el.symbol + raised(chargeSup(*solved.fields[Charge]))).c_str());
    std::vector<std::pair<string, string>> rows = {
        {"Atomic number", std::to_string(z)}, {"Atomic mass", el.classMass},
        {"Rounded mass number", std::to_string(estimate(z))}
    };
    if (!solved.estimated) rows.emplace_back("Given mass number", std::to_string(*solved.fields[A]));
    for (int f : {Protons, Neutrons, Electrons}) rows.emplace_back(fields[f], std::to_string(*solved.fields[f]));
    for (size_t i = 0; i < rows.size(); ++i) {
        const int y = 62 + int(i) * 31;
        panel(p, 8, y, 224, 28, ui::theme.panel, 7);
        text(p, 16, y + 6, 152, rows[i].first.c_str(), &school_font_12);
        text(p, 167, y + 6, 57, rows[i].second.c_str(), &school_font_12, Ink::High, LV_TEXT_ALIGN_RIGHT);
    }
}

void open(lv_obj_t *p) { parent = p; selected = Z; typed = {}; showMain(); }

void close() {
    screen.forget(); keypad.forget();
    parent = nameLabel = massLabel = massNo = atomicNo = symbol = charge = message = nullptr;
    boxes.fill(nullptr); values.fill(nullptr);
    typed = {}; solved = {};
}

bool back() {
    if (page == Page::Main) return false;
    if (page == Page::Symbols) showLetters();
    else showMain();
    return true;
}
}

namespace games {
extern const App kAtomsApp{"atoms", "Atoms", "Z, A and charge", open, close, true, back};
}
