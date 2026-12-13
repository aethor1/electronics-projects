#include "harness.h"
#include "school/GeometryCore.h"

namespace games { extern const App kGeometryApp; }
using games::kGeometryApp;

static void pick(const char *topic, const char *tool) { tapText(topic); tapText(tool); }
static void home() { while (kGeometryApp.back()) run(30); }
static void type(const char *text) {
    for (std::string left = text; !left.empty();) {
        const size_t size = uint8_t(left[0]) < 0x80 ? 1 : uint8_t(left[0]) < 0xE0 ? 2 : 3;
        key(left.substr(0, size).c_str());
        left.erase(0, size);
    }
}
static void fill(std::initializer_list<const char *> values) {
    bool first = true;
    for (const char *value : values) {
        if (!first) key("Next");
        first = false;
        type(value);
    }
}

int main(int argc, char **argv) {
    start(argc, argv);
    lv_obj_t *c = openApp(kGeometryApp);
    shot("01-topics");
    tapText("Triangles");
    shot("02-triangles");
    tapText("Right triangle");
    fill({"", "", "10", "30"});
    shot("03-right-form");
    key("Solve");
    expect(shows("5√3 ≈ 8.6603"), "right triangle answer is exact");
    shot("04-right-answer");
    drag(120, 280, 60);
    shot("05-right-answer-more");
    tapText("Change the numbers");
    expect(shows("10"), "typed numbers are kept");
    home();
    pick("Triangles", "Right triangle");
    key("Solve");
    shot("06-right-empty");
    type("5");
    key("/");
    key("Solve");
    expect(shows("Check this number."), "unfinished number is explained");
    home();
    pick("Triangles", "Any triangle");
    fill({"6", "30", "10"});
    shot("07-any-form");
    key("Solve");
    shot("08-any-answer");
    home();
    pick("Triangles", "Hypotenuse altitude");
    fill({"", "", "", "", "4", "9"});
    key("Solve");
    shot("09-altitude");
    home();
    pick("Triangles", "30-60-90 triangle");
    fill({"7√3"});
    key("Solve");
    shot("10-special");
    home();
    pick("Circles", "Circle solver");
    fill({"", "", "10π"});
    key("Solve");
    expect(shows("25π ≈ 78.5398"), "circle from circumference");
    shot("11-circle");
    home();
    pick("Circles", "Arcs and sectors");
    fill({"6", "135"});
    key("Solve");
    shot("12-sector");
    home();
    pick("Circles", "Parts of a circle");
    shot("13-parts");
    home();
    pick("Circles", "Center from equation");
    fill({"−4", "6", "−12"});
    key("Solve");
    drag(120, 280, 40);
    shot("14-circle-equation");
    home();
    pick("Area", "Regular polygon");
    fill({"6", "4"});
    key("Solve");
    shot("15-hexagon");
    home();
    pick("Volume and surface", "Cone");
    fill({"3", "4"});
    key("Solve");
    expect(shows("12π ≈ 37.6991"), "one tap on Solve does not press the next screen");
    shot("16-cone");
    home();
    pick("Lines and points", "Two points");
    fill({"1", "2", "4", "6"});
    shot("17-points-form");
    key("Solve");
    shot("18-points");
    home();
    pick("Transformations", "Rotate");
    tapText("A x");
    fill({"1", "1", "4", "1", "4", "3"});
    tapText("Angle°");
    type("90");
    shot("19-rotate-form");
    key("Solve");
    expect(shows("A′ (−1, 1)"), "rotation");
    shot("20-rotate");
    home();
    pick("More tools", "System of equations");
    fill({"2", "1", "7", "1", "−1", "2"});
    shot("21-system-form");
    key("Solve");
    shot("22-system");
    home();
    pick("More tools", "Truth table");
    type("¬(P∧Q)→R");
    shot("23-truth-form");
    key("Table");
    expect(shows("Value"), "truth table opens");
    shot("24-truth");
    expect(kGeometryApp.back(), "back goes to the form");
    home();
    expect(!kGeometryApp.back(), "back leaves from the first screen");
    closeApp(kGeometryApp, c);

    size_t most = 0;
    c = openApp(kGeometryApp);
    for (const auto &topic : school::geometry::topics())
        for (const auto &tool : topic.tools) {
            home();
            run(20);
            pick(topic.name, tool.name);
            if (!tool.solve || tool.fields.empty()) continue;
            for (size_t i = 0; i < tool.fields.size(); ++i) {
                if (i) key("Next");
                type("3");
            }
            key("Solve");
            run(20);
            if (heapUsed() > most) most = heapUsed();
        }
    closeApp(kGeometryApp, c);
    printf("most heap used %zu\n", most);
    checkLeak(kGeometryApp);
    return failures;
}
