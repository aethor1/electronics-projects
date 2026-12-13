#pragma once
#include "MathText.h"
#include <algorithm>
#include <array>
#include <optional>
#include <utility>
#include <vector>

namespace school::geometry {

using Value = std::optional<double>;
using Values = std::vector<Value>;

struct Point {
    double x = 0, y = 0;
};

struct Drawing {
    enum class Kind : uint8_t { None, Shape, Circle, Parts } kind = Kind::None;
    std::vector<Point> shape, image;
    std::vector<std::string> corners, sides;
    std::vector<std::pair<Point, Point>> extra;
    bool axes = false;
    int square = -1;
    double sweep = 360;
    std::string label;
};

struct Line {
    std::string label, value;
};

struct Result {
    std::string error;
    std::vector<Line> lines;
    Drawing drawing;
    void add(const std::string &label, const std::string &value) { lines.push_back({label, value}); }
    void add(const std::string &label, const char *value) { lines.push_back({label, value}); }
    void add(const std::string &label, double value) { lines.push_back({label, show(value)}); }
};

struct Tool {
    const char *name, *hint;
    std::vector<std::string> fields;
    int columns;
    Result (*solve)(const Values &);
};

struct Topic {
    const char *name, *detail;
    std::vector<Tool> tools;
};

inline Result fail(const char *why) {
    Result r;
    r.error = why;
    return r;
}
inline double radians(double angle) { return angle * kPi / 180; }
inline double sine(double angle) {
    const double v = std::sin(radians(angle));
    for (const double nice : {0.0, 0.5, 1.0})
        if (std::fabs(std::fabs(v) - nice) < 1e-14) return v < 0 ? -nice : nice;
    return v;
}
inline double cosine(double angle) { return sine(90 - angle); }
inline double angleFrom(double cosineValue) {
    const double angle = std::acos(std::clamp(cosineValue, -1.0, 1.0)) * 180 / kPi;
    return std::fabs(angle - std::round(angle)) < 1e-9 ? std::round(angle) : angle;
}
inline int given(const Values &v) {
    return int(std::count_if(v.begin(), v.end(), [](const Value &x) { return bool(x); }));
}
inline bool positive(const Values &v) {
    return std::all_of(v.begin(), v.end(), [](const Value &x) { return !x || *x > 0; });
}
inline bool close(double a, double b) { return std::fabs(a - b) <= 0.005 * std::fmax(std::fabs(a), std::fabs(b)); }
inline std::string pair(Point p) { return "(" + brief(p.x) + ", " + brief(p.y) + ")"; }

inline Drawing triangle(double a, double b, double c, const std::vector<std::string> &corners,
                        const std::array<std::string, 3> &sides) {
    Drawing d;
    d.kind = Drawing::Kind::Shape;
    const double x = (b * b + c * c - a * a) / (2 * c);
    d.shape = {{0, 0}, {c, 0}, {x, std::sqrt(std::fmax(0, b * b - x * x))}};
    d.corners = corners;
    d.sides = {sides[2], sides[0], sides[1]};
    return d;
}

inline Drawing rightTriangle(double a, double b, double c, const std::string &angleA, const std::string &angleB) {
    Drawing d;
    d.kind = Drawing::Kind::Shape;
    d.shape = {{0, 0}, {b, 0}, {0, a}};
    d.corners = {"", angleA, angleB};
    d.sides = {brief(b), brief(c), brief(a)};
    d.square = 0;
    return d;
}

inline std::string byAngles(double a, double b, double c) {
    std::array<double, 3> s{a, b, c};
    std::sort(s.begin(), s.end());
    const double gap = s[2] * s[2] - s[0] * s[0] - s[1] * s[1];
    if (std::fabs(gap) < 1e-9 * s[2] * s[2]) return "Right";
    return gap > 0 ? "Obtuse" : "Acute";
}
inline std::string bySides(double a, double b, double c) {
    const auto same = [](double x, double y) { return std::fabs(x - y) < 1e-9 * std::fmax(x, y); };
    const int pairs = same(a, b) + same(b, c) + same(a, c);
    return pairs == 3 ? "equilateral" : pairs ? "isosceles" : "scalene";
}

inline Result solveRight(const Values &v) {
    if (!positive(v)) return fail("Every measure has to be more than 0.");
    Value a = v[0], b = v[1], c = v[2], A = v[3], B = v[4];
    if ((A && *A >= 90) || (B && *B >= 90)) return fail("The two smaller angles have to be under 90°.");
    if (A && B && std::fabs(*A + *B - 90) > 0.5) return fail("Angles A and B have to add up to 90°.");
    if (!a && !b && !c) return fail("Type at least one side.");
    if (given(v) < 2) return fail("Type one more side or angle.");
    if (!A && B) A = 90 - *B;
    double x, y;
    if (c && ((a && *a >= *c) || (b && *b >= *c))) return fail("The hypotenuse has to be the longest side.");
    if (a && b) { x = *a; y = *b; }
    else if (c && a) { x = *a; y = std::sqrt(*c * *c - x * x); }
    else if (c && b) { y = *b; x = std::sqrt(*c * *c - y * y); }
    else if (a) { x = *a; y = x * cosine(*A) / sine(*A); }
    else if (b) { y = *b; x = y * sine(*A) / cosine(*A); }
    else { x = *c * sine(*A); y = *c * cosine(*A); }
    const double z = std::sqrt(x * x + y * y), solved = angleFrom(y / z);
    if ((c && !close(*c, z)) || (A && std::fabs(*A - solved) > 0.5)) return fail("Those numbers don't fit one right triangle.");
    const double angle = A && std::fabs(*A - solved) < 1e-6 ? *A : solved;
    Result r;
    r.drawing = rightTriangle(x, y, z, "A", "B");
    r.add("Leg a (across from A)", x);
    r.add("Leg b (across from B)", y);
    r.add("Hypotenuse c", z);
    r.add("Angle A", degrees(angle));
    r.add("Angle B", degrees(90 - angle));
    r.add("sin A = a / c", x / z);
    r.add("cos A = b / c", y / z);
    r.add("tan A = a / b", x / y);
    r.add("Area", x * y / 2);
    r.add("Perimeter", x + y + z);
    return r;
}

struct Sides {
    double a, b, c;
};

inline bool fits(const Values &v, const Sides &s) {
    const double side[3]{s.a, s.b, s.c};
    for (int i = 0; i < 3; ++i) {
        if (v[i] && !close(*v[i], side[i])) return false;
        const double p = side[(i + 1) % 3], q = side[(i + 2) % 3];
        if (v[i + 3] && std::fabs(*v[i + 3] - angleFrom((p * p + q * q - side[i] * side[i]) / (2 * p * q))) > 0.5) return false;
    }
    return true;
}

inline Result solveAny(const Values &v) {
    if (!positive(v)) return fail("Every measure has to be more than 0.");
    double angle[3]{}, side[3]{}, total = 0;
    bool hasAngle[3]{}, hasSide[3]{};
    int angles = 0, sides = 0;
    for (int i = 0; i < 3; ++i) {
        if (v[i]) { side[i] = *v[i]; hasSide[i] = true; ++sides; }
        if (v[i + 3]) { angle[i] = *v[i + 3]; hasAngle[i] = true; ++angles; total += angle[i]; }
    }
    if (!sides) return fail("Type at least one side.");
    if (sides + angles < 3) return fail("Type three measures, with at least one side.");
    if (angles == 3 ? std::fabs(total - 180) > 0.5 : total >= 180) return fail("The angles of a triangle add up to 180°.");
    for (int i = 0; angles == 2 && i < 3; ++i)
        if (!hasAngle[i]) { angle[i] = 180 - total; hasAngle[i] = true; ++angles; }
    std::vector<Sides> found;
    const auto keep = [&](double s0, double s1, double s2, int first) {
        double s[3];
        s[first] = s0; s[(first + 1) % 3] = s1; s[(first + 2) % 3] = s2;
        for (int i = 0; i < 3; ++i)
            if (s[i] >= (s[(i + 1) % 3] + s[(i + 2) % 3]) * (1 - 1e-12)) return;
        found.push_back({s[0], s[1], s[2]});
    };
    if (sides == 3) {
        keep(side[0], side[1], side[2], 0);
        if (found.empty()) return fail("Those sides can't close up into a triangle.");
    } else if (angles == 3) {
        int known = 0;
        while (!hasSide[known]) ++known;
        const double scale = side[known] / sine(angle[known]);
        keep(scale * sine(angle[0]), scale * sine(angle[1]), scale * sine(angle[2]), 0);
    } else {
        int missing = 0;
        while (hasSide[missing]) ++missing;
        const int p = (missing + 1) % 3, q = (missing + 2) % 3;
        if (hasAngle[missing]) {
            keep(std::sqrt(side[p] * side[p] + side[q] * side[q] - 2 * side[p] * side[q] * cosine(angle[missing])),
                 side[p], side[q], missing);
        } else {
            const int known = hasAngle[p] ? p : q, other = known == p ? q : p;
            const double along = side[other] * cosine(angle[known]), height = side[other] * sine(angle[known]);
            double inside = side[known] * side[known] - height * height;
            if (std::fabs(inside) < 1e-10 * height * height) inside = 0;
            if (inside < 0) return fail("No triangle fits: the side across from that angle is too short.");
            const double step = std::sqrt(inside);
            if (along + step > 1e-9) keep(along + step, side[p], side[q], missing);
            if (step > 0 && along - step > 1e-9 * side[other]) keep(along - step, side[p], side[q], missing);
        }
    }
    found.erase(std::remove_if(found.begin(), found.end(), [&](const Sides &s) { return !fits(v, s); }), found.end());
    if (found.empty()) return fail("Those numbers don't fit one triangle.");
    Result r;
    for (size_t i = 0; i < found.size(); ++i) {
        const auto [a, b, c] = found[i];
        if (!i) r.drawing = triangle(a, b, c, {"A", "B", "C"}, {brief(a), brief(b), brief(c)});
        if (found.size() > 1) r.add(i ? "Also possible" : "Two triangles fit", i ? "Triangle 2" : "Triangle 1 (drawn)");
        const double A = angleFrom((b * b + c * c - a * a) / (2 * b * c)), B = angleFrom((a * a + c * c - b * b) / (2 * a * c));
        r.add("Side a", a);
        r.add("Side b", b);
        r.add("Side c", c);
        r.add("Angle A", degrees(A));
        r.add("Angle B", degrees(B));
        r.add("Angle C", degrees(180 - A - B));
        const double s = (a + b + c) / 2;
        r.add("Area", std::sqrt(std::fmax(0, s * (s - a) * (s - b) * (s - c))));
        r.add("Perimeter", a + b + c);
        r.add("Type", byAngles(a, b, c) + ", " + bySides(a, b, c));
    }
    return r;
}

inline Result pythagorean(const Values &v) {
    if (!positive(v)) return fail("Sides have to be more than 0.");
    if (given(v) != 2) return fail("Fill in two sides and leave one blank.");
    Result r;
    double a, b, c;
    if (!v[2]) {
        a = *v[0]; b = *v[1]; c = std::sqrt(a * a + b * b);
        r.add("Hypotenuse c", c);
    } else {
        const double leg = v[0] ? *v[0] : *v[1];
        c = *v[2];
        if (leg >= c) return fail("The hypotenuse has to be the longest side.");
        const double other = std::sqrt(c * c - leg * leg);
        a = v[0] ? leg : other;
        b = v[0] ? other : leg;
        r.add(v[0] ? "Leg b" : "Leg a", other);
    }
    r.add("a² + b² = c²", brief(a * a) + " + " + brief(b * b) + " = " + brief(c * c));
    r.drawing = rightTriangle(a, b, c, "", "");
    return r;
}

inline Result altitude(const Values &v) {
    if (!positive(v)) return fail("Lengths have to be more than 0.");
    if (given(v) < 2) return fail("Type any two of the six lengths.");
    const Value &a = v[0], &b = v[1], &c = v[2], &h = v[3], &p = v[4], &q = v[5];
    double x = 0, y = 0;
    const auto root = [](double n) { return n > 0 ? std::sqrt(n) : 0.0; };
    if (p && q) { x = *p; y = *q; }
    else if (a && b) { const double z = root(*a * *a + *b * *b); x = *a * *a / z; y = *b * *b / z; }
    else if (a && c) { x = *a * *a / *c; y = *c - x; }
    else if (b && c) { y = *b * *b / *c; x = *c - y; }
    else if (c && p) { x = *p; y = *c - x; }
    else if (c && q) { y = *q; x = *c - y; }
    else if (a && p) { x = *p; y = *a * *a / x - x; }
    else if (b && q) { y = *q; x = *b * *b / y - y; }
    else if (h && p) { x = *p; y = *h * *h / x; }
    else if (h && q) { y = *q; x = *h * *h / y; }
    else if (a && h) { x = root(*a * *a - *h * *h); y = x ? *h * *h / x : 0; }
    else if (b && h) { y = root(*b * *b - *h * *h); x = y ? *h * *h / y : 0; }
    else if (a && q) { y = *q; x = (root(y * y + 4 * *a * *a) - y) / 2; }
    else if (b && p) { x = *p; y = (root(x * x + 4 * *b * *b) - x) / 2; }
    else {
        const double inside = *c * *c - 4 * *h * *h;
        if (inside < -1e-9 * *c * *c) return fail("The altitude can be at most half the hypotenuse.");
        x = (*c + root(inside)) / 2;
        y = *c - x;
    }
    if (!(x > 0 && y > 0)) return fail("No right triangle fits those lengths.");
    const double z = x + y, height = std::sqrt(x * y), one = std::sqrt(x * z), two = std::sqrt(y * z);
    const double all[]{one, two, z, height, x, y};
    for (int i = 0; i < 6; ++i)
        if (v[i] && !close(*v[i], all[i])) return fail("Those lengths don't fit one right triangle.");
    Result r;
    r.drawing.kind = Drawing::Kind::Shape;
    r.drawing.shape = {{0, 0}, {z, 0}, {x, height}};
    r.drawing.corners = {"", "", ""};
    r.drawing.sides = {"c = p + q", "b", "a"};
    r.drawing.extra = {{{x, 0}, {x, height}}};
    r.drawing.label = "h";
    r.drawing.square = 2;
    r.add("Leg a", one);
    r.add("Leg b", two);
    r.add("Hypotenuse c", z);
    r.add("Altitude h", height);
    r.add("Segment p (next to a)", x);
    r.add("Segment q (next to b)", y);
    r.add("Rules used", "h² = p·q\na² = p·c\nb² = q·c");
    return r;
}

inline Result geometricMean(const Values &v) {
    if (given(v) < 2 || !positive(v)) return fail("Type two numbers that are more than 0.");
    Result r;
    r.add("Geometric mean", std::sqrt(*v[0] * *v[1]));
    r.add("Formula", "x = √(a·b) = √(" + brief(*v[0] * *v[1]) + ")");
    return r;
}

inline Result checkTriangle(const Values &v) {
    if (given(v) < 3 || !positive(v)) return fail("Type all three side lengths.");
    std::array<double, 3> s{*v[0], *v[1], *v[2]};
    std::sort(s.begin(), s.end());
    Result r;
    const double gap = s[0] + s[1] - s[2];
    const bool ok = gap > 1e-12 * s[2], flat = std::fabs(gap) <= 1e-12 * s[2];
    r.add("Is it a triangle?", ok ? "Yes" : "No");
    r.add("Two shorter sides vs. longest", brief(s[0]) + " + " + brief(s[1]) + (ok ? " > " : flat ? " = " : " < ") + brief(s[2]));
    if (!ok) return r;
    const std::string kind = byAngles(s[0], s[1], s[2]);
    r.add("Type", kind + ", " + bySides(s[0], s[1], s[2]));
    r.add("a² + b² vs. c²", brief(s[0] * s[0] + s[1] * s[1]) + (kind == "Right" ? " = " : kind == "Obtuse" ? " < " : " > ") + brief(s[2] * s[2]));
    r.drawing = triangle(s[0], s[1], s[2], {"", "", ""}, {brief(s[0]), brief(s[1]), brief(s[2])});
    return r;
}

inline Result special45(const Values &v) {
    if (given(v) != 1 || !positive(v)) return fail("Type one length and leave the other blank.");
    const double leg = v[0] ? *v[0] : *v[1] / std::sqrt(2.0), hyp = leg * std::sqrt(2.0);
    Result r;
    r.drawing = rightTriangle(leg, leg, hyp, "45°", "45°");
    r.add("Each leg", leg);
    r.add("Hypotenuse", hyp);
    r.add("Pattern", "x : x : x√2");
    return r;
}

inline Result special30(const Values &v) {
    if (given(v) != 1 || !positive(v)) return fail("Type one length and leave the others blank.");
    const double leg = v[0] ? *v[0] : v[1] ? *v[1] / std::sqrt(3.0) : *v[2] / 2;
    Result r;
    r.drawing = rightTriangle(leg, leg * std::sqrt(3.0), leg * 2, "30°", "60°");
    r.add("Short leg (across from 30°)", leg);
    r.add("Long leg (across from 60°)", leg * std::sqrt(3.0));
    r.add("Hypotenuse", leg * 2);
    r.add("Pattern", "x : x√3 : 2x");
    return r;
}

inline Drawing circle(const std::string &label, double sweep = 360) {
    Drawing d;
    d.kind = Drawing::Kind::Circle;
    d.label = label;
    d.sweep = sweep;
    return d;
}

inline Result solveCircle(const Values &v) {
    if (given(v) != 1 || !positive(v)) return fail("Type one measure and leave the rest blank.");
    const double radius = v[0] ? *v[0] : v[1] ? *v[1] / 2 : v[2] ? *v[2] / (2 * kPi) : std::sqrt(*v[3] / kPi);
    Result r;
    r.drawing = circle("r = " + brief(radius));
    r.add("Radius", radius);
    r.add("Diameter", 2 * radius);
    r.add("Circumference = 2πr", 2 * kPi * radius);
    r.add("Area = πr²", kPi * radius * radius);
    return r;
}

inline Result sector(const Values &v) {
    if (given(v) != 2 || !positive(v)) return fail("Type two measures and leave two blank.");
    const Value &r0 = v[0], &t0 = v[1], &l0 = v[2], &s0 = v[3];
    double radius, angle;
    if (r0) {
        radius = *r0;
        angle = t0 ? *t0 : l0 ? *l0 * 180 / (kPi * radius) : *s0 * 360 / (kPi * radius * radius);
    } else if (t0) {
        angle = *t0;
        radius = l0 ? *l0 * 180 / (kPi * angle) : std::sqrt(*s0 * 360 / (kPi * angle));
    } else {
        radius = 2 * *s0 / *l0;
        angle = *l0 * 180 / (kPi * radius);
    }
    if (angle > 360 + 1e-9) return fail("That would be more than a full circle.");
    Result r;
    r.drawing = circle(degrees(angle), angle);
    r.add("Radius", radius);
    r.add("Central angle", degrees(angle));
    r.add("Arc length", kPi * radius * angle / 180);
    r.add("Sector area", kPi * radius * radius * angle / 360);
    r.add("Chord length", 2 * radius * sine(angle / 2));
    r.add("Inscribed angle on this arc", degrees(angle / 2));
    return r;
}

inline std::string shifted(const char *letter, double by) {
    if (tidy(by) == 0) return std::string(letter) + "²";
    return std::string("(") + letter + (by > 0 ? " − " : " + ") + brief(std::fabs(by)) + ")²";
}
inline std::string term(double value, const std::string &letters, bool first) {
    if (tidy(value) == 0) return "";
    const double size = std::fabs(value);
    const std::string number = !letters.empty() && std::fabs(size - 1) < 1e-12 ? "" : brief(size);
    const bool wrap = !letters.empty() && number.find('/') != std::string::npos;
    return (first ? (value < 0 ? "−" : "") : value < 0 ? " − " : " + ") + (wrap ? "(" + number + ")" : number) + letters;
}

inline Result circleLines(Point center, double square) {
    Result r;
    const double radius = std::sqrt(square);
    r.drawing = circle("r = " + brief(radius));
    r.add("Center", pair(center));
    r.add("Radius", radius);
    r.add("Standard form", shifted("x", center.x) + " + " + shifted("y", center.y) + " = " + brief(square));
    r.add("General form", "x² + y²" + term(-2 * center.x, "x", false) + term(-2 * center.y, "y", false) +
          term(center.x * center.x + center.y * center.y - square, "", false) + " = 0");
    return r;
}

inline Result circleEquation(const Values &v) {
    if (!v[2] || *v[2] <= 0) return fail("Type a radius that is more than 0.");
    return circleLines({v[0].value_or(0), v[1].value_or(0)}, *v[2] * *v[2]);
}

inline Result circleGeneral(const Values &v) {
    if (!given(v)) return fail("Type D, E and F. Blank counts as 0.");
    const double d = v[0].value_or(0), e = v[1].value_or(0), f = v[2].value_or(0);
    const double square = tidy(d * d / 4 + e * e / 4 - f);
    if (square < 0) return fail("No real circle: r² comes out negative.");
    if (square == 0) return fail("That is a single point, not a circle.");
    return circleLines({-d / 2, -e / 2}, square);
}

inline Result chords(const Values &v) {
    if (given(v) != 3 || !positive(v)) return fail("Type three parts and leave one blank.");
    int blank = 0;
    while (v[blank]) ++blank;
    const int partner = blank ^ 1, other = blank < 2 ? 2 : 0;
    const double product = *v[other] * *v[other + 1];
    static const char *const names[] = {"Part a", "Part b", "Part c", "Part d"};
    Result r;
    r.add(names[blank], product / *v[partner]);
    r.add("Rule", "a·b = c·d = " + brief(product));
    return r;
}

inline Result circleParts(const Values &) {
    Result r;
    r.drawing.kind = Drawing::Kind::Parts;
    r.add("Radius", "Center to the circle");
    r.add("Diameter", "Chord through the center, 2r");
    r.add("Chord", "Joins two points on the circle");
    r.add("Secant", "Line that crosses at two points");
    r.add("Tangent", "Touches once, ⊥ to the radius there");
    r.add("Arc", "Part of the circle itself");
    r.add("Central angle", "Vertex at the center, equals its arc");
    r.add("Inscribed angle", "Vertex on the circle, half its arc");
    return r;
}

inline bool all(const Values &v) { return given(v) == int(v.size()) && positive(v); }
inline Result needAll() { return fail("Fill in every box with a number more than 0."); }

inline Result single(const char *label, double value, const char *formula) {
    Result r;
    r.add(label, value);
    r.add("Formula", formula);
    return r;
}

inline Result regularPolygon(const Values &v) {
    if (!all(v)) return needAll();
    const double n = *v[0], s = *v[1];
    if (n < 3 || n > 1000 || n != std::floor(n)) return fail("Sides has to be a whole number, 3 or more.");
    const double half = 180 / n, apothem = s * cosine(half) / (2 * sine(half));
    Result r;
    r.add("Area", n * s * apothem / 2);
    r.add("Perimeter", n * s);
    r.add("Apothem", apothem);
    r.add("Each interior angle", degrees(180 - 360 / n));
    r.add("Formula", "A = apothem · perimeter / 2");
    if (n > 12) return r;
    r.drawing.kind = Drawing::Kind::Shape;
    for (int i = 0; i < int(n); ++i) {
        const double turn = 270 - half + 360 / n * i;
        r.drawing.shape.push_back({cosine(turn), sine(turn)});
    }
    r.drawing.sides = {brief(s)};
    return r;
}

inline Result solid(double volume, double surface, const char *volumeFormula, const char *surfaceFormula) {
    Result r;
    r.add("Volume", volume);
    r.add("Surface area", surface);
    r.add("Volume formula", volumeFormula);
    r.add("Surface formula", surfaceFormula);
    return r;
}

inline Result box(const Values &v) {
    if (!all(v)) return needAll();
    const double l = *v[0], w = *v[1], h = *v[2];
    auto r = solid(l * w * h, 2 * (l * w + l * h + w * h), "V = l·w·h", "SA = 2lw + 2lh + 2wh");
    r.add("Diagonal", std::sqrt(l * l + w * w + h * h));
    return r;
}
inline Result cylinder(const Values &v) {
    if (!all(v)) return needAll();
    const double r = *v[0], h = *v[1];
    return solid(kPi * r * r * h, 2 * kPi * r * (r + h), "V = πr²h", "SA = 2πr² + 2πrh");
}
inline Result cone(const Values &v) {
    if (!all(v)) return needAll();
    const double r = *v[0], h = *v[1], l = std::sqrt(r * r + h * h);
    auto out = solid(kPi * r * r * h / 3, kPi * r * (r + l), "V = πr²h / 3", "SA = πr² + πrl");
    out.add("Slant height l", l);
    return out;
}
inline Result sphere(const Values &v) {
    if (!all(v)) return needAll();
    const double r = *v[0];
    return solid(4 * kPi * r * r * r / 3, 4 * kPi * r * r, "V = 4πr³ / 3", "SA = 4πr²");
}
inline Result hemisphere(const Values &v) {
    if (!all(v)) return needAll();
    const double r = *v[0];
    return solid(2 * kPi * r * r * r / 3, 3 * kPi * r * r, "V = 2πr³ / 3", "SA = 3πr²");
}
inline Result squarePyramid(const Values &v) {
    if (!all(v)) return needAll();
    const double s = *v[0], h = *v[1], l = std::sqrt(h * h + s * s / 4);
    auto out = solid(s * s * h / 3, s * s + 2 * s * l, "V = s²h / 3", "SA = s² + 2sl");
    out.add("Slant height l", l);
    return out;
}
inline Result prism(const Values &v) {
    if (!positive(v) || !v[0] || !v[2]) return fail("Type the base area and the height.");
    Result r;
    r.add("Volume", *v[0] * *v[2]);
    if (v[1]) r.add("Surface area", 2 * *v[0] + *v[1] * *v[2]);
    r.add("Formulas", v[1] ? "V = B·h\nSA = 2B + P·h" : "V = B·h");
    return r;
}
inline Result pyramid(const Values &v) {
    if (!positive(v) || !v[0] || !v[1]) return fail("Type the base area and the height.");
    Result r;
    r.add("Volume", *v[0] * *v[1] / 3);
    const bool surface = v[2] && v[3];
    if (surface) r.add("Surface area", *v[0] + *v[2] * *v[3] / 2);
    r.add("Formulas", surface ? "V = B·h / 3\nSA = B + P·l / 2" : "V = B·h / 3");
    return r;
}
inline Result frustum(const Values &v) {
    if (!all(v)) return needAll();
    const double R = *v[0], r = *v[1], h = *v[2], l = std::sqrt(h * h + (R - r) * (R - r));
    auto out = solid(kPi * h * (R * R + R * r + r * r) / 3, kPi * (R * R + r * r + (R + r) * l),
                     "V = πh(R² + Rr + r²) / 3", "SA = π(R² + r² + (R + r)l)");
    out.add("Slant height l", l);
    return out;
}

inline std::string slopeLine(double m, double b) {
    const std::string x = term(m, "x", true);
    return "y = " + (x.empty() ? brief(b) : x + term(b, "", false));
}

inline void plot(Result &r, const std::vector<Point> &points, const std::vector<std::string> &names) {
    r.drawing.kind = Drawing::Kind::Shape;
    r.drawing.axes = true;
    r.drawing.shape = points;
    r.drawing.corners = names;
}

inline Result twoPoints(const Values &v) {
    if (given(v) < 4) return fail("Type both points.");
    const Point p{*v[0], *v[1]}, q{*v[2], *v[3]}, middle{(p.x + q.x) / 2, (p.y + q.y) / 2};
    const double dx = tidy(q.x - p.x), dy = tidy(q.y - p.y);
    if (!dx && !dy) return fail("Those are the same point.");
    Result r;
    r.add("Distance", std::sqrt(dx * dx + dy * dy));
    r.add("Midpoint", pair(middle));
    if (dx) r.add("Slope", dy / dx);
    else r.add("Slope", "Undefined (vertical)");
    r.add("Line", dx ? slopeLine(dy / dx, p.y - dy / dx * p.x) : "x = " + brief(p.x));
    if (dy) r.add("Perpendicular slope", -dx / dy);
    else r.add("Perpendicular slope", "Undefined (vertical)");
    r.add("Perpendicular bisector", dy ? slopeLine(-dx / dy, middle.y + dx / dy * middle.x) : "x = " + brief(middle.x));
    plot(r, {p, q}, {"1", "2"});
    return r;
}

inline Result otherEnd(const Values &v) {
    if (given(v) < 4) return fail("Type the endpoint and the midpoint.");
    const Point p{*v[0], *v[1]}, m{*v[2], *v[3]}, q{2 * m.x - p.x, 2 * m.y - p.y};
    Result r;
    r.add("Other endpoint", pair(q));
    r.add("Formula", "2 · midpoint − endpoint");
    plot(r, {p, m, q}, {"End", "Mid", "?"});
    return r;
}

inline Result section(const Values &v) {
    if (given(v) < 6) return fail("Type both points and the ratio.");
    const double m = *v[4], n = *v[5];
    if (m < 0 || n < 0 || m + n == 0) return fail("The ratio needs numbers that are 0 or more.");
    const Point p{*v[0], *v[1]}, q{*v[2], *v[3]}, at{(m * q.x + n * p.x) / (m + n), (m * q.y + n * p.y) / (m + n)};
    Result r;
    r.add("Point that splits it " + brief(m) + ":" + brief(n), pair(at));
    r.add("Measured from", "Point 1 toward point 2");
    plot(r, {p, at, q}, {"1", "?", "2"});
    return r;
}

inline Result pointSlope(const Values &v) {
    if (given(v) < 3) return fail("Type the point and the slope.");
    const double x = *v[0], y = *v[1], m = tidy(*v[2]);
    Result r;
    r.add("Line", slopeLine(m, y - m * x));
    r.add("Parallel slope", m);
    r.add("Perpendicular line", m ? slopeLine(-1 / m, y + x / m) : "x = " + brief(x));
    if (m) r.add("Perpendicular slope", -1 / m);
    else r.add("Perpendicular slope", "Undefined (vertical)");
    return r;
}

template <class Move> Result transform(const Values &v, size_t from, Move move) {
    Result r;
    static const char *const names[] = {"A", "B", "C", "D", "E", "F"};
    for (size_t i = from, k = 0; i + 1 < v.size(); i += 2, ++k) {
        if (!v[i] && !v[i + 1]) continue;
        if (!v[i] || !v[i + 1]) return fail("One point is missing its x or y.");
        const Point p{*v[i], *v[i + 1]}, q = move(p);
        r.add(std::string(names[k]) + " " + pair(p), std::string(names[k]) + "′ " + pair(q));
        r.drawing.shape.push_back(p);
        r.drawing.image.push_back(q);
        r.drawing.corners.push_back(names[k]);
    }
    if (r.lines.empty()) return fail("Type at least one point.");
    r.drawing.kind = Drawing::Kind::Shape;
    r.drawing.axes = true;
    return r;
}

inline Result translate(const Values &v) {
    if (!v[0] && !v[1]) return fail("Type how far to move.");
    const double x = v[0].value_or(0), y = v[1].value_or(0);
    return transform(v, 2, [=](Point p) { return Point{p.x + x, p.y + y}; });
}
inline Result rotate(const Values &v) {
    if (!v[0]) return fail("Type the angle in degrees.");
    const double c = cosine(*v[0]), s = sine(*v[0]);
    const Point o{v[2].value_or(0), v[3].value_or(0)};
    return transform(v, 4, [=](Point p) {
        return Point{o.x + (p.x - o.x) * c - (p.y - o.y) * s, o.y + (p.x - o.x) * s + (p.y - o.y) * c};
    });
}
inline Result dilate(const Values &v) {
    if (!v[0] || *v[0] == 0) return fail("Type a scale factor that isn't 0.");
    const double k = *v[0];
    const Point o{v[2].value_or(0), v[3].value_or(0)};
    return transform(v, 4, [=](Point p) { return Point{o.x + k * (p.x - o.x), o.y + k * (p.y - o.y)}; });
}
inline Result reflectLine(const Values &v) {
    if (bool(v[0]) == bool(v[1])) return fail("Fill in either x = or y =.");
    const bool upright = bool(v[0]);
    const double k = upright ? *v[0] : *v[1];
    return transform(v, 2, [=](Point p) { return upright ? Point{2 * k - p.x, p.y} : Point{p.x, 2 * k - p.y}; });
}

inline Result simplify(const Values &v) {
    if (!v[1] || *v[1] < 0) return fail("Type a number under the root that is 0 or more.");
    const double outside = v[0].value_or(1), inside = *v[1];
    if (inside > 1e9) return fail("That's too big. Try a number under a billion.");
    Result r;
    int64_t under = int64_t(inside), out = 1;
    if (double(under) == inside && under > 0) {
        for (int64_t k = 2; k * k <= under; ++k)
            while (under % (k * k) == 0) { under /= k * k; out *= k; }
        const std::string root = under == 1 ? "" : "√" + std::to_string(under), front = brief(outside * double(out));
        const size_t slash = front.find('/');
        std::string top = front.substr(0, slash);
        if (!root.empty() && top == "1") top = "";
        if (!root.empty() && top == "−1") top = "−";
        r.add("Simplified", top + root + (slash == std::string::npos ? "" : front.substr(slash)));
        if (out > 1 && under > 1) r.add("Because", std::to_string(int64_t(inside)) + " = " + std::to_string(out) + "² · " + std::to_string(under));
    } else r.add("Simplified", brief(outside * std::sqrt(inside)));
    r.add("Decimal", decimal(outside * std::sqrt(inside), 6));
    return r;
}

inline Result linearSystem(const Values &v) {
    double k[6];
    for (int i = 0; i < 6; ++i) k[i] = v[i].value_or(0);
    if ((!k[0] && !k[1]) || (!k[3] && !k[4])) return fail("Each equation needs an x or a y.");
    const double det = k[0] * k[4] - k[3] * k[1], dx = k[2] * k[4] - k[5] * k[1], dy = k[0] * k[5] - k[3] * k[2];
    Result r;
    if (std::fabs(det) <= 1e-12 * (std::fabs(k[0] * k[4]) + std::fabs(k[3] * k[1]))) {
        const double size = std::fabs(k[2] * k[4]) + std::fabs(k[5] * k[1]) + std::fabs(k[0] * k[5]) + std::fabs(k[3] * k[2]);
        r.add("Answer", std::fabs(dx) + std::fabs(dy) <= 1e-12 * size ? "Infinitely many: same line" : "No solution: parallel lines");
        return r;
    }
    r.add("x", dx / det);
    r.add("y", dy / det);
    r.add("The lines cross at", pair({dx / det, dy / det}));
    return r;
}

inline Result vectorFinder(const Values &v) {
    if (!v[2] && !v[3]) return fail("Type the end point. A blank start counts as 0.");
    const Point p{v[0].value_or(0), v[1].value_or(0)}, q{v[2].value_or(0), v[3].value_or(0)};
    const double dx = tidy(q.x - p.x), dy = tidy(q.y - p.y);
    Result r;
    r.add("Component form", "<" + brief(dx) + ", " + brief(dy) + ">");
    r.add("Magnitude", std::sqrt(dx * dx + dy * dy));
    if (!dx && !dy) {
        r.add("Direction", "None: zero vector");
        return r;
    }
    const double angle = std::atan2(dy, dx) * 180 / kPi;
    r.add("Direction", degrees(angle < 0 ? angle + 360 : angle));
    plot(r, {p, q}, {"", "End"});
    return r;
}

inline Result polygonAngles(const Values &v) {
    if (!v[0] || *v[0] < 3 || *v[0] > 100000 || *v[0] != std::floor(*v[0])) return fail("Type a whole number of sides, 3 or more.");
    const double n = *v[0];
    Result r;
    r.add("Interior angles add to", degrees((n - 2) * 180));
    r.add("Each interior angle, if regular", degrees(180 - 360 / n));
    r.add("Exterior angles add to", "360°");
    r.add("Each exterior angle, if regular", degrees(360 / n));
    r.add("Diagonals", n * (n - 3) / 2);
    return r;
}

inline std::vector<std::string> withPoints(std::vector<std::string> fields) {
    for (const char *name : {"A", "B", "C", "D", "E", "F"}) {
        fields.push_back(std::string(name) + " x");
        fields.push_back(std::string(name) + " y");
    }
    return fields;
}

inline const std::vector<Topic> &topics() {
    static const std::vector<Topic> list{
        {"Triangles", "Right, any, special", {
            {"Right triangle", "Type any two, with at least one side.", {"Leg a", "Leg b", "Hypotenuse c", "Angle A°", "Angle B°"}, 1, solveRight},
            {"Any triangle", "Type three, with at least one side.", {"Side a", "A°", "Side b", "B°", "Side c", "C°"}, 2,
             [](const Values &v) { return solveAny({v[0], v[2], v[4], v[1], v[3], v[5]}); }},
            {"Pythagorean theorem", "Leave the missing side blank.", {"Leg a", "Leg b", "Hypotenuse c"}, 1, pythagorean},
            {"Hypotenuse altitude", "Type any two. p is next to a, q to b.", {"Leg a", "Leg b", "Hyp c", "Alt h", "Seg p", "Seg q"}, 2, altitude},
            {"30-60-90 triangle", "Type one length.", {"Short leg", "Long leg", "Hypotenuse"}, 1, special30},
            {"45-45-90 triangle", "Type one length.", {"Leg", "Hypotenuse"}, 1, special45},
            {"Check three sides", "Does it close? Is it right?", {"Side 1", "Side 2", "Side 3"}, 1, checkTriangle},
            {"Geometric mean", "Type two numbers.", {"First number", "Second number"}, 1, geometricMean}}},
        {"Circles", "Solver, arcs, equations", {
            {"Circle solver", "Type one. 10π works too.", {"Radius", "Diameter", "Circumference", "Area"}, 1, solveCircle},
            {"Arcs and sectors", "Type any two.", {"Radius", "Central angle°", "Arc length", "Sector area"}, 1, sector},
            {"Equation from center", "Blank center means (0, 0).", {"Center x", "Center y", "Radius"}, 1, circleEquation},
            {"Center from equation", "x² + y² + Dx + Ey + F = 0", {"D", "E", "F"}, 1, circleGeneral},
            {"Crossing chords", "a·b = c·d. Leave one blank.", {"Part a", "Part b", "Part c", "Part d"}, 1, chords},
            {"Parts of a circle", "", {}, 1, circleParts}}},
        {"Area", "Flat shapes", {
            {"Triangle", "A = b·h / 2", {"Base", "Height"}, 1,
             [](const Values &v) { return all(v) ? single("Area", *v[0] * *v[1] / 2, "A = b·h / 2") : needAll(); }},
            {"Rectangle", "A = l·w", {"Length", "Width"}, 1, [](const Values &v) {
                if (!all(v)) return needAll();
                auto r = single("Area", *v[0] * *v[1], "A = l·w");
                r.add("Perimeter", 2 * (*v[0] + *v[1]));
                r.add("Diagonal", std::sqrt(*v[0] * *v[0] + *v[1] * *v[1]));
                return r;
            }},
            {"Parallelogram", "A = b·h", {"Base", "Height"}, 1,
             [](const Values &v) { return all(v) ? single("Area", *v[0] * *v[1], "A = b·h") : needAll(); }},
            {"Trapezoid", "A = (b₁ + b₂)·h / 2", {"Base 1", "Base 2", "Height"}, 1,
             [](const Values &v) { return all(v) ? single("Area", (*v[0] + *v[1]) * *v[2] / 2, "A = (b₁ + b₂)·h / 2") : needAll(); }},
            {"Kite or rhombus", "A = d₁·d₂ / 2", {"Diagonal 1", "Diagonal 2"}, 1,
             [](const Values &v) { return all(v) ? single("Area", *v[0] * *v[1] / 2, "A = d₁·d₂ / 2") : needAll(); }},
            {"Regular polygon", "All sides equal.", {"Number of sides", "Side length"}, 1, regularPolygon},
            {"Circle", "A = πr²", {"Radius"}, 1, [](const Values &v) { return all(v) ? solveCircle({v[0], {}, {}, {}}) : needAll(); }},
            {"Ellipse", "A = π·a·b", {"Half-width a", "Half-height b"}, 1,
             [](const Values &v) { return all(v) ? single("Area", kPi * *v[0] * *v[1], "A = π·a·b") : needAll(); }}}},
        {"Volume and surface", "Solid shapes", {
            {"Box", "Rectangular prism", {"Length", "Width", "Height"}, 1, box},
            {"Cylinder", "V = πr²h", {"Radius", "Height"}, 1, cylinder},
            {"Cone", "V = πr²h / 3", {"Radius", "Height"}, 1, cone},
            {"Sphere", "V = 4πr³ / 3", {"Radius"}, 1, sphere},
            {"Hemisphere", "Surface includes the flat base.", {"Radius"}, 1, hemisphere},
            {"Square pyramid", "V = s²h / 3", {"Base side", "Height"}, 1, squarePyramid},
            {"Any prism", "Perimeter is only for surface area.", {"Base area B", "Base perimeter P", "Height h"}, 1, prism},
            {"Any pyramid", "Last two are only for surface area.", {"Base area B", "Height h", "Base perimeter P", "Slant height l"}, 1, pyramid},
            {"Cone frustum", "A cone with its tip cut off.", {"Bottom radius R", "Top radius r", "Height h"}, 1, frustum}}},
        {"Lines and points", "Distance, midpoint, slope", {
            {"Two points", "Distance, midpoint, slope, line", {"x₁", "y₁", "x₂", "y₂"}, 2, twoPoints},
            {"Point and slope", "Line and its perpendicular", {"Point x", "Point y", "Slope"}, 1, pointSlope},
            {"Other endpoint", "From one end and the midpoint", {"End x", "End y", "Mid x", "Mid y"}, 2, otherEnd},
            {"Split a segment", "Ratio m:n, from point 1", {"x₁", "y₁", "x₂", "y₂", "m", "n"}, 2, section}}},
        {"Transformations", "Reflect, rotate, move, dilate", {
            {"Translate", "How far right and up?", withPoints({"Right", "Up"}), 2, translate},
            {"Rotate", "Counterclockwise. Center is optional.", withPoints({"Angle°", "", "Cen. x", "Cen. y"}), 2, rotate},
            {"Dilate", "Center is optional.", withPoints({"Scale", "", "Cen. x", "Cen. y"}), 2, dilate},
            {"Reflect over x-axis", "(x, y) → (x, −y)", withPoints({}), 2,
             [](const Values &v) { return transform(v, 0, [](Point p) { return Point{p.x, -p.y}; }); }},
            {"Reflect over y-axis", "(x, y) → (−x, y)", withPoints({}), 2,
             [](const Values &v) { return transform(v, 0, [](Point p) { return Point{-p.x, p.y}; }); }},
            {"Reflect over y = x", "(x, y) → (y, x)", withPoints({}), 2,
             [](const Values &v) { return transform(v, 0, [](Point p) { return Point{p.y, p.x}; }); }},
            {"Reflect over y = −x", "(x, y) → (−y, −x)", withPoints({}), 2,
             [](const Values &v) { return transform(v, 0, [](Point p) { return Point{-p.y, -p.x}; }); }},
            {"Reflect over a line", "Fill in x = or y =, not both.", withPoints({"x =", "y ="}), 2, reflectLine}}},
        {"More tools", "Radicals, systems, logic", {
            {"Simplify a radical", "Outside is the number in front.", {"Outside", "Under the root"}, 1, simplify},
            {"System of equations", "Ax + By = C, one equation per row", {"A", "B", "C", "A", "B", "C"}, 3, linearSystem},
            {"Vector finder", "Blank start means (0, 0).", {"From x", "From y", "To x", "To y"}, 2, vectorFinder},
            {"Polygon angles", "Interior, exterior, diagonals", {"Number of sides"}, 1, polygonAngles},
            {"Truth table", "Up to four letters", {}, 0, nullptr}}}};
    return list;
}

struct Truth {
    std::string error, letters;
    std::vector<bool> values;
};

class Logic {
public:
    static Truth table(const std::string &text) {
        Truth out;
        if (text.empty()) { out.error = "Type an expression first."; return out; }
        for (const char letter : {'P', 'Q', 'R', 'S'})
            if (text.find(letter) != std::string::npos) out.letters += letter;
        const int rows = 1 << out.letters.size();
        for (int row = 0; row < rows; ++row) {
            Logic logic(text, out.letters, rows - 1 - row);
            const bool value = logic.both();
            if (logic.bad_ || logic.at_ != text.size()) { out.error = "That expression isn't finished."; return out; }
            out.values.push_back(value);
        }
        return out;
    }

private:
    Logic(const std::string &text, const std::string &letters, int row) : text_(text), letters_(letters), row_(row) {}
    bool take(const char *token) {
        const size_t size = std::char_traits<char>::length(token);
        if (text_.compare(at_, size, token)) return false;
        at_ += size;
        return true;
    }
    bool both() {
        bool left = implies();
        while (take("↔")) { const bool right = implies(); left = left == right; }
        return left;
    }
    bool implies() {
        const bool left = either();
        if (!take("→")) return left;
        const bool right = implies();
        return !left || right;
    }
    bool either() {
        bool left = join();
        for (;;) {
            if (take("∨")) { const bool right = join(); left = left || right; }
            else if (take("⊕")) { const bool right = join(); left = left != right; }
            else return left;
        }
    }
    bool join() {
        bool left = unit();
        while (take("∧")) { const bool right = unit(); left = left && right; }
        return left;
    }
    bool unit() {
        if (take("¬")) return !unit();
        if (take("(")) {
            const bool value = both();
            if (!take(")")) bad_ = true;
            return value;
        }
        const size_t index = at_ < text_.size() ? letters_.find(text_[at_]) : std::string::npos;
        if (index == std::string::npos) { bad_ = true; return false; }
        ++at_;
        return row_ >> (letters_.size() - 1 - index) & 1;
    }

    const std::string &text_, &letters_;
    int row_;
    size_t at_ = 0;
    bool bad_ = false;
};

}
