#include "harness.h"
#include "school/WorkView.cpp"

namespace games {
extern const App kMolesApp, kUnitsApp, kAtomsApp;
}

static size_t base, peak;

static void capture(const char *name) {
    peak = std::max(peak, heapUsed() - base);
    shot(name);
}

static bool back(const games::App &app) {
    const bool handled = app.back();
    run(50);
    expect(handled, "back returns to the previous app screen");
    return handled;
}

static lv_obj_t *labelWithInY(lv_obj_t *obj, const std::string &value, int yMin, int yMax) {
    if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) return nullptr;
    if (lv_obj_check_type(obj, &lv_label_class) && value == lv_label_get_text(obj)) {
        lv_area_t a;
        lv_obj_get_coords(obj, &a);
        const int cy = (a.y1 + a.y2) / 2;
        if (cy >= yMin && cy <= yMax) return obj;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(obj); ++i)
        if (lv_obj_t *found = labelWithInY(lv_obj_get_child(obj, i), value, yMin, yMax)) return found;
    return nullptr;
}

static bool tapChip(const char *value, int yMin, int yMax) {
    lv_obj_t *label = labelWithInY(lv_scr_act(), value, yMin, yMax);
    if (!label) { printf("FAIL no chip \"%s\" in y=%d..%d\n", value, yMin, yMax); ++failures; return false; }
    lv_obj_scroll_to_view_recursive(label, LV_ANIM_OFF);
    run(20);
    lv_area_t a;
    lv_obj_get_coords(label, &a);
    tap((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
    return true;
}

static void endFlow(const games::App &app, lv_obj_t *root) {
    closeApp(app, root);
    lv_label_set_text(headerLabel, app.name);
    printf("heap %s exercised screens peak=%zu bytes above baseline\n", app.id, peak);
    expect(heapUsed() <= base, "no leak after full touch flow");
    expect(peak < (sizeof(void *) == 4 ? 30 : 48) * 1024, "touch flow stays within the LVGL heap budget");
    checkLeak(app);
}

static lv_obj_t *beginFlow(const games::App &app) {
    closeApp(app, openApp(app));
    base = heapUsed();
    peak = 0;
    return openApp(app);
}

static void moles() {
    const auto &app = games::kMolesApp;
    auto *root = beginFlow(app);

    tapText("Formula entry");
    keys({"H", "123", "2", "Elements", "O"});
    expect(shows("H₂O"), "water formula displays subscripts");
    key("Continue");
    expect(shows("H₂O problem"), "problem screen title shows formula");
    keys({"3", "6", ".", "0"});
    capture("01-moles-h2o-problem");
    key("Solve");
    expect(shows("= 2.00 mol H₂O"), "water conversion result");
    expect(shows("3 sig figs (from given)"), "water sig figs note");
    capture("02-moles-h2o-answer");
    tapText("Change it");
    expect(shows("36.0"), "typed value survives Change it");
    back(app);
    key("Clear");

    keys({"A–Z", "C", "Cu", "S", "O", "123", "4", "·", "5", "Elements", "H", "123", "2", "Elements", "O"});
    expect(shows("CuSO₄·5H₂O"), "hydrate formula displays subscripts");
    capture("03-moles-formula");
    keys({"Continue", "4", ".", "5", "0"});
    tapChip("Cu", 84, 110);
    expect(labelWithInY(lv_scr_act(), "molec", 56, 82) == nullptr, "element row hides molec");
    tapChip("molec", 116, 142);
    capture("04-moles-hydrate-problem");
    key("Solve");
    expect(shows("= 4.26×10²² molec CuSO₄·5H₂O"), "hydrate Cu to molecules result");
    capture("05-moles-hydrate-answer");
    tapText("Molar mass");
    expect(shows("249.677 g/mol"), "precise hydrate molar mass");
    capture("06-moles-mass");
    back(app);
    tapText("New problem");

    keys({"C", "123", "6", "Elements", "H", "123", "1", "2", "Elements", "O", "123", "6", "Continue"});
    keys({"2", ".", "5", "×10^", "2", "3"});
    tapChip("H", 84, 110);
    tapChip("atoms", 56, 82);
    tapChip("g", 116, 142);
    capture("07-moles-glucose-problem");
    key("Solve");
    expect(shows("= 6.2 g C₆H₁₂O₆"), "glucose atoms H to grams result");
    capture("08-moles-glucose-answer");
    tapText("New problem");

    keys({"Fe", "Continue", "1", "0", ".", "0"});
    capture("09-moles-elem-problem");
    key("Solve");
    expect(shows("= 0.179 mol Fe"), "element-only conversion result");
    capture("10-moles-elem-answer");
    tapText("New problem");

    keys({"Na", "K", "Ca", "Mg", "Al", "O", "Continue", "5", "0"});
    tapChip("O", 84, 110);
    tapChip("Al", 144, 170);
    capture("11-moles-six-elem-problem");
    key("Solve");
    expect(shows("zeros ambiguous → 6 sig figs"), "ambiguous zeros note shown");
    capture("12-moles-six-elem-answer");

    back(app);
    back(app);
    back(app);
    tapText("Lazy entry");
    keys({"N", "H", "Continue"});
    tap(203, 118);
    tap(203, 118);
    expect(shows("3"), "lazy count changes on tap");
    tapText("Continue");
    keys({"0", "Solve"});
    expect(shows("Value must be > 0"), "moles input error is visible");
    endFlow(app, root);
}

static void units() {
    const auto &app = games::kUnitsApp;
    auto *root = beginFlow(app);
    keys({"2", ".", "0"});
    expect(shows("= 2.0 × 10³ g"), "prefixes preserve significant figures");
    tapText("Base: g");
    tapText("L");
    tapText("From: kL");
    tapText("mL");
    tapText("L ↔ m³");
    tapText("To: m³");
    tapText("cm³");
    expect(shows("= 2.0 cm³"), "liter to cubic meter prefix bridge");
    tapText("Work");
    expect(shows("= 2.0 cm³"), "prefix work answer shown");
    capture("13-units-prefix-work");
    back(app);
    tapText("Swap");
    expect(shows("From: cm³"), "swap also swaps volume bases");
    tapText("Prefixes");
    tapText("Length");
    tapText("From: in");
    tapText("mi");
    tapText("To: cm");
    tapText("cm");
    keys({"Clear", "2", ".", "0"});
    tapText("Work");
    expect(shows("= 3.2 × 10⁵ cm"), "3-factor length chain result");
    capture("14-units-chain-work");
    back(app);
    tapText("Length");
    tapText("Temperature");
    keys({"Clear", "9", "8", ".", "6"});
    expect(shows("= 37.0 °C"), "Fahrenheit to Celsius result");
    tapText("Work");
    expect(shows("C = (F − 32) × 5/9"), "temperature formula shown");
    capture("15-units-temperature");
    back(app);
    keys({"Clear", "−", "5", "0", "0"});
    expect(shows("Below absolute zero"), "temperature error appears live");
    endFlow(app, root);
}

static void atoms() {
    const auto &app = games::kAtomsApp;
    auto *root = beginFlow(app);
    tapText("Element");
    key("C");
    key("Cl");
    expect(shows("Chlorine"), "element picked by letter");
    tapText("Mass # A");
    keys({"3", "7"});
    tapText("Charge");
    keys({"±", "1"});
    expect(shows("anion") && shows("35.44 u"), "ion type and class atomic mass shown");
    tap(186, 42);
    expect(shows("Given mass number"), "worksheet includes the given isotope mass");
    back(app);
    tapText("Protons");
    keys({"1", "6"});
    expect(shows("Element says Z=17, protons say 16"), "typed conflict is visible");
    tapText("Reset");
    keys({"1", "1"});
    expect(shows("Sodium"), "element derived from atomic number");
    endFlow(app, root);
}

int main(int argc, char **argv) {
    start(argc, argv);
    moles();
    units();
    atoms();
    return failures != 0;
}
