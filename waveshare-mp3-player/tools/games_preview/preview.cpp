#include <lvgl.h>
#include "Theme.h"
#include "games/GameApi.h"
#include "games/DotsCore.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace games {
Host host{};
extern const App kChessApp, kDotsApp, kFourApp, kTicTacApp, kPongApp;
}

ui::Theme ui::theme;

namespace {

constexpr int width = 240, height = 320, header = 26;
std::array<uint8_t, width * height * 3> frame;
lv_color_t drawPixels[width * 24];
lv_point_t touch, pads[2];
bool pressed;
size_t padCount;
uint32_t now;
unsigned refreshed;
std::string output;
lv_obj_t *title;

void require(bool condition, const char *message) {
    if (!condition) {
        fprintf(stderr, "FAIL %s\n", message);
        exit(1);
    }
}

void verifyPixel(int x, int y, uint32_t hex, const char *message) {
    const uint32_t c = lv_color_to32(lv_color_hex(hex));
    const auto *px = frame.data() + 3 * (y * width + x);
    require(px[0] == ((c >> 16) & 255) && px[1] == ((c >> 8) & 255) && px[2] == (c & 255), message);
}

void flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *pixels) {
    refreshed += lv_area_get_size(area);
    for (int y = area->y1; y <= area->y2; ++y)
        for (int x = area->x1; x <= area->x2; ++x) {
            const uint32_t color = lv_color_to32(*pixels++);
            auto *out = frame.data() + 3 * (y * width + x);
            out[0] = uint8_t(color >> 16);
            out[1] = uint8_t(color >> 8);
            out[2] = uint8_t(color);
        }
    lv_disp_flush_ready(driver);
}

void readPointer(lv_indev_drv_t *, lv_indev_data_t *data) {
    data->point = touch;
    data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

size_t readPads(lv_point_t *points, size_t capacity) {
    const size_t count = std::min(capacity, padCount);
    std::copy_n(pads, count, points);
    return count;
}

void advance(int ms = 20) {
    now += ms;
    lv_timer_handler();
    lv_refr_now(nullptr);
}

void click(int x, int y) {
    touch = {x, y + header};
    pressed = true;
    advance();
    pressed = false;
    advance();
}

void start(bool top = false) {
    click(120, top ? 69 : 223);
}

bool modal() {
    const uint32_t color = lv_color_to32(lv_color_hex(ui::theme.accentDown));
    const auto *p = frame.data() + (width * (214 + header) + 75) * 3;
    return p[0] == ((color >> 16) & 255) && p[1] == ((color >> 8) & 255) && p[2] == (color & 255);
}

void shot(const games::App &app, const char *state) {
    lv_refr_now(nullptr);
    const auto incremental = frame;
    lv_obj_invalidate(lv_scr_act());
    lv_refr_now(nullptr);
    if (incremental != frame) {
        fprintf(stderr, "FAIL inconsistent dirty redraw in %s %s\n", app.id, state);
        exit(1);
    }
    const std::string path = output + "/" + app.id + "-" + state + ".rgb";
    FILE *f = fopen(path.c_str(), "wb");
    require(f && fwrite(frame.data(), 1, frame.size(), f) == frame.size(), "write preview frame");
    fclose(f);
}

void chessMove(const char *move) {
    for (int i : {0, 2}) click(22 + (move[i] - 'a') * 28, 49 + ('8' - move[i + 1]) * 28);
}

void chess(const games::App &app) {
    start();
    require(!modal(), "Chess started");
    chessMove("f2f3");
    refreshed = 0;
    chessMove("e7e5");
    require(refreshed < width * height, "Chess invalidates a partial screen for a move");
    click(190, 217);
    verifyPixel(190, 189 + header, ui::theme.ink, "Chess highlights a legal destination");
    shot(app, "mid");
    click(190, 161);
    chessMove("d8h4");
    require(modal(), "Chess checkmate shown");
    shot(app, "result");
    click(120, 260);
    require(!modal(), "Chess result undo restores the board");
    chessMove("d8h4");
    require(modal(), "Chess can replay the undone mating move");

    start(true);
    for (const char *move : {"a2a4", "h7h5", "a4a5", "h5h4", "a5a6", "h4h3", "a6b7", "h3g2", "b7a8"})
        chessMove(move);
    verifyPixel(27, 157 + header, ui::theme.panelHi, "White promotion choices have opened");
    click(193, 158);
    chessMove("g2h1");
    verifyPixel(29, 138 + header, ui::theme.panelHi, "Black promotion choices face the top player");
    click(193, 136);
    require(!modal(), "Both sides can choose a promotion");
}

void dots(const games::App &app) {
    start(true);
    require(!modal(), "Dots started from top");
    for (int i = 0; i < games::dots::kEdges; ++i) {
        if (i < games::dots::kSideEdges)
            click(40 + (i % 5) * 40, 47 + (i / 5) * 40);
        else {
            const int edge = i - games::dots::kSideEdges;
            click(20 + (edge % 6) * 40, 67 + (edge / 6) * 40);
        }
        if (i == 40) shot(app, "mid");
    }
    require(modal(), "Dots result after all 60 edges");
    shot(app, "result");
}

void four(const games::App &app) {
    start();
    require(!modal(), "Four started");
    int count = 0;
    for (int col : {0, 1, 0, 1, 0, 2, 0}) {
        click(24 + col * 32, count % 2 ? 65 : 229);
        if (++count == 5) shot(app, "mid");
    }
    require(modal(), "Four vertical win");
    shot(app, "result");
}

void tictac(const games::App &app) {
    start();
    require(!modal(), "Tic-tac-toe started");
    int count = 0;
    for (int index : {0, 4, 1, 5, 2}) {
        click(50 + index % 3 * 70, 77 + index / 3 * 70);
        if (++count == 4) shot(app, "mid");
    }
    require(modal(), "Tic-tac-toe row win");
    shot(app, "result");
}

void pong(const games::App &app) {
    require(std::strcmp(app.name, "Ping Pong") == 0, "Ping Pong title");
    start();
    require(!modal(), "Ping Pong started");
    constexpr int top = 47, bottom = 246;
    auto paddles = [](int bottomX, int topX) {
        verifyPixel(bottomX, 212 + header, ui::theme.hi, "player 1 paddle");
        verifyPixel(topX, 80 + header, ui::theme.danger, "player 2 paddle");
        verifyPixel(bottomX, 278 + header, ui::theme.hi, "player 1 thumb follows paddle");
        verifyPixel(topX, 15 + header, ui::theme.danger, "player 2 thumb follows paddle");
    };
    padCount = 1;
    pads[0] = {55, 210 + header};
    advance();
    pads[0] = {58, bottom + header};
    advance();
    paddles(120, 120);
    padCount = 0;
    advance();

    refreshed = 0;
    padCount = 2;
    pads[0] = {59, bottom + header};
    pads[1] = {182, top + header};
    advance();
    paddles(59, 182);
    require(refreshed < width * height / 4, "Ping Pong redraws only small areas when both sliders move");
    pads[0] = {145, 64 + header};
    pads[1] = {71, 215 + header};
    advance();
    paddles(71, 145);
    pads[0] = {38, 2 + header};
    pads[1] = {201, 292 + header};
    advance();
    paddles(201, 38);
    verifyPixel(225, 212 + header, ui::theme.hi, "player 1 reaches right wall");
    verifyPixel(14, 80 + header, ui::theme.danger, "player 2 reaches left wall");
    pads[0].x = 201;
    pads[1].x = 38;
    advance();
    paddles(38, 201);
    verifyPixel(14, 212 + header, ui::theme.hi, "player 1 reaches left wall");
    verifyPixel(225, 80 + header, ui::theme.danger, "player 2 reaches right wall");
    pads[1].x = 77;
    pads[0].x = 169;
    advance();
    paddles(77, 169);
    for (int i = 0; i < 88; ++i) advance(15);
    shot(app, "mid");

    pads[0].x = pads[1].x = 38;
    for (int i = 0; i < 2400 && !modal(); ++i) advance(15);
    padCount = 0;
    require(modal(), "Ping Pong played to seven");
    shot(app, "result");
}

lv_obj_t *createParent(const games::App &app) {
    lv_label_set_text(title, app.name);
    auto *parent = lv_obj_create(lv_scr_act());
    lv_obj_remove_style_all(parent);
    lv_obj_set_pos(parent, 0, header);
    lv_obj_set_size(parent, games::kWidth, games::kHeight);
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);
    app.open(parent);
    advance();
    return parent;
}

void close(const games::App &app, lv_obj_t *parent) {
    app.close();
    lv_obj_del(parent);
    advance();
}

size_t heap() {
    lv_mem_monitor_t m;
    lv_mem_monitor(&m);
    require(lv_mem_test() == LV_RES_OK, "LVGL heap integrity");
    return m.total_size - m.free_size;
}

}

extern "C" uint32_t millis() { return now; }

int main(int argc, char **argv) {
    require(argc == 2, "provide an output directory");
    output = argv[1];
    lv_init();
    static lv_disp_draw_buf_t buffer;
    lv_disp_draw_buf_init(&buffer, drawPixels, nullptr, width * 24);
    static lv_disp_drv_t display;
    lv_disp_drv_init(&display);
    display.hor_res = width;
    display.ver_res = height;
    display.draw_buf = &buffer;
    display.flush_cb = flush;
    lv_disp_t *disp = lv_disp_drv_register(&display);
    lv_disp_set_theme(disp, lv_theme_default_init(disp, lv_color_hex(ui::theme.accent),
                                                lv_color_hex(ui::theme.hi), true, &lv_font_montserrat_14));
    static lv_indev_drv_t pointer;
    lv_indev_drv_init(&pointer);
    pointer.type = LV_INDEV_TYPE_POINTER;
    pointer.read_cb = readPointer;
    lv_indev_drv_register(&pointer);

    auto *screen = lv_scr_act();
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_hex(ui::theme.panel), 0);
    title = lv_label_create(screen);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 4);
    lv_obj_set_style_text_color(title, lv_color_hex(ui::theme.ink), 0);
    auto *back = lv_label_create(screen);
    lv_obj_set_pos(back, 9, 4);
    lv_label_set_text(back, LV_SYMBOL_LEFT);
    lv_obj_set_style_text_color(back, lv_color_hex(ui::theme.hi), 0);

    games::host.touchPoints = readPads;
    const games::App *const apps[]{&games::kChessApp, &games::kDotsApp, &games::kFourApp,
                                  &games::kTicTacApp, &games::kPongApp};
    void (*const exercise[])(const games::App &) = {chess, dots, four, tictac, pong};
    for (size_t i = 0; i < std::size(apps); ++i) {
        const auto &app = *apps[i];
        auto *parent = createParent(app);
        require(modal(), "initial New game screen");
        shot(app, "start");
        exercise[i](app);
        close(app, parent);
    }
    unsigned maxHeapDelta = 0;
    for (const auto *app : apps) {
        close(*app, createParent(*app));
        const size_t before = heap();
        for (int i = 0; i < 50; ++i) {
            auto *parent = createParent(*app);
            if (i % 2 == 0) start(i % 4 == 0);
            const auto used = heap() - before;
            maxHeapDelta = std::max(maxHeapDelta, unsigned(used));
            close(*app, parent);
            require(heap() == before, "open/close LVGL heap delta");
        }
        printf("%s: full game, dirty redraw match, 50 opens/closes, 0 B retained\n", app->id);
    }
    games::host = {};
    auto *parent = createParent(games::kPongApp);
    start();
    require(modal(), "Ping Pong handles unavailable touch host");
    close(games::kPongApp, parent);
    printf("Peak sampled playing LVGL heap delta: %u bytes (%zu-bit host)\n", maxHeapDelta, sizeof(void *) * 8);
}

