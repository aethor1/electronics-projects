#include "school/GeometryCore.h"
#include <iostream>
#include <random>
#include <string.h>

using namespace school;
using namespace school::geometry;

static int checks, failures;

static void check(bool ok, const std::string &what) {
    ++checks;
    if (ok) return;
    ++failures;
    std::cout << "FAIL " << what << "\n";
}

static Result run(const char *name, const std::vector<const char *> &typed) {
    for (const Topic &topic : topics())
        for (const Tool &tool : topic.tools) {
            if (strcmp(tool.name, name)) continue;
            Values values;
            for (size_t i = 0; i < tool.fields.size(); ++i) {
                double value = 0;
                const char *text = i < typed.size() ? typed[i] : "";
                if (!*text) { values.push_back({}); continue; }
                check(MathReader::read(text, value), std::string("reads ") + text);
                values.push_back(value);
            }
            return tool.solve(values);
        }
    check(false, std::string("no tool ") + name);
    return {};
}

static std::string at(const Result &r, const std::string &label, int skip = 0) {
    if (!r.error.empty()) return "error: " + r.error;
    for (const Line &line : r.lines)
        if (!line.label.compare(0, label.size(), label) && !skip--) return line.value;
    return "missing";
}

static void is(const std::string &got, const std::string &want, const std::string &what) {
    check(got == want, what + ": got \"" + got + "\", want \"" + want + "\"");
}

static void text() {
    double v = 0;
    const std::pair<const char *, double> good[] = {{"5√3", 5 * std::sqrt(3)}, {"10π", 10 * kPi}, {"3/4", .75}, {"−2.5", -2.5},
        {"√3/2", std::sqrt(3) / 2}, {"√(1/4)", .5}, {"2π/3", 2 * kPi / 3}, {"5−2", 3}, {".5", .5}, {"4.", 4}, {"2√2√2", 4}, {"−√9", -3}};
    for (const auto &g : good) check(MathReader::read(g.first, v) && std::fabs(v - g.second) < 1e-12, std::string("parse ") + g.first);
    for (const char *bad : {"", ".", "5/", "√", "1.2.3", "5/0", "√−4", "(2", "−", "5−", "2)"}) check(!MathReader::read(bad, v), std::string("rejects ") + bad);
    is(show(5 * std::sqrt(3)), "5√3 ≈ 8.6603", "surd");
    is(show(36 * kPi), "36π ≈ 113.0973", "pi");
    is(show(std::sqrt(3) / 2), "√3/2 ≈ 0.866", "surd fraction");
    is(show(-std::sqrt(2)), "−√2 ≈ −1.4142", "negative surd");
    is(show(1 / 3.0), "1/3 ≈ 0.3333", "fraction");
    is(show(-0.0), "0", "zero");
    is(show(2.5), "2.5", "decimal");
    is(show(std::sin(37 * kPi / 180)), "≈ 0.6018", "no false exact form");
    is(show(kPi * std::sqrt(2)), "π√2 ≈ 4.4429", "pi times surd");
    is(decimal(1.5e12), "1.5×10¹²", "big");
    is(decimal(0.00012), "1.2×10⁻⁴", "small");
    std::mt19937 random(7);
    std::uniform_real_distribution<double> any(0.01, 500);
    int false_exact = 0;
    for (int i = 0; i < 200000; ++i) false_exact += !exact(any(random)).empty();
    check(false_exact <= 2, "random numbers look exact " + std::to_string(false_exact) + " times");
}

static void known() {
    auto r = run("Right triangle", {"", "", "10", "30"});
    is(at(r, "Leg a"), "5", "right a");
    is(at(r, "Leg b"), "5√3 ≈ 8.6603", "right b");
    is(at(r, "Angle B"), "60°", "right B");
    is(at(run("Right triangle", {"3", "4"}), "Hypotenuse"), "5", "3-4-5");
    is(at(run("Right triangle", {"3", "4"}), "Angle A"), "≈ 36.87°", "3-4-5 angle");
    check(!run("Right triangle", {"", "", "", "30", "60"}).error.empty(), "angles alone are not enough");
    check(!run("Right triangle", {"3", "4", "6"}).error.empty(), "3-4-6 is refused");
    check(run("Right triangle", {"3", "4", "5", "36.87"}).error.empty(), "rounded extra angle is accepted");
    is(at(run("Any triangle", {"7", "", "8", "", "9", ""}), "Type"), "Acute, scalene", "SSS");
    is(at(run("Any triangle", {"3", "", "4", "", "5", ""}), "Angle C"), "90°", "SSS right");
    r = run("Any triangle", {"6", "30", "10", "", "", ""});
    is(at(r, "Two triangles"), "Triangle 1 (drawn)", "SSA gives two");
    is(at(r, "Angle B"), "≈ 56.44°", "SSA first");
    is(at(r, "Angle B", 1), "≈ 123.56°", "SSA second");
    is(at(run("Any triangle", {"5", "30", "10", "", "", ""}), "Angle B"), "90°", "SSA exactly one");
    check(run("Any triangle", {"5", "30", "10", "", "", ""}).lines.size() == 9, "SSA exactly one answer");
    check(!run("Any triangle", {"4", "30", "10", "", "", ""}).error.empty(), "SSA none");
    check(run("Any triangle", {"12", "30", "10", "", "", ""}).lines.size() == 9, "SSA long side, one answer");
    check(!run("Any triangle", {"1", "", "2", "", "3", ""}).error.empty(), "flat triangle");
    is(at(run("Any triangle", {"5", "", "5", "", "", "60"}), "Side c"), "5", "SAS");
    is(at(run("Any triangle", {"", "45", "", "45", "10", ""}), "Side a"), "5√2 ≈ 7.0711", "ASA");
    is(at(run("Pythagorean theorem", {"5", "", "13"}), "Leg b"), "12", "5-12-13");
    is(at(run("Pythagorean theorem", {"2", "4"}), "Hyp"), "2√5 ≈ 4.4721", "2√5");
    r = run("Hypotenuse altitude", {"", "", "", "", "4", "9"});
    is(at(r, "Altitude"), "6", "altitude");
    is(at(r, "Leg a"), "2√13 ≈ 7.2111", "altitude leg");
    is(at(run("30-60-90 triangle", {"", "6"}), "Short"), "2√3 ≈ 3.4641", "30-60-90");
    is(at(run("45-45-90 triangle", {"", "10"}), "Each"), "5√2 ≈ 7.0711", "45-45-90");
    is(at(run("Check three sides", {"5", "3", "9"}), "Is it"), "No", "no triangle");
    is(at(run("Check three sides", {"2", "2√3", "4"}), "Type"), "Right, scalene", "surd sides");
    is(at(run("Geometric mean", {"4", "9"}), "Geo"), "6", "mean");
    r = run("Circle solver", {"", "", "10π"});
    is(at(r, "Radius"), "5", "circle radius");
    is(at(r, "Area"), "25π ≈ 78.5398", "circle area");
    r = run("Arcs and sectors", {"6", "60"});
    is(at(r, "Arc"), "2π ≈ 6.2832", "arc");
    is(at(r, "Sector"), "6π ≈ 18.8496", "sector");
    is(at(r, "Chord"), "6", "chord");
    is(at(run("Arcs and sectors", {"", "", "2π", "6π"}), "Central"), "60°", "sector backwards");
    r = run("Center from equation", {"−4", "6", "−12"});
    is(at(r, "Center"), "(2, −3)", "center");
    is(at(r, "Radius"), "5", "radius");
    is(at(r, "Standard"), "(x − 2)² + (y + 3)² = 25", "standard form");
    is(at(r, "General"), "x² + y² − 4x + 6y − 12 = 0", "general form");
    is(at(run("Equation from center", {"", "", "3"}), "Standard"), "x² + y² = 9", "origin circle");
    is(at(run("Crossing chords", {"4", "6", "3", ""}), "Part d"), "8", "chords");
    is(at(run("Sphere", {"3"}), "Volume"), "36π ≈ 113.0973", "sphere");
    is(at(run("Cone", {"3", "4"}), "Surface"), "24π ≈ 75.3982", "cone");
    is(at(run("Cylinder", {"2", "5"}), "Surface"), "28π ≈ 87.9646", "cylinder");
    is(at(run("Square pyramid", {"6", "4"}), "Surface"), "96", "pyramid");
    is(at(run("Cone frustum", {"6", "3", "4"}), "Volume"), "84π ≈ 263.8938", "frustum volume");
    is(at(run("Cone frustum", {"6", "3", "4"}), "Surface"), "90π ≈ 282.7433", "frustum surface");
    is(at(run("Box", {"1", "2", "2"}), "Diagonal"), "3", "box");
    is(at(run("Hemisphere", {"3"}), "Volume"), "18π ≈ 56.5487", "hemisphere");
    is(at(run("Any prism", {"6", "12", "10"}), "Surface"), "132", "prism");
    is(at(run("Any pyramid", {"36", "4", "24", "5"}), "Surface"), "96", "any pyramid");
    is(at(run("Regular polygon", {"6", "4"}), "Area"), "24√3 ≈ 41.5692", "hexagon");
    is(at(run("Regular polygon", {"6", "4"}), "Each"), "120°", "hexagon angle");
    is(at(run("Trapezoid", {"3", "5", "4"}), "Area"), "16", "trapezoid");
    r = run("Two points", {"1", "2", "4", "6"});
    is(at(r, "Distance"), "5", "distance");
    is(at(r, "Midpoint"), "(2.5, 4)", "midpoint");
    is(at(r, "Slope"), "4/3 ≈ 1.3333", "slope");
    is(at(r, "Line"), "y = (4/3)x + 2/3", "line");
    is(at(r, "Perpendicular slope"), "−0.75", "perpendicular");
    is(at(run("Two points", {"2", "1", "2", "5"}), "Line"), "x = 2", "vertical line");
    is(at(run("Two points", {"2", "1", "2", "5"}), "Perpendicular bis"), "y = 3", "bisector of vertical");
    is(at(run("Two points", {"0", "3", "4", "3"}), "Perpendicular bis"), "x = 2", "bisector of horizontal");
    is(at(run("Split a segment", {"6", "6", "−12", "−3", "5", "4"}), "Point"), "(−4, 1)", "section");
    is(at(run("Other endpoint", {"1", "1", "3", "4"}), "Other"), "(5, 7)", "endpoint");
    is(at(run("Point and slope", {"2", "3", "2"}), "Perpendicular line"), "y = −0.5x + 4", "perpendicular line");
    is(at(run("Point and slope", {"2", "3", "1"}), "Line"), "y = x + 1", "unit slope");
    is(at(run("Rotate", {"90", "", "", "", "3", "1"}), "A (3, 1)"), "A′ (−1, 3)", "rotate 90");
    is(at(run("Rotate", {"180", "", "1", "1", "3", "1"}), "A"), "A′ (−1, 1)", "rotate about a point");
    is(at(run("Dilate", {"2", "", "1", "1", "3", "2"}), "A"), "A′ (5, 3)", "dilate");
    is(at(run("Reflect over y = −x", {"3", "1"}), "A"), "A′ (−1, −3)", "reflect");
    is(at(run("Reflect over a line", {"2", "", "5", "1"}), "A"), "A′ (−1, 1)", "reflect over x = 2");
    is(at(run("Translate", {"−2", "", "5", "1", "0", "0"}), "B"), "B′ (−2, 0)", "translate");
    is(at(run("Simplify a radical", {"", "50"}), "Simplified"), "5√2", "√50");
    is(at(run("Simplify a radical", {"1/2", "12"}), "Simplified"), "√3", "half √12");
    is(at(run("Simplify a radical", {"1/3", "18"}), "Simplified"), "√2", "third √18");
    is(at(run("Simplify a radical", {"2/3", "5"}), "Simplified"), "2√5/3", "two thirds √5");
    is(at(run("Simplify a radical", {"", "49"}), "Simplified"), "7", "√49");
    is(at(run("Simplify a radical", {"", "0"}), "Simplified"), "0", "√0");
    is(at(run("System of equations", {"2", "1", "7", "1", "−1", "2"}), "The lines"), "(3, 1)", "system");
    is(at(run("System of equations", {"1", "1", "2", "2", "2", "4"}), "Answer"), "Infinitely many: same line", "same line");
    is(at(run("System of equations", {"1", "1", "2", "2", "2", "5"}), "Answer"), "No solution: parallel lines", "parallel");
    is(at(run("Vector finder", {"", "", "−1", "√3"}), "Direction"), "120°", "vector");
    is(at(run("Polygon angles", {"5"}), "Interior"), "540°", "pentagon");
    const auto table = [](const char *text) {
        const Truth t = Logic::table(text);
        std::string out = t.error.empty() ? "" : "error";
        for (const bool v : t.values) out += v ? 'T' : 'F';
        return out;
    };
    is(table("P→Q"), "TFTT", "implies");
    is(table("P↔Q"), "TFFT", "iff");
    is(table("P⊕Q"), "FTTF", "xor");
    is(table("¬P∨Q"), "TFTT", "contrapositive form");
    is(table("¬(P∧Q)"), "FTTT", "not and");
    is(table("P→Q→P"), "TTTT", "right associative");
    is(table("P∧Q∨R"), "TTTFTFTF", "precedence");
    for (const char *bad : {"P∧", "(P", "PQ", "∧P", "", "()"}) check(!Logic::table(bad).error.empty(), std::string("refuses ") + bad);
}

static void properties() {
    std::mt19937 random(42);
    std::uniform_real_distribution<double> length(1, 60), angle(8, 160);
    for (int i = 0; i < 4000; ++i) {
        const double a = length(random), b = length(random), C = angle(random);
        const double c = std::sqrt(a * a + b * b - 2 * a * b * cosine(C));
        const double A = angleFrom((b * b + c * c - a * a) / (2 * b * c)), B = 180 - A - C;
        const double whole[6]{a, b, c, A, B, C};
        for (int mask = 0; mask < 64; ++mask) {
            Values v(6);
            int count = 0;
            for (int k = 0; k < 6; ++k) if (mask >> k & 1) { v[k] = whole[k]; ++count; }
            if (count < 3 || !(mask & 7)) continue;
            const Result r = solveAny(v);
            bool found = false;
            for (size_t k = 0; r.error.empty() && k + 2 < r.lines.size(); ++k) {
                if (r.lines[k].label != "Side a") continue;
                const std::string want = show(a), other = show(b), third = show(c);
                found = found || (r.lines[k].value == want && r.lines[k + 1].value == other && r.lines[k + 2].value == third);
            }
            check(found, "any triangle mask " + std::to_string(mask) + " " + r.error);
        }
        const double h = std::sqrt(a * a + b * b), right[5]{a, b, h, angleFrom(b / h), 90 - angleFrom(b / h)};
        for (int mask = 0; mask < 32; ++mask) {
            Values v(5);
            int count = 0;
            for (int k = 0; k < 5; ++k) if (mask >> k & 1) { v[k] = right[k]; ++count; }
            if (count < 2 || !(mask & 7)) continue;
            const Result r = solveRight(v);
            check(r.error.empty() && r.lines[0].value == show(a) && r.lines[1].value == show(b), "right triangle mask " + std::to_string(mask));
        }
        const double p = a * a / h, q = b * b / h, alt = a * b / h, parts[6]{a, b, h, alt, p, q};
        for (int one = 0; one < 6; ++one)
            for (int two = one + 1; two < 6; ++two) {
                Values v(6);
                v[one] = parts[one];
                v[two] = parts[two];
                const Result r = altitude(v);
                const bool flipped = one == 2 && two == 3 && b > a;
                check(r.error.empty() && r.lines[0].value == show(flipped ? b : a) && r.lines[4].value == show(flipped ? q : p),
                      "altitude " + std::to_string(one) + std::to_string(two) + " " + r.error);
            }
    }
}

static void empty() {
    for (const Topic &topic : topics())
        for (const Tool &tool : topic.tools) {
            if (!tool.solve || tool.fields.empty()) continue;
            check(!tool.solve(Values(tool.fields.size())).error.empty(), std::string(tool.name) + " explains an empty form");
            for (const double value : {0.0, -3.0, 1e-9, 1e9}) {
                const Result r = tool.solve(Values(tool.fields.size(), value));
                for (const Line &line : r.lines)
                    check(line.value.find("nan") == std::string::npos && line.value.find("inf") == std::string::npos,
                          std::string(tool.name) + " gives " + line.value);
            }
        }
}

int main() {
    text();
    known();
    properties();
    empty();
    std::cout << checks - failures << " geometry checks passed, " << failures << " failed\n";
    return failures ? 1 : 0;
}
