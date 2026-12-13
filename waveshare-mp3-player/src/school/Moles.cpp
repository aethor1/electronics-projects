#include "Kit.h"
#include "MolesCore.h"
#include <array>

namespace {
using namespace school;
using namespace calc::moles;

enum class Page { Menu, Formula, Lazy, Counts, Problem, Choice, Answer, Mass };
enum class Keys { Common, Digits, Letters, Symbols };
Screen screen;
Keypad keypad;
lv_obj_t *parent, *entry, *message;
std::string formula, value;
Compound compound;
Result result;
Entity given{Grams, 0}, target{Mol, 0};
Page page;
Keys keyset;
bool lazy = false;
int choice = 0, offset = 0;
std::vector<ElementCount> counts;
std::array<lv_obj_t *, 5> countLabels{};
std::array<const char *, 36> symbolKeys{};
char letter = 'A';

const char *const commonKeys[] = {
    "H","C","N","O","Na","Cl","\n","K","Ca","Mg","S","P","Fe","\n","Cu","Zn","Al","Br","I","F","\n",
    "A–Z","123",LV_SYMBOL_BACKSPACE,"\n","Clear","Continue",""
};
const char *const lazyKeys[] = {
    "H","C","N","O","Na","Cl","\n","K","Ca","Mg","S","P","Fe","\n","Cu","Zn","Al","Br","I","F","\n",
    "A–Z",LV_SYMBOL_BACKSPACE,"\n","Clear","Continue",""
};
const char *const numberKeys[] = {
    "7","8","9","(",")","\n","4","5","6","[","]","\n","1","2","3","0","·","\n",
    "Elements",LV_SYMBOL_BACKSPACE,"\n","Clear","Continue",""
};
const char *const letters[] = {
    "A","B","C","D","E","F","\n","G","H","I","K","L","M","\n","N","O","P","R","S","T","\n",
    "U","V","W","X","Y","Z","\n","Common",""
};
const char *const valueKeys[] = {
    "7","8","9",LV_SYMBOL_BACKSPACE,"\n","4","5","6","×10^","\n","1","2","3","−","\n",
    "0",".","Clear","Solve",""
};
const char *const primary[] = {"Solve", "Continue", ""};

std::string displayFormula(const std::string &s) {
    static const char *const sub[] = {"₀","₁","₂","₃","₄","₅","₆","₇","₈","₉"};
    std::string out;
    bool coefficient = true;
    for (char c : s) {
        if (digit(c) && !coefficient) out += sub[c - '0'];
        else out += c == '*' ? "·" : std::string(1, c);
        if (!digit(c)) coefficient = c == '*' || c == '.';
    }
    return out;
}

std::string displayNum(const std::string &s) {
    static const char *const sup[] = {"⁰","¹","²","³","⁴","⁵","⁶","⁷","⁸","⁹"};
    const auto exp = s.find("x10^");
    const auto e = s.find('E');
    const auto at = exp == string::npos ? e : exp;
    if (at == string::npos) return s;
    string out = s.substr(0, at) + " × 10";
    for (size_t i = at + (exp == string::npos ? 1 : 4); i < s.size(); ++i) {
        const char c = s[i];
        out += digit(c) ? sup[c - '0'] : c == '-' ? "⁻" : "⁺";
    }
    if (e != string::npos && s.back() == 'E') out += "^";
    return out;
}

std::string termLabel(Entity e) {
    return string(unitWord(compound, e, true)) + " " +
           (e.z ? calc::chem::elements[e.z - 1].symbol : displayFormula(compound.formula));
}

lv_obj_t *newPage(Page next, bool scroll = false) {
    page = next;
    entry = message = nullptr;
    countLabels.fill(nullptr);
    keypad.forget();
    return screen.open(parent, scroll);
}

void showMenu();
void showFormula(bool clear = false);
void showProblem();
void showAnswer();
void showMass();
void showCounts();

void setEntryKeys(Keys keys) {
    keyset = keys;
    const char *const *map = lazy ? lazyKeys : commonKeys;
    if (keys == Keys::Digits) map = numberKeys;
    else if (keys == Keys::Letters) map = letters;
    else if (keys == Keys::Symbols) {
        size_t i = 0, n = 0;
        for (int z : calc::chem::candidates(letter)) {
            if (n && n % 6 == 0) symbolKeys[i++] = "\n";
            symbolKeys[i++] = calc::chem::elements[z - 1].symbol;
            ++n;
        }
        if (n) symbolKeys[i++] = "\n";
        symbolKeys[i++] = "A–Z";
        symbolKeys[i] = "";
        map = symbolKeys.data();
    }
    keypad.change(map, primary);
}

void updateFormula() {
    setText(entry, formula.empty() ? (lazy ? "Pick elements" : "Build a formula") :
                   lazy ? formula : displayFormula(formula));
}

void beginProblem(Compound next) {
    compound = std::move(next);
    value.clear();
    given = {Grams, 0};
    target = {Mol, 0};
    showProblem();
}

void formulaKey(const char *key) {
    const string k(key);
    setText(message, "");
    if (k == "A–Z") { setEntryKeys(Keys::Letters); return; }
    if (k == "Common" || k == "Elements") { setEntryKeys(Keys::Common); return; }
    if (k == "123") { setEntryKeys(Keys::Digits); return; }
    if (keyset == Keys::Letters) { letter = k.front(); setEntryKeys(Keys::Symbols); return; }
    if (k == "Continue") {
        if (lazy) {
            const auto selected = parseSymbols(formula);
            if (!selected.error.empty()) { setText(message, selected.error); return; }
            const auto old = counts;
            counts.clear();
            for (int z : selected.elements) {
                const auto el = std::find_if(old.begin(), old.end(), [z](const ElementCount &e) { return e.z == z; });
                counts.push_back({z, el == old.end() ? 1 : el->count});
            }
            offset = 0;
            showCounts();
        } else {
            auto parsed = parseFormula(formula);
            if (!parsed.error.empty()) {
                setText(message, parsed.error.substr(0, parsed.error.find("? Press") == string::npos ?
                                                    string::npos : parsed.error.find("? Press") + 1));
                return;
            }
            beginProblem(std::move(parsed));
        }
        return;
    }
    if (k == "Clear") formula.clear();
    else if (k == LV_SYMBOL_BACKSPACE) {
        if (!formula.empty() && lower(formula.back())) formula.pop_back();
        if (!formula.empty()) formula.pop_back();
    } else if (formula.size() + k.size() <= 60) {
        if (lazy && parseSymbols(formula + k).error.size()) {
            setText(message, "Already added " + k);
            return;
        }
        formula += k == "·" ? "*" : k;
        if (keyset == Keys::Symbols || k == "(" || k == "[") setEntryKeys(Keys::Common);
    } else setText(message, "Formula is full");
    updateFormula();
}

void showFormula(bool clear) {
    if (clear) { formula.clear(); counts.clear(); }
    auto *p = newPage(lazy ? Page::Lazy : Page::Formula);
    entry = text(p, 9, 5, 222, "", &school_font_16, Ink::High);
    message = text(p, 9, 50, 222, "", &school_font_12, Ink::Danger);
    updateFormula();
    keyset = Keys::Common;
    keypad.open(p, lazy ? lazyKeys : commonKeys, formulaKey, primary, 205);
}

void showCounts() {
    auto *p = newPage(Page::Counts);
    text(p, 9, 7, 222, "Set the atom counts", &school_font_16, Ink::High);
    for (int i = 0; i < 5 && offset + i < int(counts.size()); ++i) {
        const int y = 35 + 40 * i;
        const auto &el = counts[offset + i];
        panel(p, 8, y, 224, 36, ui::theme.panel, 8);
        text(p, 17, y + 9, 55, calc::chem::elements[el.z - 1].symbol);
        countLabels[i] = text(p, 111, y + 9, 64, std::to_string(el.count).c_str(), &school_font_14,
                              Ink::High, LV_TEXT_ALIGN_CENTER);
        for (int d : {-1, 1}) {
            button(p, d < 0 ? 73 : 181, y + 2, 45, 32, d < 0 ? "−" : "+", [](lv_event_t *e) {
                const int id = int(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
                const int row = id / 2;
                auto &n = counts[offset + row].count;
                if (id % 2 && n < 999999) ++n;
                if (!(id % 2) && n > 1) --n;
                setText(countLabels[row], std::to_string(n));
            }, reinterpret_cast<void *>(intptr_t(2 * i + (d > 0))));
        }
    }
    if (offset) button(p, 8, 251, 48, 35, "Prev", [](lv_event_t *) { offset -= 5; showCounts(); });
    if (offset + 5 < int(counts.size()))
        button(p, 60, 251, 49, 35, "Next", [](lv_event_t *) { offset += 5; showCounts(); });
    button(p, 116, 251, 116, 35, "Continue", [](lv_event_t *) { beginProblem(fromCounts(counts)); }, nullptr, true);
}

void pickChoice(int index) {
    Entity &e = choice < 2 ? given : target;
    if (choice % 2) e.z = index ? compound.elements[index - 1].z : 0;
    else {
        e.unit = index < 2 ? Unit(index) : Particles;
        if (index >= 2 && !e.z) compound.particle = Particle(index - 2);
    }
    showProblem();
}

void showChoice(int which, bool reset = true) {
    choice = which;
    auto *p = newPage(Page::Choice, !(which % 2));
    const Entity e = which < 2 ? given : target;
    text(p, 9, 7, 222, which % 2 ? "Choose what to measure" : "Choose a unit", &school_font_16, Ink::High);
    if (!(which % 2)) {
        std::vector<MenuItem> options = {{"g", "Grams"}, {"mol", "Moles"}};
        if (e.z) options.push_back({"atoms", ""});
        else for (int i = 0; i < 3; ++i) options.push_back({particleShort[i], particleNames[i]});
        menu(p, 34, options, pickChoice);
        return;
    }
    if (reset) offset = 0;
    const auto draw = [p]() {
        auto *view = p;
        const int total = int(compound.elements.size()) + 1;
        for (int i = 0; i < 12 && offset + i < total; ++i) {
            const int id = offset + i;
            const char *name = id ? calc::chem::elements[compound.elements[id - 1].z - 1].symbol : "Compound";
            button(view, 8 + i % 2 * 114, 35 + i / 2 * 36, 110, 32, name, [](lv_event_t *ev) {
                pickChoice(int(reinterpret_cast<intptr_t>(lv_event_get_user_data(ev))));
            }, reinterpret_cast<void *>(intptr_t(id)));
        }
        if (offset) button(view, 8, 254, 110, 32, "Previous", [](lv_event_t *) { offset -= 12; showChoice(choice, false); });
        if (offset + 12 < total) button(view, 122, 254, 110, 32, "More elements", [](lv_event_t *) {
            offset += 12;
            showChoice(choice, false);
        });
    };
    draw();
}

void problemKey(const char *key) {
    const string k(key);
    if (k == "Solve") {
        result = solve(compound, value, given, target);
        if (!result.error.empty()) setText(message, result.error);
        else showAnswer();
        return;
    }
    if (k == "Clear") value.clear();
    else if (k == "×10^") {
        if (!value.empty() && value.find('E') == string::npos) editText(value, "E", 16);
    } else if (k == "−") {
        if (!value.empty() && value.back() == 'E') editText(value, "-", 16);
    } else editText(value, key, 16);
    setText(message, "");
    setText(entry, value.empty() ? "Type the given value" : displayNum(value));
}

void showProblem() {
    auto *p = newPage(Page::Problem);
    text(p, 8, 5, 224, "Given and find", &school_font_16, Ink::High);
    entry = text(p, 8, 26, 224, value.empty() ? "Type the given value" : displayNum(value).c_str(), &school_font_16);
    for (int i = 0; i < 4; ++i) {
        const Entity e = i < 2 ? given : target;
        const string caption = i % 2 ? (e.z ? calc::chem::elements[e.z - 1].symbol : "Compound") :
                                       string(i < 2 ? "Given: " : "Find: ") + unitWord(compound, e, true);
        button(p, 8 + (i % 2) * 114, 48 + (i / 2) * 35, 110, 31, caption.c_str(), [](lv_event_t *ev) {
            showChoice(int(reinterpret_cast<intptr_t>(lv_event_get_user_data(ev))));
        }, reinterpret_cast<void *>(intptr_t(i)));
    }
    message = text(p, 8, 115, 224, "", &school_font_12, Ink::Danger);
    keypad.open(p, valueKeys, problemKey, primary, 143);
}

int workLine(lv_obj_t *p, int y, const std::string &number, Entity entity, Ink ink) {
    auto *label = text(p, 18, y, 204, (displayNum(number) + " " + termLabel(entity)).c_str(),
                       &school_font_14, ink, LV_TEXT_ALIGN_CENTER);
    lv_obj_update_layout(label);
    return y + lv_obj_get_height(label);
}

void showAnswer() {
    auto *p = newPage(Page::Answer, true);
    panel(p, 8, 6, 224, 63, ui::theme.panel, 9);
    text(p, 17, 10, 206, ("Answer · " + std::to_string(result.sf) + (result.sf == 1 ? " sig fig" : " sig figs")).c_str(), &school_font_12, Ink::Muted);
    text(p, 17, 28, 206, displayNum(result.answer).c_str(), &school_font_20, Ink::High);
    auto *unit = text(p, 17, 50, 206, termLabel(target).c_str(), &school_font_12);
    lv_obj_update_layout(unit);
    const int start = std::max(77, 59 + lv_obj_get_height(unit));
    button(p, 8, start, 110, 32, "Molar mass", [](lv_event_t *) { offset = 0; showMass(); });
    button(p, 122, start, 110, 32, "New problem", [](lv_event_t *) { showFormula(true); });
    int y = start + 42;
    text(p, 9, y, 222, "Dimensional analysis", &school_font_16, Ink::High);
    y = workLine(p, y + 23, result.given.text, given, Ink::Normal) + 6;
    for (const auto &step : result.steps) {
        text(p, 9, y + 8, 20, "×", &school_font_16, Ink::High);
        y = workLine(p, y, step.top.number, step.top.entity, Ink::Normal);
        panel(p, 28, y + 1, 190, 1, ui::theme.hi);
        y = workLine(p, y + 4, step.bottom.number, step.bottom.entity, Ink::Normal) + 10;
    }
    text(p, 9, y + 4, 222, ("Raw: " + displayNum(result.full)).c_str(), &school_font_12, Ink::Muted);
    if (result.given.ambiguous || result.capped)
        text(p, 9, y + 24, 222, result.capped ? "Input exceeds 6 sig figs" : "Trailing zeros are ambiguous", &school_font_12, Ink::Muted);
}

void showMass() {
    auto *p = newPage(Page::Mass);
    const auto mass = molarMass(compound);
    text(p, 9, 6, 222, "Molar mass", &school_font_16, Ink::High);
    text(p, 9, 29, 222, (mass.text + " g/mol").c_str(), &school_font_20);
    text(p, 9, 56, 222, "Atoms × atomic mass", &school_font_12, Ink::Muted);
    for (int i = 0; i < 6 && offset + i < int(compound.elements.size()); ++i) {
        const auto &el = compound.elements[offset + i];
        const auto m = elementMass(el.z);
        const int y = 77 + 28 * i;
        panel(p, 8, y, 224, 25, ui::theme.panel, 6);
        const string line = string(calc::chem::elements[el.z - 1].symbol) + "    " +
                            std::to_string(el.count) + " × " + m.text;
        text(p, 16, y + 5, 208, line.c_str(), &school_font_12);
    }
    if (offset) button(p, 8, 253, 110, 33, "Previous", [](lv_event_t *) { offset -= 6; showMass(); });
    if (offset + 6 < int(compound.elements.size()))
        button(p, 122, 253, 110, 33, "More elements", [](lv_event_t *) { offset += 6; showMass(); });
}

void showMenu() {
    auto *p = newPage(Page::Menu);
    text(p, 9, 8, 220, "How do you want to start?", &school_font_16, Ink::High);
    menu(p, 40, {{"Formula entry", "Build a chemical formula"}, {"Lazy entry", "Pick elements and set counts"}}, [](int i) {
        lazy = i == 1;
        showFormula(true);
    });
}

void open(lv_obj_t *p) { parent = p; showMenu(); }

void close() {
    screen.forget(); keypad.forget();
    parent = entry = message = nullptr;
    countLabels.fill(nullptr);
    compound = {}; result = {};
    std::vector<ElementCount>().swap(counts);
    string().swap(value); string().swap(formula);
}

bool back() {
    switch (page) {
    case Page::Menu: return false;
    case Page::Formula:
        if (keyset == Keys::Symbols) { setEntryKeys(Keys::Letters); break; }
        if (keyset != Keys::Common) { setEntryKeys(Keys::Common); break; }
        showMenu(); break;
    case Page::Lazy:
        if (keyset == Keys::Symbols) { setEntryKeys(Keys::Letters); break; }
        if (keyset != Keys::Common) { setEntryKeys(Keys::Common); break; }
        showMenu(); break;
    case Page::Counts: showFormula(); break;
    case Page::Problem: if (lazy) { offset = 0; showCounts(); } else showFormula(); break;
    case Page::Choice: showProblem(); break;
    case Page::Answer: showProblem(); break;
    case Page::Mass: showAnswer(); break;
    }
    return true;
}
}

namespace games {
extern const App kMolesApp{"moles", "Moles", "Stoichiometry", open, close, true, back};
}
