#include "Kit.h"
#include "MolesCore.h"
#include "WorkView.h"
#include <array>

namespace {
using namespace school;
using namespace calc::moles;

enum class Page { Menu, Formula, Lazy, Counts, Problem, Answer, Mass };
enum class Keys { Common, Digits, Letters, Symbols };
struct Chip {
    lv_obj_t *box = nullptr;
    lv_obj_t *label = nullptr;
};

Screen screen;
Keypad keypad;
lv_obj_t *parent, *entry, *cursor, *message;
std::string formula, value;
Compound compound;
Result result;
Entity given{Grams, 0}, target{Mol, 0};
Page page;
Keys keyset;
bool lazy = false;
int offset = 0;
std::vector<ElementCount> counts;
std::array<lv_obj_t *, 5> countLabels{};
std::array<const char *, 36> symbolKeys{};
std::array<std::array<Chip, 5>, 2> unitChips{};
std::array<std::vector<Chip>, 2> ofChips{};
std::array<int, 2> atomsXCompound{}, atomsXElement{};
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
const char *const unitChipNames[5] = {"g", "mol", "molec", "f.u.", "atoms"};

int measureText(const std::string &s, const lv_font_t *font) {
    if (s.empty()) return 0;
    lv_point_t sz{};
    lv_txt_get_size(&sz, s.c_str(), font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return sz.x;
}

void setTitle(const std::string &title) {
    if (games::host.setTitle) games::host.setTitle(title.c_str());
}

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
    string out = s.substr(0, at) + "×10";
    for (size_t i = at + (exp == string::npos ? 1 : 4); i < s.size(); ++i) {
        const char c = s[i];
        out += digit(c) ? sup[c - '0'] : c == '-' ? "⁻" : "⁺";
    }
    if (e != string::npos && s.back() == 'E') out += "^";
    return out;
}

std::string termLabel(Entity e, bool shortName = true) {
    return string(unitWord(compound, e, shortName)) + " " +
           (e.z ? calc::chem::elements[e.z - 1].symbol : displayFormula(compound.formula));
}

bool singleElementCompound() {
    return compound.elements.size() == 1 && compound.elements.front().count == 1;
}

lv_obj_t *newPage(Page next, bool scroll = false) {
    page = next;
    entry = cursor = message = nullptr;
    countLabels.fill(nullptr);
    for (auto &row : unitChips) row.fill({});
    ofChips[0].clear();
    ofChips[1].clear();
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
    if (compound.formula != next.formula) {
        compound = std::move(next);
        value.clear();
        given = {Grams, 0};
        target = {Mol, 0};
    } else {
        const Particle oldP = compound.particle;
        compound = std::move(next);
        compound.particle = oldP;
    }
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
    setTitle("Moles");
    auto *p = newPage(lazy ? Page::Lazy : Page::Formula);
    entry = text(p, 9, 5, 222, "", &school_font_16, Ink::High);
    message = text(p, 9, 50, 222, "", &school_font_12, Ink::Danger);
    updateFormula();
    keyset = Keys::Common;
    keypad.open(p, lazy ? lazyKeys : commonKeys, formulaKey, primary, 205);
}

void showCounts() {
    setTitle("Moles");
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

void styleChip(const Chip &chip, bool selected) {
    if (!chip.box || !chip.label) return;
    const lv_color_t bg = lv_color_hex(selected ? ui::theme.accent : ui::theme.panel);
    const lv_color_t fg = lv_color_hex(selected ? ui::theme.cardInk : ui::theme.ink);
    if (lv_obj_get_style_bg_color(chip.box, 0).full != bg.full)
        lv_obj_set_style_bg_color(chip.box, bg, 0);
    if (lv_obj_get_style_text_color(chip.label, 0).full != fg.full)
        lv_obj_set_style_text_color(chip.label, fg, 0);
}

Chip makeChip(lv_obj_t *parentObj, int x, int y, int w, int h, const std::string &caption, lv_event_cb_t cb, int id) {
    lv_obj_t *box = panel(parentObj, x, y, w, h, ui::theme.panel, 6);
    lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(box, lv_color_hex(ui::theme.accentDown), LV_STATE_PRESSED);
    lv_obj_add_event_cb(box, cb, LV_EVENT_CLICKED, reinterpret_cast<void *>(intptr_t(id)));
    lv_obj_t *lbl = lv_label_create(box);
    lv_obj_set_style_text_font(lbl, &school_font_12, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(ui::theme.ink), 0);
    lv_label_set_text(lbl, caption.c_str());
    lv_obj_center(lbl);
    return {box, lbl};
}

void syncUnitRow(int side) {
    const Entity &e = side ? target : given;
    const bool elemOnly = e.z != 0 || singleElementCompound();
    for (int i : {2, 3}) {
        const bool hidden = lv_obj_has_flag(unitChips[side][i].box, LV_OBJ_FLAG_HIDDEN);
        if (elemOnly && !hidden) lv_obj_add_flag(unitChips[side][i].box, LV_OBJ_FLAG_HIDDEN);
        else if (!elemOnly && hidden) lv_obj_clear_flag(unitChips[side][i].box, LV_OBJ_FLAG_HIDDEN);
    }
    const int targetX = elemOnly ? atomsXElement[side] : atomsXCompound[side];
    if (lv_obj_get_x(unitChips[side][4].box) != targetX)
        lv_obj_set_x(unitChips[side][4].box, targetX);
    int active = 0;
    if (e.unit == Grams) active = 0;
    else if (e.unit == Mol) active = 1;
    else active = elemOnly ? 4 : 2 + int(compound.particle);
    for (int i = 0; i < 5; ++i) styleChip(unitChips[side][i], i == active);
}

void syncOfRow(int side) {
    const Entity &e = side ? target : given;
    int active = 0;
    if (e.z) {
        for (size_t i = 0; i < compound.elements.size(); ++i)
            if (compound.elements[i].z == e.z) active = int(i) + 1;
    }
    for (size_t i = 0; i < ofChips[side].size(); ++i)
        styleChip(ofChips[side][i], int(i) == active);
    if (active >= 0 && active < int(ofChips[side].size()))
        lv_obj_scroll_to_view(ofChips[side][active].box, LV_ANIM_OFF);
}

void onUnitChip(lv_event_t *ev) {
    const int id = int(reinterpret_cast<intptr_t>(lv_event_get_user_data(ev)));
    const int side = id / 8;
    const int idx = id % 8;
    Entity &e = side ? target : given;
    if (idx == 0) e.unit = Grams;
    else if (idx == 1) e.unit = Mol;
    else {
        e.unit = Particles;
        if (!e.z && !singleElementCompound()) compound.particle = Particle(idx - 2);
    }
    setText(message, "");
    syncUnitRow(0);
    syncUnitRow(1);
}

void onOfChip(lv_event_t *ev) {
    const int id = int(reinterpret_cast<intptr_t>(lv_event_get_user_data(ev)));
    const int side = id / 256;
    const int idx = id % 256;
    Entity &e = side ? target : given;
    e.z = idx ? compound.elements[idx - 1].z : 0;
    setText(message, "");
    syncOfRow(side);
    syncUnitRow(side);
}

void updateValueBox() {
    const string shown = displayNum(value);
    setText(entry, shown);
    if (cursor) {
        const int x = std::min(174, 6 + measureText(shown, &school_font_14) + 1);
        if (lv_obj_get_x(cursor) != x) lv_obj_set_x(cursor, x);
    }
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
    updateValueBox();
}

void buildUnitRow(lv_obj_t *p, int side, int y) {
    int x = 38;
    for (int i = 0; i < 5; ++i) {
        const int w = std::max(22, measureText(unitChipNames[i], &school_font_12) + 10);
        if (i == 2) atomsXElement[side] = x;
        if (i == 4) atomsXCompound[side] = x;
        unitChips[side][i] = makeChip(p, x, y, w, 26, unitChipNames[i], onUnitChip, side * 8 + i);
        x += w + 3;
    }
    syncUnitRow(side);
}

void buildOfRow(lv_obj_t *p, int side, int y) {
    lv_obj_t *strip = panel(p, 38, y, 198, 26, ui::theme.body);
    lv_obj_add_flag(strip, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(strip, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(strip, LV_SCROLLBAR_MODE_OFF);
    int x = 0;
    const auto add = [&](const std::string &caption, int idx) {
        const int w = std::max(28, measureText(caption, &school_font_12) + 12);
        ofChips[side].push_back(makeChip(strip, x, 0, w, 26, caption, onOfChip, side * 256 + idx));
        x += w + 4;
    };
    add(displayFormula(compound.formula), 0);
    if (!singleElementCompound()) {
        for (size_t i = 0; i < compound.elements.size(); ++i)
            add(calc::chem::elements[compound.elements[i].z - 1].symbol, int(i) + 1);
    }
    syncOfRow(side);
}

void showProblem() {
    setTitle(displayFormula(compound.formula) + " problem");
    auto *p = newPage(Page::Problem, false);
    text(p, 6, 6, 46, "Given:", &school_font_14, Ink::High);
    lv_obj_t *valBox = panel(p, 52, 2, 182, 26, ui::theme.panel, 6);
    lv_obj_set_style_border_width(valBox, 1, 0);
    lv_obj_set_style_border_color(valBox, lv_color_hex(ui::theme.accent), 0);
    entry = text(valBox, 6, 5, 168, "", &school_font_14, Ink::Normal);
    lv_label_set_long_mode(entry, LV_LABEL_LONG_CLIP);
    lv_obj_set_height(entry, school_font_14.line_height);
    cursor = panel(valBox, 6, 4, 2, 18, ui::theme.hi, 1);
    updateValueBox();

    text(p, 6, 36, 30, "unit", &school_font_12, Ink::Muted);
    buildUnitRow(p, 0, 30);
    text(p, 6, 64, 30, "of", &school_font_12, Ink::Muted);
    buildOfRow(p, 0, 58);

    panel(p, 6, 87, 228, 1, ui::theme.line);

    text(p, 6, 96, 32, "Find:", &school_font_12, Ink::High);
    buildUnitRow(p, 1, 90);
    text(p, 6, 124, 30, "of", &school_font_12, Ink::Muted);
    buildOfRow(p, 1, 118);

    message = text(p, 6, 145, 228, "", &school_font_12, Ink::Danger);
    keypad.open(p, valueKeys, problemKey, primary, 134);
}

void showAnswer() {
    const auto mass = molarMass(compound);
    const string f = displayFormula(compound.formula);
    string title = f + "  M = " + mass.text + " g/mol";
    if (measureText(title, &school_font_16) > 175) title = f + "  M = " + mass.text;
    if (measureText(title, &school_font_16) > 175) title = f + " M=" + mass.text;
    if (measureText(title, &school_font_16) > 180) title = f;
    if (measureText(title, &school_font_16) > 175) title = "M = " + mass.text + " g/mol";
    setTitle(title);

    auto *p = newPage(Page::Answer, false);
    WorkSpec spec;
    spec.given = {displayNum(result.given.text), termLabel(given, true), !result.steps.empty()};
    for (size_t i = 0; i < result.steps.size(); ++i) {
        const auto &st = result.steps[i];
        spec.factors.push_back({
            {displayNum(st.top.number), termLabel(st.top.entity, true), i + 1 < result.steps.size()},
            {displayNum(st.bottom.number), termLabel(st.bottom.entity, true), true}
        });
    }
    spec.answer = {displayNum(result.answer), termLabel(target, true), false};

    lv_obj_t *wv = workView(p, 8, 6, 224, spec);
    int y = 6 + lv_obj_get_height(wv) + 6;
    panel(p, 8, y, 224, 1, ui::theme.line);
    y += 7;

    const string ansFull = "= " + displayNum(result.answer) + " " + termLabel(target, false);
    const string ansShort = "= " + displayNum(result.answer) + " " + termLabel(target, true);
    const lv_font_t *ansFont = &school_font_20;
    string ansText = ansFull;
    if (measureText(ansFull, &school_font_20) <= 206) {
        ansFont = &school_font_20;
        ansText = ansFull;
    } else if (measureText(ansShort, &school_font_20) <= 206) {
        ansFont = &school_font_20;
        ansText = ansShort;
    } else if (measureText(ansFull, &school_font_16) <= 206) {
        ansFont = &school_font_16;
        ansText = ansFull;
    } else if (measureText(ansShort, &school_font_16) <= 206) {
        ansFont = &school_font_16;
        ansText = ansShort;
    } else {
        ansFont = &school_font_14;
        ansText = ansShort;
    }

    lv_obj_t *ansBox = panel(p, 8, y, 224, 36, ui::theme.panel, 8);
    lv_obj_set_style_border_width(ansBox, 1, 0);
    lv_obj_set_style_border_color(ansBox, lv_color_hex(ui::theme.accent), 0);
    lv_obj_t *ansLbl = text(ansBox, 9, 7, 206, ansText.c_str(), ansFont, Ink::High);
    lv_obj_update_layout(ansLbl);
    const int boxH = lv_obj_get_height(ansLbl) + 14;
    lv_obj_set_height(ansBox, boxH);
    y += boxH + 6;

    lv_obj_t *rawLbl = text(p, 9, y, 222, ("raw " + displayNum(result.full)).c_str(), &school_font_12, Ink::Muted);
    lv_obj_update_layout(rawLbl);
    y += lv_obj_get_height(rawLbl) + 2;

    const string note = result.given.ambiguous ? "zeros ambiguous → 6 sig figs" :
                        result.capped ? "capped at 6 sig figs" :
                        std::to_string(result.sf) + (result.sf == 1 ? " sig fig (from given)" : " sig figs (from given)");
    lv_obj_t *sfLbl = text(p, 9, y, 222, note.c_str(), &school_font_12, Ink::Muted);
    lv_obj_update_layout(sfLbl);
    y += lv_obj_get_height(sfLbl) + 8;

    button(p, 8, y, 110, 32, "Change it", [](lv_event_t *) { showProblem(); }, nullptr, true);
    button(p, 122, y, 110, 32, "New problem", [](lv_event_t *) { showFormula(true); });
    button(p, 8, y + 38, 224, 32, "Molar mass", [](lv_event_t *) { offset = 0; showMass(); });
    const int bottom = y + 76;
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

void showMass() {
    setTitle("Molar mass");
    auto *p = newPage(Page::Mass);
    const auto mass = molarMass(compound);
    text(p, 9, 6, 222, displayFormula(compound.formula).c_str(), &school_font_16, Ink::High);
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
    setTitle("Moles");
    auto *p = newPage(Page::Menu);
    text(p, 9, 8, 220, "How do you want to start?", &school_font_16, Ink::High);
    menu(p, 40, {{"Formula entry", "Build a chemical formula"}, {"Lazy entry", "Pick elements and set counts"}}, [](int i) {
        lazy = i == 1;
        showFormula(true);
    });
}

void open(lv_obj_t *p) { parent = p; showMenu(); }

void close() {
    setTitle("Moles");
    screen.forget(); keypad.forget();
    parent = entry = cursor = message = nullptr;
    countLabels.fill(nullptr);
    for (auto &row : unitChips) row.fill({});
    ofChips[0].clear();
    ofChips[1].clear();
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
    case Page::Answer: showProblem(); break;
    case Page::Mass: showAnswer(); break;
    }
    return true;
}
}

namespace games {
extern const App kMolesApp{"moles", "Moles", "Stoichiometry", open, close, true, back};
}
