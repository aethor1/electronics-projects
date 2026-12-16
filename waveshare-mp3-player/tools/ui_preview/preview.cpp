// Renders the firmware's real UI code (src/PlayerUi.cpp) with LVGL on a PC and dumps each
// screen as raw RGB888 (tools/ui_preview/run.py turns them into PNGs). SD, audio and
// Wi-Fi are replaced by the sample data below; no hardware code is involved.
#include <lvgl.h>
#include <stdio.h>
#include <string>
#include <vector>
#include "PlayerConfig.h"
#include "SearchCore.h"
#include "TouchCore.h"
#include "PlayerUi.h"
#include "WifiUpload.h"

static uint32_t clockMs;
extern "C" uint32_t millis(void) { return clockMs; }

static uint8_t frame[240 * 320 * 3];
static lv_color_t drawPixels[240 * 320];
static void flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *pixels) {
    for (int y = area->y1; y <= area->y2; ++y)
        for (int x = area->x1; x <= area->x2; ++x) {
            const uint32_t c = lv_color_to32(*pixels++);  // handles LV_COLOR_16_SWAP
            uint8_t *out = frame + (y * 240 + x) * 3;
            out[0] = (c >> 16) & 0xFF; out[1] = (c >> 8) & 0xFF; out[2] = c & 0xFF;
        }
    lv_disp_flush_ready(driver);
}
static std::string outDir;
static void shot(const char *name) {
    lv_obj_invalidate(lv_scr_act());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(nullptr);
    const std::string path = outDir + "/" + name + ".rgb";
    FILE *f = fopen(path.c_str(), "wb");
    if (!f || fwrite(frame, 1, sizeof(frame), f) != sizeof(frame)) { perror(path.c_str()); exit(1); }
    fclose(f);
    printf("shot %s\n", name);
}
static bool fingerSeen, smooth = true;
static lv_point_t finger;
static int opened;
static void readTouch(lv_indev_drv_t *, lv_indev_data_t *data) {
    static player::TouchFilter filter(player::kTouchHoldMs);
    static player::TouchSample sample;
    uint16_t x = finger.x, y = finger.y;
    filter.update(&x, &y, fingerSeen, clockMs, sample);
    const bool pressed = smooth ? filter.down() : fingerSeen;
    data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    data->point = finger;
}
static void run(uint32_t ms, bool touching, int dropEvery = 0) {
    for (uint32_t t = 0; t < ms; t += 5) {
        clockMs += 5;
        fingerSeen = touching && (!dropEvery || (clockMs / 15) % dropEvery);
        lv_timer_handler();
    }
}
static void tap(int x, int y) {
    finger.x = x; finger.y = y;
    run(80, true); run(200, false);
}
static void drag(int x, int from, int to, int dropEvery) {
    finger.x = x; finger.y = from;
    run(120, true, dropEvery);
    for (int i = 0; i <= 20; ++i) { finger.y = from + (to - from) * i / 20; run(15, true, dropEvery); }
    run(1500, false);
}
static void swipe(int from, int to, int y, int drift = 0, int steps = 10) {
    finger.x = from; finger.y = y;
    run(15, true);
    for (int i = 0; i <= steps; ++i) { finger.x = from + (to - from) * i / steps; finger.y = y + drift * i / steps; run(15, true); }
    run(500, false);
}
static lv_obj_t *scrolled(lv_obj_t *parent) {
    if (lv_obj_get_scroll_y(parent) > 0) return parent;
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(parent); ++i)
        if (lv_obj_t *found = scrolled(lv_obj_get_child(parent, i))) return found;
    return nullptr;
}
static lv_obj_t *verticalList(lv_obj_t *parent) {
    if (lv_obj_has_flag(parent, LV_OBJ_FLAG_SCROLLABLE) && lv_obj_get_scroll_dir(parent) == LV_DIR_VER &&
        !lv_obj_has_flag(parent, LV_OBJ_FLAG_HIDDEN) && lv_obj_get_y(parent) == 40)
        return parent;
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(parent); ++i) {
        lv_obj_t *child = lv_obj_get_child(parent, i);
        if (lv_obj_has_flag(child, LV_OBJ_FLAG_HIDDEN)) continue;
        if (lv_obj_t *found = verticalList(child)) return found;
    }
    return nullptr;
}
static void expect(bool ok, const char *what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) exit(1);
}
static size_t heapUsed() {
    lv_mem_monitor_t m;
    lv_mem_monitor(&m);
    return m.total_size - m.free_size;
}

int main(int argc, char **argv) {
    outDir = argc > 1 ? argv[1] : ".";
    lv_init();
    static lv_disp_draw_buf_t buffer;
    lv_disp_draw_buf_init(&buffer, drawPixels, nullptr, 240 * 320);
    static lv_disp_drv_t display;
    lv_disp_drv_init(&display);
    display.hor_res = 240; display.ver_res = 320; display.draw_buf = &buffer; display.flush_cb = flush;
    lv_disp_t *disp = lv_disp_drv_register(&display);
    static lv_indev_drv_t input;
    lv_indev_drv_init(&input);
    input.type = LV_INDEV_TYPE_POINTER; input.read_cb = readTouch; input.scroll_limit = player::kScrollStartPx;
    input.gesture_limit = player::kSwipePx; input.gesture_min_velocity = 0;
    lv_indev_drv_register(&input);
    lv_disp_set_theme(disp, lv_theme_default_init(disp, lv_color_hex(0x7C2DF2), lv_color_hex(0xC9A6FF), true, &lv_font_montserrat_14));

    ui::Actions actions{};
    static int prevs = 0, plays = 0, nexts = 0, shuffles = 0;
    actions.previous = [] { ++prevs; };
    actions.playPause = [] { ++plays; };
    actions.next = [] { ++nexts; };
    actions.shuffle = [] { ++shuffles; };
    static const char *const songs[][2] = {{"505", "Arctic Monkeys"}, {"Chest Pain (I Love)", "Malcolm Todd"},
        {"Good Job Malcolm", "Malcolm Todd"}, {"No Scrubs", "TLC"}, {"The Less I Know The Better", "Tame Impala"},
        {"A very long song title that will not fit on one line", "Some Artist"}};
    static bool fakeSearching;
    static std::string fakeQuery;
    static std::vector<uint16_t> fakeHits;
    static int lastOpened = -1;
    static auto applyFakeLibrary = [](bool toTop) {
        ui::LibraryView v;
        v.menus = false;
        v.playlists = true;
        v.queue = true;
        v.searching = fakeSearching;
        v.searchable = true;
        static char footer[32];
        if (fakeSearching) {
            fakeHits = player::searchSongs(6, fakeQuery, [](size_t i) {
                return player::TrackNames{songs[i][1], songs[i][0]};
            });
            v.count = fakeHits.size();
            v.current = -1;
            for (size_t i = 0; i < fakeHits.size(); ++i)
                if (fakeHits[i] == 3) { v.current = int(i); break; }
            v.empty = "No songs found.";
            snprintf(footer, sizeof(footer), "%u FOUND", unsigned(fakeHits.size()));
            v.footer = footer;
        } else {
            v.count = 6;
            v.current = 3;
            v.footer = "6 SONGS";
        }
        ui::setLibrary(v, toTop);
    };
    actions.describeItem = [](size_t index, std::string &title, std::string &detail) {
        const size_t track = fakeSearching ? (index < fakeHits.size() ? fakeHits[index] : 0) : index % 6;
        title = songs[track][0]; detail = songs[track][1];
    };
    actions.openItem = [](size_t index) { ++opened; lastOpened = int(index); };
    actions.search = [](const char *query) {
        fakeSearching = true;
        fakeQuery = query ? query : "";
        applyFakeLibrary(true);
    };
    actions.back = [] {
        fakeSearching = false;
        fakeQuery.clear();
        applyFakeLibrary(true);
    };
    static int powered = -1, cancelled, added, opens;
    actions.power = [](ui::PowerAction action) { powered = int(action); };
    actions.overlayDone = [] { ++cancelled; };
    actions.musicAdded = [] { ++added; };
    static size_t lastApp;
    actions.openApp = [](size_t index) { ++opens; lastApp = index; ui::openAppPage(index == 8 ? "Flashcards" : "Chess"); };
    actions.closeApp = [] { ui::closeAppPage(); };
    ui::create(actions, true, player::kDefaultVolume);
    ui::BatteryInfo battery;
    battery.percent = 72; battery.minutes = 1020;
    ui::setBattery(battery);
    const size_t afterCreate = heapUsed();

    ui::NowPlaying now;
    now.title = "No Scrubs"; now.artist = "TLC"; now.state = "PLAYING";
    now.playing = true; now.elapsedMs = 83000; now.durationMs = 214000; now.track = 3; now.tracks = 172;
    ui::setNowPlaying(now);
    shot("1-now-playing");

    now.title = "Chest Pain (I Love) [Extended Version]"; now.artist = "Malcolm Todd"; now.state = "PAUSED";
    now.playing = false; now.shuffle = true; now.elapsedMs = 201000; now.track = 7;
    ui::setNowPlaying(now);
    ui::setVolume(100);
    shot("2-now-playing-paused");

    ui::LibraryView view;
    view.count = 172; view.current = 3; view.menus = false; view.searchable = true; view.footer = "172 SONGS";
    ui::setLibrary(view, true);
    ui::showTab(ui::kLibrary);
    shot("3-library");
    const size_t fullFolder = heapUsed();
    smooth = false;
    drag(100, 220, 60, 3);
    expect(opened > 0, "without smoothing the same drag opens a song");
    smooth = true; opened = 0;
    ui::setLibrary(view, true);
    drag(100, 220, 60, 3);
    expect(opened == 0, "a drag with dropped samples opens no song");
    expect(scrolled(lv_scr_act()) != nullptr, "a drag with dropped samples scrolls the list");
    drag(100, 60, 220, 3); drag(100, 60, 220, 3);
    tap(100, 110);
    expect(opened == 1, "a tap opens one song");
    finger = {60, 110}; run(30, true); finger = {110, 112}; run(30, true); run(300, false);
    expect(opened == 1, "a sideways swipe opens no song");
    expect(ui::activeTab() == ui::kPlayer, "a sideways swipe on a song changes the tab instead");
    ui::showTab(ui::kLibrary);
    finger = {100, 200}; run(30, true); finger = {100, 150}; run(20, true); finger = {100, 90}; run(20, true); run(90, false);
    tap(100, 110);
    expect(opened == 1, "touching a gliding list only stops it");

    ui::openPowerMenu();
    shot("c-power-menu");
    tap(120, 320 - 198 + 124);
    printf("power action=%d\n", powered);
    ui::openItemMenu("No Scrubs", "TLC", false, true, true);
    shot("d-song-menu");
    ui::closeItemMenu();
    run(50, false);

    ui::showTab(ui::kApps);
    shot("4-apps");
    ui::setApps({{"Chess", "2 players"}, {"Dots & Boxes", "2 players"}, {"Four in a Row", "2 players"}, {"Tic-Tac-Toe", "2 players"},
                 {"Ping Pong", "2 players"}, {"Flappy Note", "1 player"}, {"Snake", "1 player"}, {"2048", "1 player"},
                 {"Flashcards", "Study decks", true}, {"Geometry", "Solve and draw", true}, {"Units", "Conversions", true},
                 {"Moles", "Stoichiometry", true}, {"Atoms", "Z, A and charge", true}});
    shot("b-apps-games");
    tap(180, 46);
    shot("f-apps-school");
    tap(60, 100);
    expect(opens == 1 && lastApp == 8 && ui::appOpen(), "School opens Flashcards instead of Chess");
    tap(20, 12);
    tap(60, 46);
    tap(60, 100);
    expect(opens == 2 && lastApp == 0 && ui::appOpen(), "Games opens Chess instead of Flashcards");
    shot("e-game-page");
    tap(20, 12);
    expect(!ui::appOpen(), "the back button closes the game");
    ui::showTab(ui::kAdd);
    shot("5-add-music");

    ui::StorageInfo storage;
    storage.sdReady = true; storage.totalBytes = 15634268160ULL; storage.usedBytes = 1083179008ULL;
    storage.songs = 172; storage.playlists = 0;
    ui::setStorage(storage);
    ui::showTab(ui::kInfo);
    shot("6-info");
    battery.percent = 41; battery.powered = true; battery.minutes = 135;
    ui::setBattery(battery);
    shot("7-info-charging");

    ui::showTab(ui::kPlayer);
    ui::openWifi(player::kWifiName, player::kWifiPassword, upload::kUrl);
    ui::setWifiStatus("", "4:59");
    shot("8-wifi-join");
    const size_t withQr = heapUsed();
    ui::stationJoined();
    ui::setWifiStatus("37%  Billie Eilish - Birds of a Feather.mp3", "4:59");
    shot("9-wifi-upload-page");
    ui::closeOverlay();

    ui::openUsb();
    ui::setUsbStatus("Computer connected. Eject it there when done.");
    shot("a-usb-drive");
    tap(50, 298); tap(160, 298);
    expect(cancelled == 1 && added == 1, "Cancel and Added music are separate buttons");
    ui::closeOverlay();

    ui::openNotice("Sleeping", "Press power to wake", "72%", "No Scrubs");
    shot("g-sleep");
    ui::openNotice("Powered off", "Hold power to turn on");
    shot("h-power-off");
    ui::closeOverlay();

    ui::showTab(ui::kPlayer); opened = 0; prevs = plays = nexts = shuffles = 0;
    tap(63, 205);
    expect(prevs == 1 && !plays && !nexts && !shuffles, "tapping Previous triggers only previous");
    tap(120, 205);
    expect(prevs == 1 && plays == 1 && !nexts && !shuffles, "tapping centered Play at x=120 triggers only playPause");
    tap(177, 205);
    expect(prevs == 1 && plays == 1 && nexts == 1 && !shuffles, "tapping Next triggers only next");
    tap(220, 205);
    expect(prevs == 1 && plays == 1 && nexts == 1 && shuffles == 1, "tapping Shuffle triggers only shuffle");
    tap(196, 205);
    tap(205, 205);
    expect(nexts == 2 && shuffles == 2 && plays == 1, "Next and Shuffle stay separate near their facing edges");
    plays = 0;
    swipe(200, 60, 180);
    expect(ui::activeTab() == ui::kLibrary && !plays, "swiping left from the player opens the song list");
    swipe(60, 200, 100);
    expect(ui::activeTab() == ui::kPlayer && !opened, "swiping right goes back to the player");
    swipe(120, 40, 205);
    expect(ui::activeTab() == ui::kLibrary && !plays, "a swipe that starts on Play does not press it");
    ui::showTab(ui::kPlayer);
    swipe(40, 220, 150);
    expect(ui::activeTab() == ui::kPlayer, "swiping right on the first tab stays there");
    for (int y : {256, 244, 268, 136, 126, 146}) swipe(170, 70, y);
    expect(ui::activeTab() == ui::kPlayer, "dragging the volume or song slider keeps the tab");
    swipe(120, 95, 180);
    expect(ui::activeTab() == ui::kPlayer, "a small sideways slip keeps the tab");
    swipe(210, 50, 190, 60);
    expect(ui::activeTab() == ui::kLibrary, "a slanted swipe still works");
    swipe(150, 120, 220, -140);
    expect(ui::activeTab() == ui::kLibrary, "scrolling the list keeps the tab");
    for (int i = 0; i < 5; ++i) swipe(210, 50, 150);
    expect(ui::activeTab() == ui::kInfo, "five swipes stop at the last tab");
    ui::showTab(ui::kPlayer); ui::openPowerMenu(); run(50, false);
    swipe(210, 50, 100);
    expect(ui::activeTab() == ui::kPlayer, "an open menu blocks swipes");
    ui::closeItemMenu();

    fakeSearching = false; fakeQuery.clear();
    applyFakeLibrary(true);
    ui::showTab(ui::kLibrary);
    tap(218, 46);
    expect(fakeSearching && fakeQuery.empty(), "search button opens search");
    const size_t withSearch = heapUsed();
    shot("i-search-empty");
    lv_obj_t *listObj = verticalList(lv_scr_act());
    expect(listObj != nullptr && lv_obj_get_height(listObj) == 98, "keyboard shrinks list to space above it");
    drag(100, 150, 75, 0);
    drag(100, 150, 75, 0);
    drag(100, 150, 75, 0);
    expect(lv_obj_get_scroll_y(listObj) >= 6 * 44 - 98, "last result is reachable by scrolling while typing");
    opened = 0; lastOpened = -1;
    tap(100, 145);
    expect(opened == 1 && lastOpened == 5, "tapping scrolled last result opens that row");
    tap(199, 261);
    expect(fakeQuery == "m", "tapping m calls act.search with m");
    tap(15, 223);
    expect(fakeQuery == "ma", "tapping a calls act.search with ma");
    tap(225, 223);
    expect(fakeQuery == "mal", "tapping l calls act.search with mal");
    shot("j-search-typing");
    opened = 0;
    tap(90, 299);
    expect(ui::activeTab() == ui::kLibrary && opened == 0 && fakeQuery == "mal ", "space inserts space without hitting nav or list");
    tap(225, 261);
    expect(fakeQuery == "mal", "backspace removes last character");
    tap(15, 261);
    tap(108, 191);
    expect(fakeQuery == "mal5", "123 switches to digits");
    tap(221, 242);
    expect(fakeQuery == "mal", "backspace works on digits map");
    tap(26, 293);
    tap(100, 261);
    expect(fakeQuery == "malc", "abc switches back to letters");
    tap(208, 299);
    expect(lv_obj_get_height(listObj) == 190, "Done hides keyboard and restores full list height");
    shot("k-search-results");
    opened = 0; lastOpened = -1;
    tap(100, 88);
    expect(opened == 1 && lastOpened == 0, "tapping a result row opens that row");
    tap(145, 46);
    expect(lv_obj_get_height(listObj) == 98, "tapping query field shows keyboard again");
    ui::showTab(ui::kPlayer);
    expect(lv_obj_get_height(listObj) == 190, "leaving tab hides keyboard");
    ui::showTab(ui::kLibrary);
    expect(fakeSearching && fakeQuery == "malc" && lv_obj_get_height(listObj) == 190, "returning to tab keeps query with keyboard hidden");
    tap(145, 46);
    swipe(210, 40, 223);
    expect(ui::activeTab() == ui::kLibrary, "swipe across keyboard keeps the tab");
    while (!fakeQuery.empty()) tap(225, 261);
    for (int i = 0; i < 3; ++i) tap(50, 261);
    expect(fakeQuery == "zzz" && fakeHits.empty(), "zzz produces no matches");
    shot("l-search-none");
    tap(30, 46);
    expect(!fakeSearching && lv_obj_get_height(listObj) == 190, "back leaves search and restores list");
    shot("m-library-tabs");

    printf("lvgl_heap_used after_create=%zu library_172=%zu wifi_overlay=%zu search=%zu of %u\n",
           afterCreate, fullFolder, withQr, withSearch, unsigned(LV_MEM_SIZE));
    return 0;
}
