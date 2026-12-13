#include "GeometryCore.h"
#include "Kit.h"
#include <string.h>

namespace school {
namespace {

using namespace geometry;

enum class View : uint8_t { Topics, Tools, Form, Answer } view;
lv_obj_t *root;
Screen screen;
Keypad keypad;
Fields fields;
lv_obj_t *hint, *typing;
int topic, tool;
std::vector<std::string> typed;
std::string logic;
Drawing drawing;

constexpr int kDrawH = 132;

const char *const kLogicKeys[] = {"P", "Q", "R", "S", "\n", "¬", "∧", "∨", "→", "\n", "↔", "⊕", "(", ")", "\n",
                                  LV_SYMBOL_BACKSPACE, "Table", ""};
const char *const kLogicPrimary[] = {"Table", ""};

const Tool &current() { return topics()[topic].tools[tool]; }
bool truthTable() { return !current().solve; }
void title(const char *name) { if (games::host.setTitle) games::host.setTitle(name); }

void showTopics();
void showTools();
void showForm();
void showAnswer(const Result &result);
void showTruth(const Truth &truth);

lv_area_t place(lv_point_t origin, int x, int y, int w, int h) {
    return {lv_coord_t(origin.x + x), lv_coord_t(origin.y + y), lv_coord_t(origin.x + x + w - 1), lv_coord_t(origin.y + y + h - 1)};
}

struct Pen {
    lv_draw_ctx_t *ctx;
    lv_point_t origin;

    void line(double x1, double y1, double x2, double y2, uint32_t ink, int width = 2) const {
        lv_draw_line_dsc_t d;
        lv_draw_line_dsc_init(&d);
        d.color = lv_color_hex(ink);
        d.width = lv_coord_t(width);
        d.round_start = d.round_end = 1;
        const lv_point_t a{lv_coord_t(origin.x + std::lround(x1)), lv_coord_t(origin.y + std::lround(y1))};
        const lv_point_t b{lv_coord_t(origin.x + std::lround(x2)), lv_coord_t(origin.y + std::lround(y2))};
        lv_draw_line(ctx, &d, &a, &b);
    }
    void text(double x, double y, const std::string &value, uint32_t ink) const {
        if (value.empty()) return;
        lv_point_t size;
        lv_txt_get_size(&size, value.c_str(), &school_font_12, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        const int left = std::clamp(int(std::lround(x)) - size.x / 2, 2, std::max(2, kWidth - 2 - int(size.x)));
        const int top = std::clamp(int(std::lround(y)) - size.y / 2, 0, kDrawH - int(size.y));
        lv_draw_label_dsc_t d;
        lv_draw_label_dsc_init(&d);
        d.font = &school_font_12;
        d.color = lv_color_hex(ink);
        const auto area = place(origin, left, top, size.x + 2, size.y);
        lv_draw_label(ctx, &d, &area, value.c_str(), nullptr);
    }
    void dot(double x, double y, uint32_t ink) const {
        lv_draw_rect_dsc_t d;
        lv_draw_rect_dsc_init(&d);
        d.bg_color = lv_color_hex(ink);
        d.radius = LV_RADIUS_CIRCLE;
        const auto area = place(origin, int(std::lround(x)) - 3, int(std::lround(y)) - 3, 7, 7);
        lv_draw_rect(ctx, &d, &area);
    }
    void arc(int radius, double from, double to, uint32_t ink, int width) const {
        lv_draw_arc_dsc_t d;
        lv_draw_arc_dsc_init(&d);
        d.color = lv_color_hex(ink);
        d.width = lv_coord_t(width);
        const lv_point_t center{lv_coord_t(origin.x + kWidth / 2), lv_coord_t(origin.y + kDrawH / 2)};
        lv_draw_arc(ctx, &d, &center, uint16_t(radius), uint16_t(std::lround(from)), uint16_t(std::lround(to)));
    }
};

void drawShape(const Pen &pen) {
    const auto &c = ui::theme;
    double left = 1e300, right = -1e300, low = 1e300, high = -1e300;
    const auto cover = [&](const Point &p) {
        left = std::min(left, p.x); right = std::max(right, p.x);
        low = std::min(low, p.y); high = std::max(high, p.y);
    };
    for (const auto &p : drawing.shape) cover(p);
    for (const auto &p : drawing.image) cover(p);
    if (drawing.axes) cover({0, 0});
    const double padX = drawing.axes ? 24 : 46, padY = 18;
    const double scale = std::min((kWidth - 2 * padX) / std::max(right - left, 1e-9), (kDrawH - 2 * padY) / std::max(high - low, 1e-9));
    const double x0 = kWidth / 2.0 - (left + right) / 2 * scale, y0 = kDrawH / 2.0 + (low + high) / 2 * scale;
    const auto sx = [&](const Point &p) { return x0 + p.x * scale; };
    const auto sy = [&](const Point &p) { return y0 - p.y * scale; };
    if (drawing.axes) {
        pen.line(6, sy({0, 0}), kWidth - 7, sy({0, 0}), c.line, 1);
        pen.line(sx({0, 0}), 3, sx({0, 0}), kDrawH - 4, c.line, 1);
        pen.text(kWidth - 10, sy({0, 0}) - 9, "x", c.muted);
        pen.text(sx({0, 0}) + 9, 8, "y", c.muted);
    }
    const auto outline = [&](const std::vector<Point> &shape, uint32_t ink, const char *prime) {
        const size_t n = shape.size();
        double mx = 0, my = 0;
        for (const auto &p : shape) { mx += sx(p) / n; my += sy(p) / n; }
        for (size_t i = 0; i < n; ++i) {
            const Point &p = shape[i], &q = shape[(i + 1) % n];
            if (n > 2 || (n == 2 && !i)) pen.line(sx(p), sy(p), sx(q), sy(q), ink);
        }
        if (drawing.square >= 0 && size_t(drawing.square) < n && !*prime) {
            const Point &o = shape[drawing.square], &p = shape[(drawing.square + 1) % n], &q = shape[(drawing.square + n - 1) % n];
            const auto toward = [&](const Point &to) {
                const double dx = sx(to) - sx(o), dy = sy(to) - sy(o), size = std::max(std::hypot(dx, dy), 1e-9);
                return Point{dx / size * 9, dy / size * 9};
            };
            const Point u = toward(p), w = toward(q);
            if (std::min(std::hypot(sx(p) - sx(o), sy(p) - sy(o)), std::hypot(sx(q) - sx(o), sy(q) - sy(o))) > 12) {
                pen.line(sx(o) + u.x, sy(o) + u.y, sx(o) + u.x + w.x, sy(o) + u.y + w.y, c.muted, 1);
                pen.line(sx(o) + w.x, sy(o) + w.y, sx(o) + u.x + w.x, sy(o) + u.y + w.y, c.muted, 1);
            }
        }
        for (size_t i = 0; i < n; ++i) {
            const Point &p = shape[i], &q = shape[(i + 1) % n];
            if (drawing.axes || n < 3) pen.dot(sx(p), sy(p), ink);
            double dx = sx(p) - mx, dy = sy(p) - my;
            double size = std::hypot(dx, dy);
            if (size < 1) { dx = 0; dy = -1; size = 1; }
            if (i < drawing.corners.size() && !drawing.corners[i].empty())
                pen.text(sx(p) + dx / size * 13, sy(p) + dy / size * 11, drawing.corners[i] + prime, ink);
            if (*prime || i >= drawing.sides.size()) continue;
            lv_point_t box;
            lv_txt_get_size(&box, drawing.sides[i].c_str(), &school_font_12, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            const double ex = sx(q) - sx(p), ey = sy(q) - sy(p), edge = std::max(std::hypot(ex, ey), 1e-9);
            double nx = ey / edge, ny = -ex / edge;
            const double cx = (sx(p) + sx(q)) / 2, cy = (sy(p) + sy(q)) / 2;
            if ((cx - mx) * nx + (cy - my) * ny < 0) { nx = -nx; ny = -ny; }
            pen.text(cx + nx * (box.x / 2.0 + 5), cy + ny * 11, drawing.sides[i], c.ink);
        }
    };
    outline(drawing.shape, c.hi, "");
    outline(drawing.image, c.danger, "′");
    for (const auto &e : drawing.extra) {
        pen.line(sx(e.first), sy(e.first), sx(e.second), sy(e.second), c.danger);
        pen.text(sx(e.first) + 9, (sy(e.first) + sy(e.second)) / 2, drawing.label, c.danger);
    }
}

void drawCircle(const Pen &pen) {
    const auto &c = ui::theme;
    constexpr int radius = 54;
    const double x = kWidth / 2.0, y = kDrawH / 2.0;
    const auto spot = [&](double angle, double size) { return Point{x + size * cosine(angle), y - size * sine(angle)}; };
    pen.arc(radius, 0, 360, c.hi, 2);
    if (drawing.kind == Drawing::Kind::Parts) {
        const Point a = spot(150, radius), b = spot(60, radius), r = spot(-20, radius);
        pen.line(a.x, a.y, b.x, b.y, c.hi);
        pen.line(x, y, r.x, r.y, c.danger);
        pen.line(x - 100, y + radius, x + 100, y + radius, c.muted);
        pen.dot(x, y, c.ink);
        pen.text(x - 4, y - 24, "chord", c.hi);
        pen.text(x + 16, y + 18, "radius", c.danger);
        pen.text(x + 88, y + radius - 10, "tangent", c.muted);
        pen.arc(radius, 320, 350, c.ink, 4);
        pen.text(x + radius + 14, y - 26, "arc", c.ink);
        return;
    }
    const Point edge = spot(0, radius);
    pen.line(x, y, edge.x, edge.y, c.danger);
    if (drawing.sweep < 360) {
        const Point end = spot(drawing.sweep, radius);
        pen.line(x, y, end.x, end.y, c.danger);
        pen.arc(radius, std::max(0.0, 360 - drawing.sweep), 360, c.danger, 4);
        pen.arc(16, std::max(0.0, 360 - drawing.sweep), 360, c.muted, 1);
        const Point tag = spot(drawing.sweep / 2, radius + 26);
        pen.text(tag.x, tag.y, drawing.label, c.ink);
    } else pen.text(x + 27, y - 10, drawing.label, c.ink);
    pen.dot(x, y, c.ink);
}

void paint(lv_event_t *e) {
    lv_area_t area;
    lv_obj_get_coords(lv_event_get_target(e), &area);
    const Pen pen{lv_event_get_draw_ctx(e), {area.x1, area.y1}};
    if (drawing.kind == Drawing::Kind::Shape) drawShape(pen);
    else drawCircle(pen);
}

void say(const std::string &message, bool problem) {
    setText(hint, message);
    lv_obj_set_style_text_color(hint, color(problem ? Ink::Danger : Ink::Muted), 0);
}

void refresh(int index) {
    const bool on = index == fields.selected();
    fields.set(index, typed[index] + (on ? "|" : ""), on ? Ink::High : Ink::Normal);
}

void pick(int index) {
    for (int i = 0; i < int(typed.size()); ++i) refresh(i);
    (void)index;
}

void solve() {
    Values values(typed.size());
    for (size_t i = 0; i < typed.size(); ++i) {
        if (typed[i].empty()) continue;
        double value = 0;
        if (!MathReader::read(typed[i], value)) {
            fields.select(int(i));
            pick(int(i));
            say("Check this number.", true);
            return;
        }
        values[i] = value;
    }
    const Result result = current().solve(values);
    if (!result.error.empty()) { say(result.error, true); return; }
    showAnswer(result);
}

void press(const char *key) {
    if (truthTable()) {
        if (!strcmp(key, "Table")) {
            const Truth truth = Logic::table(logic);
            if (truth.error.empty()) showTruth(truth);
            else say(truth.error, true);
            return;
        }
        editText(logic, key, 60);
        setText(typing, logic + "|");
        return;
    }
    const int index = fields.selected();
    if (!strcmp(key, "Solve")) { solve(); return; }
    if (!strcmp(key, "Next")) {
        int next = index;
        do next = (next + 1) % fields.count(); while (current().fields[next].empty());
        fields.select(next);
        refresh(index);
        refresh(next);
        return;
    }
    if (editText(typed[index], key, 14)) refresh(index);
    say(current().hint, false);
}

void showTopics() {
    view = View::Topics;
    title("Geometry");
    std::vector<MenuItem> items;
    for (const auto &t : topics()) items.push_back({t.name, t.detail});
    menu(screen.open(root, true), 8, items, [](int index) { topic = index; showTools(); });
}

void showTools() {
    view = View::Tools;
    title(topics()[topic].name);
    std::vector<MenuItem> items;
    for (const auto &t : topics()[topic].tools) items.push_back({t.name, ""});
    menu(screen.open(root, true), 8, items, [](int index) {
        tool = index;
        typed.assign(current().fields.size(), "");
        logic.clear();
        if (current().solve && typed.empty()) showAnswer(current().solve({}));
        else showForm();
    });
}

void showForm() {
    view = View::Form;
    title(current().name);
    lv_obj_t *page = screen.open(root);
    hint = text(page, 8, 4, kWidth - 16, current().hint, &school_font_12, Ink::Muted);
    if (truthTable()) {
        lv_obj_t *box = panel(page, 8, 38, kWidth - 16, 96, ui::theme.panel, 8);
        typing = text(box, 10, 10, kWidth - 36, (logic + "|").c_str(), &school_font_20, Ink::High);
        keypad.open(page, kLogicKeys, press, kLogicPrimary);
        return;
    }
    fields.open(page, 36, kHeight - kKeypadHeight - 38, current().fields, current().columns, pick);
    for (int i = 0; i < int(typed.size()); ++i) refresh(i);
    keypad.open(page, kNumberKeys, press, kNumberPrimary);
}

void again(lv_obj_t *page, int y) {
    button(page, 8, y, kWidth - 16, 36, current().fields.empty() && !truthTable() ? "Back to circles" : "Change the numbers",
           [](lv_event_t *) { if (current().fields.empty() && !truthTable()) showTools(); else showForm(); }, nullptr, true);
    panel(page, 0, y + 40, 1, 4, ui::theme.body);
}

void showAnswer(const Result &result) {
    view = View::Answer;
    title(current().name);
    drawing = result.drawing;
    lv_obj_t *page = screen.open(root, true);
    int y = 6;
    if (drawing.kind != Drawing::Kind::None) {
        lv_obj_t *canvas = panel(page, 0, y, kWidth, kDrawH, ui::theme.body);
        lv_obj_add_event_cb(canvas, paint, LV_EVENT_DRAW_MAIN_END, nullptr);
        y += kDrawH + 4;
    }
    std::string labels;
    for (const Line &line : result.lines) {
        lv_point_t size;
        lv_txt_get_size(&size, line.value.c_str(), &school_font_16, 0, 0, kWidth - 36, LV_TEXT_FLAG_NONE);
        const int h = 25 + size.y;
        lv_obj_t *card = panel(page, 8, y, kWidth - 16, h, ui::theme.panel, 8);
        text(card, 10, 4, kWidth - 36, line.label.c_str(), &school_font_12, Ink::Muted);
        text(card, 10, 20, kWidth - 36, line.value.c_str(), &school_font_16, Ink::Normal);
        y += h + 4;
    }
    again(page, y + 2);
}

void showTruth(const Truth &truth) {
    view = View::Answer;
    title("Truth table");
    lv_obj_t *page = screen.open(root, true);
    lv_point_t size;
    lv_txt_get_size(&size, logic.c_str(), &school_font_16, 0, 0, kWidth - 24, LV_TEXT_FLAG_NONE);
    text(page, 12, 8, kWidth - 24, logic.c_str(), &school_font_16, Ink::High, LV_TEXT_ALIGN_CENTER);
    int y = 14 + size.y;
    const int letters = int(truth.letters.size()), width = (kWidth - 16) / (letters + 1), rows = int(truth.values.size());
    panel(page, 8, y, kWidth - 16, 24, ui::theme.panelHi, 8);
    for (int column = 0; column <= letters; ++column) {
        const bool last = column == letters;
        const std::string name = last ? "Value" : std::string(1, truth.letters[column]);
        text(page, 8 + column * width, y + 4, width, name.c_str(), &school_font_14, last ? Ink::High : Ink::Normal, LV_TEXT_ALIGN_CENTER);
        std::string marks;
        for (int row = 0; row < rows; ++row) {
            if (row) marks += "\n";
            marks += (last ? bool(truth.values[row]) : bool((rows - 1 - row) >> (letters - 1 - column) & 1)) ? "T" : "F";
        }
        lv_obj_t *cells = text(page, 8 + column * width, y + 30, width, marks.c_str(), &school_font_14, last ? Ink::High : Ink::Normal, LV_TEXT_ALIGN_CENTER);
        lv_obj_set_style_text_line_space(cells, 6, 0);
    }
    y += 30 + rows * (school_font_14.line_height + 6) + 4;
    button(page, 8, y, kWidth - 16, 36, "Change it", [](lv_event_t *) { showForm(); }, nullptr, true);
    panel(page, 0, y + 40, 1, 4, ui::theme.body);
}

void open(lv_obj_t *parent) {
    root = parent;
    screen.forget();
    showTopics();
}

void close() {
    screen.forget();
    keypad.forget();
    fields = {};
    root = hint = typing = nullptr;
    typed = {};
    logic = {};
    drawing = {};
}

bool back() {
    if (view == View::Topics) return false;
    if (view == View::Tools) showTopics();
    else if (view == View::Form || (current().fields.empty() && !truthTable())) showTools();
    else showForm();
    return true;
}

}
}

namespace games {

extern const App kGeometryApp = {"geometry", "Geometry", "Solve and draw", school::open, school::close, true, school::back};

}
