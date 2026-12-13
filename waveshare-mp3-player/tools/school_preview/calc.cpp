#include "harness.h"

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

static void endFlow(const games::App &app, lv_obj_t *root) {
    closeApp(app, root);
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
    keys({"A–Z", "C", "Cu", "S", "O", "123", "4", "·", "5", "Elements", "H", "123", "2", "Elements", "O"});
    expect(shows("CuSO₄·5H₂O"), "hydrate formula displays subscripts");
    capture("01-moles-formula");
    keys({"Continue", "4", ".", "5", "0"});
    tapText("Given: g");
    tapText("g");
    tapText("Compound");
    tapText("Cu");
    tapText("Find: mol");
    tapText("mol");
    capture("02-moles-problem");
    key("Solve");
    expect(shows("0.0708"), "moles conversion result");
    capture("03-moles-answer");
    tapText("Molar mass");
    expect(shows("249.677 g/mol"), "precise hydrate molar mass");
    capture("04-moles-mass");
    back(app);
    back(app);
    back(app);
    back(app);
    tapText("Lazy entry");
    keys({"N", "H", "Continue"});
    tap(203, 118);
    tap(203, 118);
    expect(shows("3"), "lazy count changes on tap");
    capture("05-moles-lazy");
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
    capture("06-units-live");
    tapText("Work");
    expect(shows("1 cm³"), "one-to-one volume bridge shown");
    capture("07-units-work");
    back(app);
    tapText("Swap");
    expect(shows("From: cm³"), "swap also swaps volume bases");
    tapText("Prefixes");
    tapText("Temperature");
    keys({"Clear", "9", "8", ".", "6"});
    expect(shows("= 37.0 °C"), "Fahrenheit to Celsius result");
    tapText("Work");
    expect(shows("C = (F − 32) × 5/9"), "temperature formula shown");
    capture("08-units-temperature");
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
    capture("09-atoms-ion");
    tap(186, 42);
    expect(shows("Given mass number"), "worksheet includes the given isotope mass");
    capture("10-atoms-worksheet");
    back(app);
    tapText("Protons");
    keys({"1", "6"});
    expect(shows("Element says Z=17, protons say 16"), "typed conflict is visible");
    capture("11-atoms-conflict");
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
