#include "WorkView.h"
#include <algorithm>

namespace school {
namespace {

int textWidth(const std::string &s, const lv_font_t *font) {
    if (s.empty()) return 0;
    lv_point_t sz{};
    lv_txt_get_size(&sz, s.c_str(), font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return sz.x;
}

struct TermBox {
    std::string number;
    std::string unit;
    bool cancel = false;
    bool highlight = false;
    bool stacked = false;
    const lv_font_t *font = &school_font_14;
    int numW = 0, spaceW = 0, unitW = 0, w = 0, h = 0;
};

TermBox makeTerm(const WorkTerm &t, const lv_font_t *baseFont, int maxW, bool highlight, bool allowShrink) {
    TermBox out;
    out.number = t.number;
    out.unit = t.unit;
    out.cancel = t.cancel;
    out.highlight = highlight;
    const lv_font_t *fonts[3] = {baseFont, &school_font_14, &school_font_12};
    const int count = allowShrink ? 3 : 1;
    for (int i = 0; i < count; ++i) {
        const lv_font_t *f = fonts[i];
        if (i == 1 && baseFont != &school_font_16) continue;
        out.font = f;
        out.numW = textWidth(out.number, f);
        out.spaceW = (!out.number.empty() && !out.unit.empty()) ? textWidth(" ", f) : 0;
        out.unitW = textWidth(out.unit, f);
        out.w = out.numW + out.spaceW + out.unitW;
        out.h = f->line_height;
        out.stacked = false;
        if (out.w <= maxW) return out;
    }
    if (allowShrink && !out.number.empty() && !out.unit.empty()) {
        out.stacked = true;
        out.w = std::max(out.numW, out.unitW);
        out.h = out.font->line_height * 2 + 1;
    }
    return out;
}

struct Node {
    enum class Kind { Given, Factor, Answer } kind;
    const char *op = "";
    int opX = 0, bodyX = 0, bodyW = 0, totalW = 0;
    TermBox top, bottom;
};

struct Line {
    std::vector<Node> nodes;
    int y = 0, h = 0, barRelY = 0;
    bool hasFraction = false;
};

struct WorkLayout {
    const lv_font_t *opFont = &school_font_14;
    std::vector<Line> lines;
    int width = 0, height = 0;
    lv_color_t ink, muted, hi, danger;
};

Node makeGivenNode(const WorkTerm &t, const lv_font_t *font, int maxW, bool allowShrink) {
    Node n{};
    n.kind = Node::Kind::Given;
    n.top = makeTerm(t, font, maxW, false, allowShrink);
    n.bodyW = n.top.w;
    n.totalW = n.bodyW;
    return n;
}

Node makeFactorNode(const WorkFactor &f, const lv_font_t *font, int maxW, bool lineStart, bool allowShrink) {
    Node n{};
    n.kind = Node::Kind::Factor;
    n.op = "×";
    const int opW = textWidth("×", font);
    const int before = lineStart ? 0 : 4;
    const int after = 4;
    const int prefix = before + opW + after;
    const int avail = std::max(24, maxW - prefix - 6);
    n.top = makeTerm(f.top, font, avail, false, allowShrink);
    n.bottom = makeTerm(f.bottom, font, avail, false, allowShrink);
    n.opX = before;
    n.bodyX = prefix;
    n.bodyW = std::max(n.top.w, n.bottom.w) + 6;
    n.totalW = prefix + n.bodyW;
    return n;
}

Node makeAnswerNode(const WorkTerm &t, const lv_font_t *font, int maxW, bool lineStart, bool allowShrink) {
    Node n{};
    n.kind = Node::Kind::Answer;
    n.op = "=";
    const int opW = textWidth("=", font);
    const int before = lineStart ? 0 : 4;
    const int after = 4;
    const int prefix = before + opW + after;
    const int avail = std::max(24, maxW - prefix);
    n.top = makeTerm(t, font, avail, true, allowShrink);
    n.opX = before;
    n.bodyX = prefix;
    n.bodyW = n.top.w;
    n.totalW = prefix + n.bodyW;
    return n;
}

bool trySingleLine(const WorkSpec &spec, const lv_font_t *font, int width, WorkLayout &out) {
    Line line;
    int x = 0;
    Node g = makeGivenNode(spec.given, font, width, false);
    if (g.totalW > width) return false;
    g.opX += x;
    g.bodyX += x;
    x += g.totalW;
    line.nodes.push_back(std::move(g));
    for (const auto &f : spec.factors) {
        Node fn = makeFactorNode(f, font, width, false, false);
        if (x + fn.totalW > width) return false;
        fn.opX += x;
        fn.bodyX += x;
        x += fn.totalW;
        line.nodes.push_back(std::move(fn));
    }
    if (!spec.answer.number.empty() || !spec.answer.unit.empty()) {
        Node an = makeAnswerNode(spec.answer, font, width, false, false);
        if (x + an.totalW > width) return false;
        an.opX += x;
        an.bodyX += x;
        x += an.totalW;
        line.nodes.push_back(std::move(an));
    }
    out.opFont = font;
    out.lines.clear();
    out.lines.push_back(std::move(line));
    return true;
}

void buildWrapped(const WorkSpec &spec, const lv_font_t *font, int width, WorkLayout &out, bool &shrank) {
    shrank = false;
    out.opFont = font;
    out.lines.clear();
    Line cur;
    int x = 0;
    auto pushNode = [&](Node &&n) {
        if (n.top.font != font || n.top.stacked || (n.kind == Node::Kind::Factor && (n.bottom.font != font || n.bottom.stacked)))
            shrank = true;
        n.opX += x;
        n.bodyX += x;
        x += n.totalW;
        cur.nodes.push_back(std::move(n));
    };
    pushNode(makeGivenNode(spec.given, font, width, true));
    for (const auto &f : spec.factors) {
        Node inlineNode = makeFactorNode(f, font, width, false, true);
        if (x + inlineNode.totalW <= width && inlineNode.top.font == font && inlineNode.bottom.font == font &&
            !inlineNode.top.stacked && !inlineNode.bottom.stacked) {
            pushNode(std::move(inlineNode));
        } else {
            out.lines.push_back(std::move(cur));
            cur = {};
            x = 0;
            pushNode(makeFactorNode(f, font, width, true, true));
        }
    }
    out.lines.push_back(std::move(cur));
    if (!spec.answer.number.empty() || !spec.answer.unit.empty()) {
        Line last;
        Node an = makeAnswerNode(spec.answer, font, width, true, true);
        if (an.top.font != font || an.top.stacked) shrank = true;
        last.nodes.push_back(std::move(an));
        out.lines.push_back(std::move(last));
    }
}

void finalizeGeometry(WorkLayout &layout) {
    int y = 2;
    for (size_t i = 0; i < layout.lines.size(); ++i) {
        auto &line = layout.lines[i];
        line.y = y;
        line.hasFraction = false;
        int maxTopH = 0, maxBotH = 0, maxPlainH = 0;
        for (const auto &n : line.nodes) {
            if (n.kind == Node::Kind::Factor) {
                line.hasFraction = true;
                maxTopH = std::max(maxTopH, n.top.h);
                maxBotH = std::max(maxBotH, n.bottom.h);
            } else {
                maxPlainH = std::max(maxPlainH, n.top.h);
            }
        }
        if (line.hasFraction) {
            const int halfPlain = std::max(maxPlainH, int(layout.opFont->line_height)) / 2;
            line.barRelY = std::max(maxTopH + 3, halfPlain);
            line.h = line.barRelY + std::max(4 + maxBotH, halfPlain);
        } else {
            line.h = std::max(maxPlainH, int(layout.opFont->line_height));
            line.barRelY = line.h / 2;
        }
        y += line.h;
        if (i + 1 < layout.lines.size()) y += 8;
    }
    layout.height = y + 2;
}

void drawTextAt(lv_draw_ctx_t *ctx, int x, int y, int w, int h, const std::string &s, const lv_font_t *font, lv_color_t c) {
    if (s.empty()) return;
    lv_draw_label_dsc_t dsc;
    lv_draw_label_dsc_init(&dsc);
    dsc.font = font;
    dsc.color = c;
    lv_area_t a{lv_coord_t(x), lv_coord_t(y), lv_coord_t(x + w + 2), lv_coord_t(y + h + 2)};
    lv_draw_label(ctx, &dsc, &a, s.c_str(), nullptr);
}

void drawStrike(lv_draw_ctx_t *ctx, int x, int y, int w, lv_color_t c) {
    if (w <= 0) return;
    lv_draw_line_dsc_t dsc;
    lv_draw_line_dsc_init(&dsc);
    dsc.color = c;
    dsc.width = 2;
    lv_point_t p1{lv_coord_t(x - 1), lv_coord_t(y)};
    lv_point_t p2{lv_coord_t(x + w + 1), lv_coord_t(y)};
    lv_draw_line(ctx, &dsc, &p1, &p2);
}

void drawTerm(lv_draw_ctx_t *ctx, const WorkLayout &layout, const TermBox &t, int cx, int y) {
    const lv_color_t numCol = t.highlight ? layout.hi : layout.ink;
    const lv_color_t unitCol = t.cancel ? layout.muted : (t.highlight ? layout.hi : layout.ink);
    if (t.stacked) {
        const int nx = cx + (t.w - t.numW) / 2;
        const int ux = cx + (t.w - t.unitW) / 2;
        drawTextAt(ctx, nx, y, t.numW, t.font->line_height, t.number, t.font, numCol);
        const int uy = y + t.font->line_height + 1;
        drawTextAt(ctx, ux, uy, t.unitW, t.font->line_height, t.unit, t.font, unitCol);
        if (t.cancel) drawStrike(ctx, ux, uy + t.font->line_height / 2, t.unitW, layout.danger);
        return;
    }
    drawTextAt(ctx, cx, y, t.numW, t.h, t.number, t.font, numCol);
    if (!t.unit.empty()) {
        const int ux = cx + t.numW + t.spaceW;
        drawTextAt(ctx, ux, y, t.unitW, t.h, t.unit, t.font, unitCol);
        if (t.cancel) drawStrike(ctx, ux, y + t.h / 2, t.unitW, layout.danger);
    }
}

void onDraw(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    auto *layout = static_cast<WorkLayout *>(lv_event_get_user_data(e));
    if (!layout) return;
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    const int ox = obj->coords.x1;
    const int oy = obj->coords.y1;
    for (const auto &line : layout->lines) {
        const int ly = oy + line.y;
        const int barY = ly + line.barRelY;
        for (const auto &n : line.nodes) {
            if (n.op[0]) {
                const int ow = textWidth(n.op, layout->opFont);
                const int opY = barY - layout->opFont->line_height / 2;
                drawTextAt(ctx, ox + n.opX, opY, ow, layout->opFont->line_height, n.op, layout->opFont, layout->hi);
            }
            if (n.kind == Node::Kind::Factor) {
                const int tx = ox + n.bodyX + (n.bodyW - n.top.w) / 2;
                const int ty = barY - 3 - n.top.h;
                drawTerm(ctx, *layout, n.top, tx, ty);
                lv_draw_line_dsc_t bar;
                lv_draw_line_dsc_init(&bar);
                bar.color = layout->hi;
                bar.width = 1;
                lv_point_t p1{lv_coord_t(ox + n.bodyX), lv_coord_t(barY)};
                lv_point_t p2{lv_coord_t(ox + n.bodyX + n.bodyW), lv_coord_t(barY)};
                lv_draw_line(ctx, &bar, &p1, &p2);
                const int bx = ox + n.bodyX + (n.bodyW - n.bottom.w) / 2;
                const int by = barY + 4;
                drawTerm(ctx, *layout, n.bottom, bx, by);
            } else {
                const int ty = barY - n.top.h / 2;
                drawTerm(ctx, *layout, n.top, ox + n.bodyX, ty);
            }
        }
    }
}

void onDelete(lv_event_t *e) {
    delete static_cast<WorkLayout *>(lv_event_get_user_data(e));
}

}

lv_obj_t *workView(lv_obj_t *parent, int x, int y, int width, const WorkSpec &spec) {
    auto *layout = new WorkLayout();
    layout->width = width;
    layout->ink = color(Ink::Normal);
    layout->muted = color(Ink::Muted);
    layout->hi = color(Ink::High);
    layout->danger = color(Ink::Danger);

    if (!trySingleLine(spec, &school_font_16, width, *layout) &&
        !trySingleLine(spec, &school_font_14, width, *layout)) {
        WorkLayout lay16, lay14;
        bool shrunk16 = false, shrunk14 = false;
        buildWrapped(spec, &school_font_16, width, lay16, shrunk16);
        buildWrapped(spec, &school_font_14, width, lay14, shrunk14);
        if (!shrunk16 && lay16.lines.size() <= lay14.lines.size()) {
            layout->opFont = lay16.opFont;
            layout->lines = std::move(lay16.lines);
        } else {
            layout->opFont = lay14.opFont;
            layout->lines = std::move(lay14.lines);
        }
    }
    finalizeGeometry(*layout);

    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, width, layout->height);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj, onDraw, LV_EVENT_DRAW_MAIN, layout);
    lv_obj_add_event_cb(obj, onDelete, LV_EVENT_DELETE, layout);
    lv_obj_update_layout(obj);
    return obj;
}

}
