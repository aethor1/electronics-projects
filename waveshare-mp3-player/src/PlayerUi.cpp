#include "PlayerUi.h"
#include <stdio.h>
#include <string.h>
#include "BatteryCore.h"
#include "TransferCore.h"
#include "school/Kit.h"

namespace ui {

Theme theme;

namespace {

const uint32_t &kBody = theme.body, &kPanel = theme.panel, &kPanelHi = theme.panelHi, &kLine = theme.line;
const uint32_t &kInk = theme.ink, &kMuted = theme.muted, &kHi = theme.hi;
const uint32_t &kLcd = theme.card, &kLcdMid = theme.cardMid, &kLcdDim = theme.cardDim, &kLcdInk = theme.cardInk;
const uint32_t &kAccent = theme.accent, &kAccentDown = theme.accentDown, &kDanger = theme.danger;
constexpr int kW = 240, kH = 320, kHeaderH = 26, kNavY = 272, kNavW = kW / kTabCount;
constexpr int kListY = 40, kListH = 190, kRowH = 44, kRowPool = 6;
constexpr int kKeyboardH = 156, kSearchListH = kH - kKeyboardH - kHeaderH - kListY;
constexpr uint32_t kSeekHoldMs = 500, kListStillMs = 80;
constexpr int kTapSlopPx = 12;

Actions act;
lv_obj_t *header, *headerBattery, *pages[kTabCount], *navPills[kTabCount], *navIcons[kTabCount], *navTexts[kTabCount];
lv_obj_t *lcdState, *lcdTrack, *titleLabel, *artistLabel, *seekSlider, *elapsedLabel, *remainLabel, *playIcon, *shuffleButton, *shuffleIcon;
lv_obj_t *volumeSlider, *volumeValue;
lv_obj_t *segments[3], *segmentTexts[3], *backButton, *nestedTitle, *list, *listSpacer, *listEmpty, *listFooter;
lv_obj_t *searchButton, *searchField, *searchClip, *searchLabel, *searchCursor, *keyboardBox;
school::Keypad keypad;
lv_obj_t *batteryPercent, *batteryState, *batteryBar, *batteryTime;
lv_obj_t *freeLabel, *storageBar, *usedLabel, *songsLabel, *addHint;
lv_obj_t *sheet, *appGrids[2], *appTabs[2], *appTabTexts[2], *appPage, *appTitle;
lv_obj_t *overlay, *qr, *qrLine1, *qrLine2, *overlayCorner, *overlayTitle, *qrToggle, *usbStatus;
struct Row { lv_obj_t *box, *title, *detail, *menu; int index; };
Row rows[kRowPool];
LibraryView library;
Tab current = kPlayer;
bool wifiPage, userPickedQr, seeking, seekHeld, keyboardVisible, digitKeys;
uint32_t listMovedAt;
lv_point_t pressedAt;
bool pressStoppedList;
uint32_t seekReleasedAt, shownDurationMs;
std::string wifiSsid, wifiPassword, wifiUrl, nestedName, sheetTitle, sheetDetail, searchQuery;

const char *const kTitles[] = {"NOW PLAYING", "LIBRARY", "APPS", "ADD MUSIC", "INFO"};
const char *const kNavIcons[] = {LV_SYMBOL_AUDIO, LV_SYMBOL_LIST, "", LV_SYMBOL_DOWNLOAD, LV_SYMBOL_SETTINGS};
const char *const kNavTexts[] = {"PLAY", "SONGS", "APPS", "ADD", "INFO"};
const char *const kSegments[] = {"Songs", "Playlists", "Queue"};
const char *const kLetterKeys[] = {
    "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
    "a", "s", "d", "f", "g", "h", "j", "k", "l", "\n",
    "123", "z", "x", "c", "v", "b", "n", "m", LV_SYMBOL_BACKSPACE, "\n",
    "space", "Done", ""
};
const char *const kDigitKeys[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "-", "&", "'", "!", "?", ".", LV_SYMBOL_BACKSPACE, "\n",
    "abc", "space", "Done", ""
};
const char *const kSearchPrimary[] = {"Done", ""};

lv_color_t hex(uint32_t c) { return lv_color_hex(c); }
void setText(lv_obj_t *label, const char *text) {
    if (strcmp(lv_label_get_text(label), text)) lv_label_set_text(label, text);
}
void setHidden(lv_obj_t *o, bool hidden) {
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) == hidden) return;
    if (hidden) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
}
lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h, uint32_t bg, int radius) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, hex(bg), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}
lv_obj_t *text(lv_obj_t *parent, const char *t, const lv_font_t *font, uint32_t color, int x, int y, int w,
               lv_label_long_mode_t mode = LV_LABEL_LONG_WRAP) {
    lv_obj_t *o = lv_label_create(parent);
    lv_label_set_long_mode(o, mode);
    lv_label_set_text(o, t);
    lv_obj_set_style_text_font(o, font, 0);
    lv_obj_set_style_text_color(o, hex(color), 0);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_width(o, w);
    return o;
}
lv_obj_t *oneLine(lv_obj_t *parent, const char *t, const lv_font_t *font, uint32_t color, int x, int y, int w) {
    lv_obj_t *o = text(parent, t, font, color, x, y, w, LV_LABEL_LONG_DOT);
    lv_obj_set_height(o, lv_font_get_line_height(font));
    return o;
}
lv_obj_t *button(lv_obj_t *parent, int x, int y, int w, int h, uint32_t bg, uint32_t down, int radius, lv_event_cb_t cb) {
    lv_obj_t *b = box(parent, x, y, w, h, bg, radius);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(b, hex(down), LV_STATE_PRESSED);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
    return b;
}
lv_obj_t *centeredText(lv_obj_t *parent, const char *t, const lv_font_t *font, uint32_t color) {
    lv_obj_t *o = lv_label_create(parent);
    lv_label_set_text(o, t);
    lv_obj_set_style_text_font(o, font, 0);
    lv_obj_set_style_text_color(o, hex(color), 0);
    lv_obj_center(o);
    return o;
}
lv_obj_t *pillButton(lv_obj_t *parent, const char *caption, int x, int y, int w, bool primary, lv_event_cb_t cb) {
    lv_obj_t *b = button(parent, x, y, w, 34, primary ? kAccent : kPanelHi, primary ? kAccentDown : kLine, 17, cb);
    return centeredText(b, caption, &lv_font_montserrat_14, kInk);
}
lv_obj_t *meter(lv_obj_t *parent, int x, int y, int w) {
    lv_obj_t *bar = lv_bar_create(parent);
    lv_obj_remove_style_all(bar);
    lv_obj_set_pos(bar, x, y);
    lv_obj_set_size(bar, w, 8);
    lv_obj_set_style_radius(bar, 4, 0);
    lv_obj_set_style_radius(bar, 4, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(bar, hex(kPanelHi), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bar, hex(kHi), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_bar_set_range(bar, 0, 1000);
    return bar;
}
void styleSlider(lv_obj_t *slider, uint32_t track, uint32_t fill, int knob) {
    lv_obj_remove_style_all(slider);
    lv_obj_set_ext_click_area(slider, 14);
    lv_obj_set_style_bg_color(slider, hex(track), 0);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(slider, 3, 0);
    lv_obj_set_style_bg_color(slider, hex(fill), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(slider, 3, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, hex(kInk), LV_PART_KNOB);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    lv_obj_set_style_pad_all(slider, knob, LV_PART_KNOB);
}

void createChrome() {
    lv_obj_t *screen = lv_scr_act();
    lv_obj_set_style_bg_color(screen, hex(kBody), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    header = text(screen, kTitles[0], &lv_font_unscii_16, kHi, 10, 6, 180, LV_LABEL_LONG_CLIP);
    headerBattery = text(screen, "", &lv_font_montserrat_16, kMuted, 196, 4, 34, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(headerBattery, LV_TEXT_ALIGN_RIGHT, 0);
    box(screen, 0, kHeaderH - 1, kW, 1, kLine, 0);
    lv_obj_t *nav = box(screen, 0, kNavY, kW, kH - kNavY, kPanel, 0);
    for (int i = 0; i < kTabCount; ++i) {
        lv_obj_t *item = button(nav, i * kNavW, 0, kNavW, 48, kPanel, kPanel, 0, nullptr);
        lv_obj_add_event_cb(item, [](lv_event_t *e) {
            showTab(Tab(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e))));
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        navPills[i] = box(item, 6, 5, 36, 22, kPanel, 11);
        lv_obj_clear_flag(navPills[i], LV_OBJ_FLAG_CLICKABLE);
        navIcons[i] = centeredText(navPills[i], kNavIcons[i], &lv_font_montserrat_16, kMuted);
        if (i == kApps) {
            for (int k = 0; k < 4; ++k) {
                lv_obj_t *tile = box(navPills[i], 11 + (k & 1) * 8, 4 + (k >> 1) * 8, 6, 6, kMuted, 1);
                lv_obj_clear_flag(tile, LV_OBJ_FLAG_CLICKABLE);
            }
        }
        navTexts[i] = text(item, kNavTexts[i], &lv_font_unscii_8, kMuted, 0, 32, kNavW, LV_LABEL_LONG_CLIP);
        lv_obj_set_style_text_align(navTexts[i], LV_TEXT_ALIGN_CENTER, 0);
    }
}
lv_obj_t *page() {
    lv_obj_t *p = box(lv_scr_act(), 0, kHeaderH, kW, kNavY - kHeaderH, kBody, 0);
    lv_obj_add_flag(p, LV_OBJ_FLAG_HIDDEN);
    return p;
}

void showTimes(uint32_t elapsedMs) {
    char buffer[16];
    const unsigned elapsed = elapsedMs / 1000, total = (shownDurationMs + 500) / 1000;
    snprintf(buffer, sizeof(buffer), "%u:%02u", elapsed / 60, elapsed % 60);
    setText(elapsedLabel, buffer);
    const unsigned left = total > elapsed ? total - elapsed : 0;
    if (total) snprintf(buffer, sizeof(buffer), "-%u:%02u", left / 60, left % 60);
    else buffer[0] = 0;
    setText(remainLabel, buffer);
}
void seekEvent(lv_event_t *e) {
    const lv_event_code_t code = lv_event_get_code(e);
    const uint32_t value = uint32_t(lv_slider_get_value(seekSlider));
    if (code == LV_EVENT_PRESSED) seeking = true;
    else if (code == LV_EVENT_PRESS_LOST) seeking = false;
    if (seeking) showTimes(uint32_t(uint64_t(shownDurationMs) * value / 1000));
    if (code == LV_EVENT_RELEASED && seeking) {
        seeking = false;
        seekHeld = true;
        seekReleasedAt = lv_tick_get();
        if (act.seek && shownDurationMs) act.seek(uint16_t(value));
    }
}
void volumeEvent(lv_event_t *) {
    const uint8_t level = uint8_t(lv_slider_get_value(volumeSlider));
    char value[8];
    snprintf(value, sizeof(value), "%u", unsigned(level));
    setText(volumeValue, value);
    if (act.volume) act.volume(level);
}
void createPlayer(lv_obj_t *p, uint8_t volume) {
    lv_obj_t *lcd = box(p, 8, 8, 224, 130, kLcd, 14);
    lcdState = text(lcd, "", &lv_font_unscii_8, kLcdDim, 14, 12, 120, LV_LABEL_LONG_CLIP);
    lcdTrack = text(lcd, "", &lv_font_unscii_8, kLcdDim, 120, 12, 90, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(lcdTrack, LV_TEXT_ALIGN_RIGHT, 0);
    titleLabel = text(lcd, "Loading music...", &lv_font_montserrat_20, kLcdInk, 14, 26, 196, LV_LABEL_LONG_DOT);
    lv_obj_set_height(titleLabel, 46);
    lv_obj_set_style_text_line_space(titleLabel, -2, 0);
    artistLabel = oneLine(lcd, "", &lv_font_montserrat_14, kLcdDim, 14, 72, 196);
    seekSlider = lv_slider_create(lcd);
    lv_obj_clear_flag(seekSlider, LV_OBJ_FLAG_GESTURE_BUBBLE);
    styleSlider(seekSlider, kLcdMid, kLcdInk, 5);
    lv_obj_set_pos(seekSlider, 18, 99);
    lv_obj_set_size(seekSlider, 188, 6);
    lv_slider_set_range(seekSlider, 0, 1000);
    for (lv_event_code_t code : {LV_EVENT_PRESSED, LV_EVENT_VALUE_CHANGED, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST})
        lv_obj_add_event_cb(seekSlider, seekEvent, code, nullptr);
    elapsedLabel = text(lcd, "0:00", &lv_font_montserrat_12, kLcdInk, 14, 111, 90, LV_LABEL_LONG_CLIP);
    remainLabel = text(lcd, "", &lv_font_montserrat_12, kLcdInk, 120, 111, 90, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(remainLabel, LV_TEXT_ALIGN_RIGHT, 0);

    lv_obj_t *prev = button(p, 43, 159, 40, 40, kPanelHi, kLine, 20, [](lv_event_t *) { if (act.previous) act.previous(); });
    lv_obj_set_ext_click_area(prev, 3);
    centeredText(prev, LV_SYMBOL_PREV, &lv_font_montserrat_20, kInk);
    lv_obj_t *play = button(p, 90, 149, 60, 60, kAccent, kAccentDown, 30, [](lv_event_t *) { if (act.playPause) act.playPause(); });
    playIcon = centeredText(play, LV_SYMBOL_PLAY, &lv_font_montserrat_28, kInk);
    lv_obj_align(playIcon, LV_ALIGN_CENTER, 2, 0);
    lv_obj_t *next = button(p, 157, 159, 40, 40, kPanelHi, kLine, 20, [](lv_event_t *) { if (act.next) act.next(); });
    lv_obj_set_ext_click_area(next, 3);
    centeredText(next, LV_SYMBOL_NEXT, &lv_font_montserrat_20, kInk);
    shuffleButton = button(p, 204, 163, 32, 32, kBody, kPanelHi, 16, [](lv_event_t *) { if (act.shuffle) act.shuffle(); });
    lv_obj_set_ext_click_area(shuffleButton, 3);
    shuffleIcon = centeredText(shuffleButton, LV_SYMBOL_SHUFFLE, &lv_font_montserrat_16, kMuted);

    text(p, LV_SYMBOL_VOLUME_MID, &lv_font_montserrat_16, kMuted, 12, 221, 24, LV_LABEL_LONG_CLIP);
    volumeSlider = lv_slider_create(p);
    lv_obj_clear_flag(volumeSlider, LV_OBJ_FLAG_GESTURE_BUBBLE);
    styleSlider(volumeSlider, kPanelHi, kHi, 6);
    lv_obj_set_pos(volumeSlider, 42, 227);
    lv_obj_set_size(volumeSlider, 152, 6);
    lv_slider_set_range(volumeSlider, 0, 100);
    lv_obj_add_event_cb(volumeSlider, volumeEvent, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_add_event_cb(volumeSlider, volumeEvent, LV_EVENT_RELEASED, nullptr);
    volumeValue = text(p, "", &lv_font_unscii_8, kMuted, 202, 226, 30, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(volumeValue, LV_TEXT_ALIGN_RIGHT, 0);
    setVolume(volume);
}

void refreshRows(bool force) {
    const int top = LV_MAX(0, int(lv_obj_get_scroll_y(list)) / kRowH);
    std::string title, detail;
    for (int k = 0; k < kRowPool; ++k) {
        const int index = top + k;
        Row &row = rows[index % kRowPool];
        if (index >= int(library.count)) { row.index = -1; setHidden(row.box, true); continue; }
        if (!force && row.index == index) continue;
        row.index = index;
        lv_obj_set_y(row.box, index * kRowH);
        title.clear(); detail.clear();
        if (act.describeItem) act.describeItem(size_t(index), title, detail);
        const bool playing = index == library.current;
        if (playing) title = std::string(LV_SYMBOL_PLAY "  ") + title;
        setText(row.title, title.c_str());
        setText(row.detail, detail.c_str());
        lv_obj_set_style_text_color(row.title, hex(playing ? kHi : kInk), 0);
        setHidden(row.menu, !library.menus);
        lv_obj_set_width(row.title, library.menus ? 182 : 216);
        lv_obj_set_width(row.detail, library.menus ? 182 : 216);
        setHidden(row.box, false);
    }
}
bool cleanTap() {
    lv_point_t now;
    lv_indev_get_point(lv_indev_get_act(), &now);
    return !pressStoppedList && LV_ABS(now.x - pressedAt.x) <= kTapSlopPx && LV_ABS(now.y - pressedAt.y) <= kTapSlopPx;
}
Row &rowOf(lv_event_t *e) { return *static_cast<Row *>(lv_event_get_user_data(e)); }
void updateSearchField() {
    if (searchQuery.empty()) {
        setText(searchLabel, "Search songs");
        lv_obj_set_style_text_color(searchLabel, hex(kMuted), 0);
        lv_obj_set_x(searchLabel, 0);
        setHidden(searchCursor, true);
        return;
    }
    setText(searchLabel, searchQuery.c_str());
    lv_obj_set_style_text_color(searchLabel, hex(kInk), 0);
    lv_point_t size;
    lv_txt_get_size(&size, searchQuery.c_str(), &school_font_16, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    constexpr int kInnerW = 158, kCursorW = 2, kGap = 2;
    const int end = size.x + kGap + kCursorW;
    if (end > kInnerW) {
        lv_obj_set_x(searchLabel, kInnerW - end);
        lv_obj_set_x(searchCursor, kInnerW - kCursorW);
    } else {
        lv_obj_set_x(searchLabel, 0);
        lv_obj_set_x(searchCursor, size.x + kGap);
    }
    setHidden(searchCursor, false);
}
void setKeyboardVisible(bool visible) {
    if (keyboardVisible == visible) return;
    keyboardVisible = visible;
    setHidden(keyboardBox, !visible);
    const int listH = visible ? kSearchListH : kListH;
    lv_obj_set_height(list, listH);
    lv_obj_set_y(listEmpty, visible ? 70 : kListY + 50);
    const int height = int(library.count) * kRowH;
    const int most = LV_MAX(0, height - listH);
    const int y = LV_CLAMP(0, int(lv_obj_get_scroll_y(list)), most);
    lv_obj_update_layout(list);
    lv_obj_scroll_to_y(list, y, LV_ANIM_OFF);
    refreshRows(true);
}
void applyLetterWidths() {
    lv_obj_t *matrix = lv_obj_get_child(keyboardBox, 0);
    lv_btnmatrix_set_btn_width(matrix, 19, 3);
    for (uint16_t id = 20; id <= 27; ++id) lv_btnmatrix_set_btn_width(matrix, id, 2);
}
void searchKeyPressed(const char *key) {
    if (!strcmp(key, "Done")) { setKeyboardVisible(false); return; }
    if (!strcmp(key, "123")) { digitKeys = true; keypad.change(kDigitKeys, kSearchPrimary); return; }
    if (!strcmp(key, "abc")) { digitKeys = false; keypad.change(kLetterKeys, kSearchPrimary); applyLetterWidths(); return; }
    const char *insert = !strcmp(key, "space") ? " " : key;
    const std::string before = searchQuery;
    if (!school::editText(searchQuery, insert, 24) || searchQuery == before) return;
    updateSearchField();
    if (act.search) act.search(searchQuery.c_str());
}
void createLibrary(lv_obj_t *p) {
    static const int kX[] = {8, 64, 140}, kWidths[] = {52, 72, 56};
    for (int i = 0; i < 3; ++i) {
        segments[i] = button(p, kX[i], 7, kWidths[i], 26, kPanel, kPanelHi, 13, nullptr);
        lv_obj_add_event_cb(segments[i], [](lv_event_t *e) {
            if (act.segment) act.segment(Segment(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e))));
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        segmentTexts[i] = centeredText(segments[i], kSegments[i], &lv_font_montserrat_14, kMuted);
    }
    searchButton = button(p, 204, 7, 28, 26, kPanelHi, kLine, 13, [](lv_event_t *) { if (act.search) act.search(""); });
    lv_obj_set_ext_click_area(searchButton, 5);
    lv_obj_t *ring = lv_obj_create(searchButton);
    lv_obj_remove_style_all(ring);
    lv_obj_set_pos(ring, 7, 6);
    lv_obj_set_size(ring, 10, 10);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ring, 2, 0);
    lv_obj_set_style_border_color(ring, hex(kInk), 0);
    lv_obj_set_style_border_opa(ring, LV_OPA_COVER, 0);
    lv_obj_clear_flag(ring, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(ring, LV_OBJ_FLAG_SCROLLABLE);
    static const lv_point_t kHandle[] = {{15, 14}, {20, 19}};
    lv_obj_t *handle = lv_line_create(searchButton);
    lv_line_set_points(handle, kHandle, 2);
    lv_obj_set_style_line_width(handle, 2, 0);
    lv_obj_set_style_line_color(handle, hex(kInk), 0);
    lv_obj_set_style_line_rounded(handle, true, 0);
    lv_obj_clear_flag(handle, LV_OBJ_FLAG_CLICKABLE);
    backButton = button(p, 8, 7, 44, 26, kPanelHi, kLine, 13, [](lv_event_t *) { if (act.back) act.back(); });
    centeredText(backButton, LV_SYMBOL_LEFT, &lv_font_montserrat_14, kInk);
    nestedTitle = oneLine(p, "", &lv_font_montserrat_16, kInk, 62, 11, 170);
    searchField = button(p, 58, 5, 174, 30, kPanel, kPanelHi, 10, [](lv_event_t *) { setKeyboardVisible(true); });
    lv_obj_set_style_border_width(searchField, 1, 0);
    lv_obj_set_style_border_color(searchField, hex(kAccent), 0);
    lv_obj_set_style_border_opa(searchField, LV_OPA_COVER, 0);
    searchClip = lv_obj_create(searchField);
    lv_obj_remove_style_all(searchClip);
    lv_obj_set_pos(searchClip, 7, 0);
    lv_obj_set_size(searchClip, 158, 28);
    lv_obj_clear_flag(searchClip, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(searchClip, LV_OBJ_FLAG_SCROLLABLE);
    searchLabel = lv_label_create(searchClip);
    lv_label_set_long_mode(searchLabel, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(searchLabel, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(searchLabel, &school_font_16, 0);
    lv_obj_set_y(searchLabel, (28 - school_font_16.line_height) / 2);
    lv_obj_clear_flag(searchLabel, LV_OBJ_FLAG_CLICKABLE);
    searchCursor = box(searchClip, 0, 5, 2, 18, kHi, 1);
    lv_obj_clear_flag(searchCursor, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(searchField, LV_OBJ_FLAG_HIDDEN);
    updateSearchField();
    list = lv_obj_create(p);
    lv_obj_remove_style_all(list);
    lv_obj_set_pos(list, 0, kListY);
    lv_obj_set_size(list, kW, kListH);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_style_width(list, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(list, hex(kHi), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(list, LV_OPA_60, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(list, 2, LV_PART_SCROLLBAR);
    lv_obj_add_event_cb(list, [](lv_event_t *) { listMovedAt = lv_tick_get(); refreshRows(false); }, LV_EVENT_SCROLL, nullptr);
    listSpacer = lv_obj_create(list);
    lv_obj_remove_style_all(listSpacer);
    lv_obj_set_size(listSpacer, 1, 1);
    lv_obj_clear_flag(listSpacer, LV_OBJ_FLAG_CLICKABLE);
    for (Row &row : rows) {
        row.index = -1;
        row.box = button(list, 0, 0, kW, kRowH, kBody, kPanelHi, 0, nullptr);
        lv_obj_add_event_cb(row.box, [](lv_event_t *) {
            lv_indev_get_point(lv_indev_get_act(), &pressedAt);
            pressStoppedList = lv_tick_elaps(listMovedAt) < kListStillMs;
        }, LV_EVENT_PRESSED, nullptr);
        lv_obj_add_event_cb(row.box, [](lv_event_t *e) {
            if (!cleanTap()) return;
            if (act.openItem && rowOf(e).index >= 0) act.openItem(size_t(rowOf(e).index));
        }, LV_EVENT_CLICKED, &row);
        lv_obj_add_event_cb(row.box, [](lv_event_t *e) {
            if (!act.itemMenu || !library.menus || rowOf(e).index < 0) return;
            lv_indev_wait_release(lv_indev_get_act());
            act.itemMenu(size_t(rowOf(e).index));
        }, LV_EVENT_LONG_PRESSED, &row);
        lv_obj_t *line = box(row.box, 12, kRowH - 1, kW - 24, 1, kLine, 0);
        lv_obj_clear_flag(line, LV_OBJ_FLAG_CLICKABLE);
        row.title = oneLine(row.box, "", &lv_font_montserrat_14, kInk, 12, 6, 182);
        row.detail = oneLine(row.box, "", &lv_font_montserrat_12, kMuted, 12, 24, 182);
        row.menu = button(row.box, 198, 0, 42, kRowH - 1, kBody, kPanelHi, 0, nullptr);
        lv_obj_add_event_cb(row.menu, [](lv_event_t *e) {
            if (act.itemMenu && rowOf(e).index >= 0) act.itemMenu(size_t(rowOf(e).index));
        }, LV_EVENT_CLICKED, &row);
        for (int k = 0; k < 3; ++k) {
            lv_obj_t *dot = box(row.menu, 19, 13 + k * 7, 4, 4, kMuted, 2);
            lv_obj_clear_flag(dot, LV_OBJ_FLAG_CLICKABLE);
        }
        lv_obj_add_flag(row.box, LV_OBJ_FLAG_HIDDEN);
    }
    listEmpty = text(p, "", &lv_font_montserrat_14, kMuted, 20, kListY + 50, 200);
    lv_obj_set_style_text_align(listEmpty, LV_TEXT_ALIGN_CENTER, 0);
    listFooter = text(p, "", &lv_font_unscii_8, kMuted, 12, 235, 216, LV_LABEL_LONG_CLIP);
}

void createApps(lv_obj_t *p) {
    for (int i : {0, 1}) {
        appTabs[i] = button(p, 8 + i * 114, 7, 110, 26, kPanel, kPanelHi, 13, nullptr);
        lv_obj_add_event_cb(appTabs[i], [](lv_event_t *e) {
            showAppGroup(lv_event_get_user_data(e) != nullptr);
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        appTabTexts[i] = centeredText(appTabs[i], i ? "School" : "Games", &lv_font_montserrat_14, kMuted);
        appGrids[i] = lv_obj_create(p);
        lv_obj_remove_style_all(appGrids[i]);
        lv_obj_set_pos(appGrids[i], 0, kListY);
        lv_obj_set_size(appGrids[i], kW, kNavY - kHeaderH - kListY);
        lv_obj_set_scroll_dir(appGrids[i], LV_DIR_VER);
        lv_obj_set_scrollbar_mode(appGrids[i], LV_SCROLLBAR_MODE_OFF);
    }
    setApps({});
    showAppGroup(false);
}

lv_obj_t *addCard(lv_obj_t *p, int y, const char *icon, const char *title, const char *sub, lv_event_cb_t cb) {
    lv_obj_t *card = button(p, 8, y, 224, 66, kPanel, kPanelHi, 12, cb);
    lv_obj_t *badge = box(card, 12, 13, 40, 40, kLcd, 20);
    lv_obj_clear_flag(badge, LV_OBJ_FLAG_CLICKABLE);
    centeredText(badge, icon, &lv_font_montserrat_20, kLcdInk);
    text(card, title, &lv_font_montserrat_16, kInk, 64, 14, 130, LV_LABEL_LONG_CLIP);
    text(card, sub, &lv_font_montserrat_12, kMuted, 64, 36, 130, LV_LABEL_LONG_CLIP);
    lv_obj_align(centeredText(card, LV_SYMBOL_RIGHT, &lv_font_montserrat_14, kMuted), LV_ALIGN_RIGHT_MID, -12, 0);
    return card;
}
void createAdd(lv_obj_t *p, bool usb) {
    addCard(p, 8, LV_SYMBOL_WIFI, "Wi-Fi", "Phone or computer", [](lv_event_t *) { if (act.addWifi) act.addWifi(); });
    if (usb) addCard(p, 82, LV_SYMBOL_USB, "USB drive", "Mac or PC", [](lv_event_t *) { if (act.addUsb) act.addUsb(); });
    addHint = text(p, "", &lv_font_montserrat_12, kMuted, 12, usb ? 160 : 86, 216);
    setAddHint("Wi-Fi: scan the codes with the phone camera, then pick songs.\n"
               "If the page won't load, turn off mobile data.");
}

void createInfo(lv_obj_t *p) {
    lv_obj_t *card = box(p, 8, 8, 224, 102, kPanel, 12);
    text(card, "BATTERY", &lv_font_unscii_8, kMuted, 14, 12, 100, LV_LABEL_LONG_CLIP);
    batteryState = text(card, "", &lv_font_montserrat_12, kHi, 104, 9, 106, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(batteryState, LV_TEXT_ALIGN_RIGHT, 0);
    batteryPercent = text(card, "--", &lv_font_montserrat_28, kInk, 14, 25, 196, LV_LABEL_LONG_CLIP);
    batteryBar = meter(card, 14, 62, 196);
    batteryTime = oneLine(card, "", &lv_font_montserrat_12, kMuted, 14, 77, 196);
    card = box(p, 8, 118, 224, 78, kPanel, 12);
    text(card, "STORAGE", &lv_font_unscii_8, kMuted, 14, 12, 100, LV_LABEL_LONG_CLIP);
    freeLabel = text(card, "Reading...", &lv_font_montserrat_14, kInk, 90, 8, 120, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(freeLabel, LV_TEXT_ALIGN_RIGHT, 0);
    storageBar = meter(card, 14, 34, 196);
    usedLabel = oneLine(card, "", &lv_font_montserrat_12, kMuted, 14, 51, 196);
    card = box(p, 8, 204, 224, 34, kPanel, 12);
    text(card, LV_SYMBOL_AUDIO, &lv_font_montserrat_16, kHi, 14, 8, 20, LV_LABEL_LONG_CLIP);
    songsLabel = oneLine(card, "", &lv_font_montserrat_14, kInk, 40, 9, 174);
}

lv_obj_t *openOverlay(const char *title) {
    closeOverlay();
    overlay = box(lv_layer_top(), 0, 0, kW, kH, kBody, 0);
    lv_obj_add_flag(overlay, LV_OBJ_FLAG_CLICKABLE);
    overlayTitle = text(overlay, title, &lv_font_unscii_16, kHi, 10, 6, 170, LV_LABEL_LONG_CLIP);
    overlayCorner = text(overlay, "", &lv_font_unscii_8, kMuted, 150, 10, 80, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(overlayCorner, LV_TEXT_ALIGN_RIGHT, 0);
    box(overlay, 0, kHeaderH - 1, kW, 1, kLine, 0);
    return overlay;
}

void menuEvent(lv_event_t *e) {
    const MenuAction action = MenuAction(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
    closeItemMenu();
    if (act.menu) act.menu(action);
}
lv_obj_t *openSheet(int height) {
    closeItemMenu();
    sheet = box(lv_layer_top(), 0, 0, kW, kH, 0x000000, 0);
    lv_obj_set_style_bg_opa(sheet, LV_OPA_60, 0);
    lv_obj_add_flag(sheet, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(sheet, [](lv_event_t *e) {
        if (lv_event_get_target(e) == lv_event_get_current_target(e)) closeItemMenu();
    }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *card = box(sheet, 8, kH - height - 8, 224, height, kPanel, 16);
    lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);
    oneLine(card, sheetTitle.c_str(), &lv_font_montserrat_16, kInk, 16, 14, 192);
    oneLine(card, sheetDetail.c_str(), &lv_font_montserrat_12, kMuted, 16, 35, 192);
    return card;
}
void sheetButton(lv_obj_t *card, int y, const char *caption, uint32_t bg, uint32_t down, lv_event_cb_t cb, uintptr_t value) {
    lv_obj_t *b = button(card, 12, y, 200, 38, bg, down, 12, nullptr);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, reinterpret_cast<void *>(value));
    centeredText(b, caption, &lv_font_montserrat_14, kInk);
}
void confirmDelete(lv_event_t *) {
    lv_obj_t *card = openSheet(154);
    sheetButton(card, 60, "Delete from player", 0xB4234F, 0x86183A, menuEvent, uintptr_t(MenuAction::Delete));
    sheetButton(card, 104, "Keep it", kPanelHi, kLine, [](lv_event_t *) { closeItemMenu(); }, 0);
}
void powerEvent(lv_event_t *e) {
    const PowerAction action = PowerAction(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
    closeItemMenu();
    if (act.power) act.power(action);
}
}

void create(const Actions &actions, bool usbSupported, uint8_t volume) {
    act = actions;
    createChrome();
    for (auto &p : pages) {
        p = page();
        lv_obj_clear_flag(p, LV_OBJ_FLAG_GESTURE_BUBBLE);
        lv_obj_add_event_cb(p, [](lv_event_t *) {
            const lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_get_act());
            const int next = current + (dir == LV_DIR_LEFT ? 1 : dir == LV_DIR_RIGHT ? -1 : 0);
            if (next == current || next < 0 || next >= kTabCount) return;
            lv_indev_wait_release(lv_indev_get_act());
            showTab(Tab(next));
        }, LV_EVENT_GESTURE, nullptr);
    }
    createPlayer(pages[kPlayer], volume);
    createLibrary(pages[kLibrary]);
    createApps(pages[kApps]);
    createAdd(pages[kAdd], usbSupported);
    createInfo(pages[kInfo]);
    keyboardBox = box(lv_scr_act(), 0, kH - kKeyboardH, kW, kKeyboardH, kBody, 0);
    lv_obj_add_flag(keyboardBox, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(keyboardBox, LV_OBJ_FLAG_GESTURE_BUBBLE);
    keypad.open(keyboardBox, kLetterKeys, searchKeyPressed, kSearchPrimary, kKeyboardH);
    applyLetterWidths();
    lv_obj_t *matrix = lv_obj_get_child(keyboardBox, 0);
    lv_obj_set_pos(matrix, 0, 0);
    lv_obj_clear_flag(matrix, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_flag(keyboardBox, LV_OBJ_FLAG_HIDDEN);
    showTab(kPlayer);
}

void showTab(Tab tab) {
    if (tab >= kTabCount) return;
    if (tab != kLibrary) setKeyboardVisible(false);
    current = tab;
    for (int i = 0; i < kTabCount; ++i) {
        const bool on = i == tab;
        setHidden(pages[i], !on);
        lv_obj_set_style_bg_color(navPills[i], hex(on ? kAccent : kPanel), 0);
        lv_obj_set_style_text_color(navIcons[i], hex(on ? kInk : kMuted), 0);
        lv_obj_set_style_text_color(navTexts[i], hex(on ? kHi : kMuted), 0);
        if (i == kApps)
            for (uint32_t k = 1; k < lv_obj_get_child_cnt(navPills[i]); ++k)
                lv_obj_set_style_bg_color(lv_obj_get_child(navPills[i], k), hex(on ? kInk : kMuted), 0);
    }
    setText(header, kTitles[tab]);
}
Tab activeTab() { return current; }

void setNowPlaying(const NowPlaying &now) {
    if (strcmp(lv_label_get_text(titleLabel), now.title)) {
        lv_label_set_text(titleLabel, now.title);
        lv_point_t size;
        lv_txt_get_size(&size, now.title, &lv_font_montserrat_20, 0, -2, 196, LV_TEXT_FLAG_NONE);
        lv_obj_set_y(artistLabel, size.y > 26 ? 72 : 50);
    }
    setText(artistLabel, now.artist);
    setText(lcdState, now.state);
    char buffer[24];
    if (now.tracks) snprintf(buffer, sizeof(buffer), "%d/%d", now.track, now.tracks);
    else buffer[0] = 0;
    setText(lcdTrack, buffer);
    setText(playIcon, now.playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    lv_obj_align(playIcon, LV_ALIGN_CENTER, now.playing ? 0 : 2, now.playing ? 1 : 0);
    lv_obj_set_style_text_color(shuffleIcon, hex(now.shuffle ? kInk : kMuted), 0);
    lv_obj_set_style_bg_color(shuffleButton, hex(now.shuffle ? kAccent : kBody), 0);
    if (seekHeld && lv_tick_elaps(seekReleasedAt) >= kSeekHoldMs) seekHeld = false;
    if (seeking || seekHeld) return;
    shownDurationMs = now.durationMs;
    const int32_t permille = now.durationMs ? int32_t(uint64_t(now.elapsedMs) * 1000 / now.durationMs) : 0;
    if (lv_slider_get_value(seekSlider) != permille) lv_slider_set_value(seekSlider, permille, LV_ANIM_OFF);
    showTimes(now.elapsedMs);
}
void setMessage(const char *message) { setText(artistLabel, message); }

void setVolume(uint8_t level) {
    if (lv_slider_get_value(volumeSlider) != level) lv_slider_set_value(volumeSlider, level, LV_ANIM_OFF);
    char value[8];
    snprintf(value, sizeof(value), "%u", unsigned(level));
    setText(volumeValue, value);
}

void setLibrary(const LibraryView &view, bool toTop) {
    const bool moved = view.current != library.current;
    const bool wasSearching = library.searching;
    library = view;
    nestedName = view.nested ? view.nested : "";
    if (!wasSearching && view.searching) {
        searchQuery.clear();
        if (digitKeys) { digitKeys = false; keypad.change(kLetterKeys, kSearchPrimary); applyLetterWidths(); }
        updateSearchField();
        setKeyboardVisible(true);
    } else if (wasSearching && !view.searching) {
        searchQuery.clear();
        updateSearchField();
        setKeyboardVisible(false);
    }
    const bool tabs = view.playlists || view.queue;
    for (int i = 0; i < 3; ++i) {
        const bool on = i == view.segment;
        setHidden(segments[i], view.nested || view.searching || !tabs || (i == kPlaylists && !view.playlists) || (i == kQueue && !view.queue));
        lv_obj_set_style_bg_color(segments[i], hex(on ? kAccent : kPanel), 0);
        lv_obj_set_style_text_color(segmentTexts[i], hex(on ? kInk : kMuted), 0);
    }
    setHidden(searchButton, view.nested || view.searching || !view.searchable);
    setHidden(searchField, !view.searching);
    setHidden(backButton, !view.nested && !view.searching);
    setHidden(nestedTitle, view.searching || (!view.nested && tabs));
    setText(nestedTitle, view.nested ? nestedName.c_str() : "All songs");
    lv_obj_set_x(nestedTitle, view.nested ? 62 : 12);
    setText(listEmpty, view.count ? "" : view.empty);
    setText(listFooter, view.count ? view.footer : "");
    library.empty = library.footer = "";
    library.nested = nullptr;
    const int height = int(view.count) * kRowH;
    lv_obj_set_y(listSpacer, height > 0 ? height - 1 : 0);
    const int listH = keyboardVisible ? kSearchListH : kListH;
    const int most = LV_MAX(0, height - listH);
    int y = toTop ? 0 : int(lv_obj_get_scroll_y(list));
    if (!view.searching && view.current >= 0 && (toTop || (moved && current != kLibrary))) y = view.current * kRowH - kRowH;
    y = LV_CLAMP(0, y, most);
    for (Row &row : rows) row.index = -1;
    lv_obj_update_layout(list);
    lv_obj_scroll_to_y(list, y, LV_ANIM_OFF);
    refreshRows(true);
}
void setSearchText(const char *text) {
    searchQuery = text ? text : "";
    if (searchQuery.size() > 24) searchQuery.resize(24);
    updateSearchField();
}

void setStorage(const StorageInfo &info) {
    char buffer[96];
    if (info.sdReady && info.totalBytes) {
        const uint64_t free = info.totalBytes > info.usedBytes ? info.totalBytes - info.usedBytes : 0;
        snprintf(buffer, sizeof(buffer), "%.1f GB free", double(free) / 1e9);
        setText(freeLabel, buffer);
        lv_bar_set_value(storageBar, int(info.usedBytes * 1000 / info.totalBytes), LV_ANIM_OFF);
        snprintf(buffer, sizeof(buffer), "%.2f GB used of %.1f GB", double(info.usedBytes) / 1e9, double(info.totalBytes) / 1e9);
        setText(usedLabel, buffer);
    } else {
        setText(freeLabel, "No card");
        lv_bar_set_value(storageBar, 0, LV_ANIM_OFF);
        setText(usedLabel, "microSD unavailable");
    }
    if (!info.note.empty()) setText(usedLabel, info.note.c_str());
    int length = snprintf(buffer, sizeof(buffer), "%u song%s", info.songs, info.songs == 1 ? "" : "s");
    if (info.playlists) snprintf(buffer + length, sizeof(buffer) - length, ", %u playlist%s", info.playlists, info.playlists == 1 ? "" : "s");
    setText(songsLabel, buffer);
}

void setBattery(const BatteryInfo &info) {
    const char *icon = info.powered ? LV_SYMBOL_CHARGE
                     : info.percent > 80 ? LV_SYMBOL_BATTERY_FULL : info.percent > 55 ? LV_SYMBOL_BATTERY_3
                     : info.percent > 30 ? LV_SYMBOL_BATTERY_2 : info.percent > 10 ? LV_SYMBOL_BATTERY_1 : LV_SYMBOL_BATTERY_EMPTY;
    setText(headerBattery, icon);
    lv_obj_set_style_text_color(headerBattery, hex(info.low ? kDanger : info.powered ? kHi : kMuted), 0);
    char buffer[48], time[24];
    snprintf(buffer, sizeof(buffer), "%d%%", info.percent);
    setText(batteryPercent, buffer);
    setText(batteryState, info.full ? "Full" : info.powered ? "Charging" : info.low ? "Low" : "On battery");
    lv_bar_set_value(batteryBar, info.percent * 10, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(batteryBar, hex(info.low ? kDanger : kHi), LV_PART_INDICATOR);
    player::batteryTimeText(time, sizeof(time), info.minutes);
    if (info.full) snprintf(buffer, sizeof(buffer), "Fully charged");
    else snprintf(buffer, sizeof(buffer), "About %s %s", time, info.powered ? "until full" : "left");
    setText(batteryTime, buffer);
}

void setAddHint(const char *t) { setText(addHint, t); }

void setApps(const std::vector<AppItem> &apps) {
    int shown[2]{};
    for (lv_obj_t *grid : appGrids) lv_obj_clean(grid);
    for (size_t i = 0; i < apps.size(); ++i) {
        const int place = shown[apps[i].school]++;
        lv_obj_t *tile = button(appGrids[apps[i].school], 8 + (place & 1) * 114, (place >> 1) * 76, 110, 68, kPanel, kPanelHi, 14, nullptr);
        lv_obj_add_event_cb(tile, [](lv_event_t *e) {
            if (act.openApp) act.openApp(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(uintptr_t(i)));
        lv_obj_t *title = oneLine(tile, apps[i].name, &lv_font_montserrat_14, kInk, 4, 16, 102);
        lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_t *players = oneLine(tile, apps[i].players, &lv_font_montserrat_12, kMuted, 8, 38, 94);
        lv_obj_set_style_text_align(players, LV_TEXT_ALIGN_CENTER, 0);
    }
    for (int group : {0, 1}) {
        if (shown[group]) {
            lv_obj_t *end = box(appGrids[group], 0, (shown[group] + 1) / 2 * 76 - 1, 1, 1, kBody, 0);
            lv_obj_clear_flag(end, LV_OBJ_FLAG_CLICKABLE);
            continue;
        }
        for (int i = 0; i < 4; ++i) box(appGrids[group], 92 + (i & 1) * 30, 44 + (i >> 1) * 30, 26, 26, i == 3 ? kPanelHi : kLcd, 7);
        lv_obj_t *t = text(appGrids[group], group ? "No school apps yet" : "No games yet", &lv_font_montserrat_16, kInk, 10, 116, 220);
        lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
    }
}
void showAppGroup(bool school) {
    for (int i : {0, 1}) {
        const bool on = i == int(school);
        setHidden(appGrids[i], !on);
        lv_obj_set_style_bg_color(appTabs[i], hex(on ? kAccent : kPanel), 0);
        lv_obj_set_style_text_color(appTabTexts[i], hex(on ? kInk : kMuted), 0);
    }
}
lv_obj_t *openAppPage(const char *name) {
    if (appPage) return nullptr;
    appPage = box(lv_scr_act(), 0, 0, kW, kH, kBody, 0);
    lv_obj_add_flag(appPage, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *back = button(appPage, 0, 0, 44, kHeaderH - 1, kBody, kPanelHi, 0, [](lv_event_t *) { if (act.closeApp) act.closeApp(); });
    lv_obj_set_ext_click_area(back, 6);
    centeredText(back, LV_SYMBOL_LEFT, &lv_font_montserrat_16, kHi);
    appTitle = oneLine(appPage, name, &school_font_16, kHi, 50, 4, 184);
    box(appPage, 0, kHeaderH - 1, kW, 1, kLine, 0);
    return box(appPage, 0, kHeaderH, kW, kH - kHeaderH, kBody, 0);
}
void closeAppPage() {
    if (appPage) lv_obj_del_async(appPage);
    appPage = nullptr;
}
void setAppTitle(const char *name) { if (appPage) setText(appTitle, name); }
bool appOpen() { return appPage != nullptr; }

void openItemMenu(const char *title, const char *detail, bool inQueue, bool queue, bool remove) {
    sheetTitle = title;
    sheetDetail = detail;
    lv_obj_t *card = openSheet(inQueue ? 110 : 66 + (queue ? 88 : 0) + (remove ? 44 : 0));
    if (inQueue) {
        sheetButton(card, 60, "Remove from queue", kPanelHi, kLine, menuEvent, uintptr_t(MenuAction::RemoveFromQueue));
        return;
    }
    if (queue) {
        sheetButton(card, 60, "Play next", kPanelHi, kLine, menuEvent, uintptr_t(MenuAction::PlayNext));
        sheetButton(card, 104, "Add to queue", kPanelHi, kLine, menuEvent, uintptr_t(MenuAction::AddToQueue));
    }
    if (remove) sheetButton(card, queue ? 148 : 60, LV_SYMBOL_TRASH "  Delete song", kPanelHi, kLine, confirmDelete, 0);
}
void openPowerMenu() {
    sheetTitle = "Power";
    sheetDetail = "Tap outside to go back";
    lv_obj_t *card = openSheet(198);
    sheetButton(card, 60, "Sleep", kAccent, kAccentDown, powerEvent, uintptr_t(PowerAction::Sleep));
    sheetButton(card, 104, "Power off", kPanelHi, kLine, powerEvent, uintptr_t(PowerAction::Off));
    sheetButton(card, 148, "Restart", kPanelHi, kLine, powerEvent, uintptr_t(PowerAction::Restart));
}
void closeItemMenu() {
    if (sheet) lv_obj_del_async(sheet);
    sheet = nullptr;
}

void openWifi(const char *ssid, const char *password, const char *url) {
    wifiSsid = ssid; wifiPassword = password; wifiUrl = url;
    userPickedQr = false;
    openOverlay("WI-FI 1/2");
    lv_obj_t *panel = box(overlay, 16, 32, 208, 208, 0xFFFFFF, 10);
    qr = lv_qrcode_create(panel, 168, lv_color_black(), lv_color_white());
    lv_obj_center(qr);
    qrLine1 = oneLine(overlay, "", &lv_font_montserrat_14, kInk, 12, 246, 216);
    qrLine2 = oneLine(overlay, "", &lv_font_montserrat_12, kMuted, 12, 264, 216);
    qrToggle = pillButton(overlay, "Page code", 12, 282, 104, false, [](lv_event_t *) {
        userPickedQr = true;
        showWifiPage(!wifiPage);
    });
    pillButton(overlay, "Done", 124, 282, 104, true, [](lv_event_t *) { if (act.overlayDone) act.overlayDone(); });
    showWifiPage(false);
}
void showWifiPage(bool pageCode) {
    if (!qr) return;
    wifiPage = pageCode;
    const std::string data = pageCode ? wifiUrl : player::wifiQrPayload(wifiSsid, wifiPassword);
    lv_qrcode_update(qr, data.data(), data.size());
    setText(overlayTitle, pageCode ? "WI-FI 2/2" : "WI-FI 1/2");
    if (pageCode) {
        setText(qrLine1, ("Open " + wifiUrl).c_str());
        setText(qrLine2, "Won't load? Turn off mobile data.");
    } else {
        setText(qrLine1, ("Join  " + wifiSsid).c_str());
        setText(qrLine2, ("Password  " + wifiPassword).c_str());
    }
    setText(qrToggle, pageCode ? "Wi-Fi code" : "Page code");
}
void stationJoined() {
    if (qr && !wifiPage && !userPickedQr) showWifiPage(true);
}
void setWifiStatus(const char *line, const char *corner) {
    if (!overlay) return;
    if (wifiPage && line && line[0]) setText(qrLine2, line);
    setText(overlayCorner, corner);
}

void openUsb() {
    openOverlay("USB DRIVE");
    lv_obj_t *badge = box(overlay, 92, 40, 56, 56, kLcd, 28);
    centeredText(badge, LV_SYMBOL_USB, &lv_font_montserrat_28, kLcdInk);
    const char *steps[] = {"Plug into a Mac or PC with USB-C.", "Copy MP3s into the Music folder.",
                           "Eject it on the computer.\nThe player restarts."};
    for (int i = 0; i < 3; ++i) {
        const int y = 106 + i * 40;
        lv_obj_t *n = box(overlay, 14, y + 2, 22, 22, kPanelHi, 11);
        char digit[2] = {char('1' + i), 0};
        centeredText(n, digit, &lv_font_unscii_8, kHi);
        text(overlay, steps[i], &lv_font_montserrat_14, kInk, 46, y, 182);
    }
    text(overlay, "Didn't restart? Tap Added music.", &lv_font_montserrat_12, kMuted, 14, 224, 212);
    usbStatus = text(overlay, "Starting USB...", &lv_font_montserrat_12, kHi, 14, 246, 212, LV_LABEL_LONG_DOT);
    lv_obj_set_height(usbStatus, 30);
    pillButton(overlay, "Added music", 98, 282, 130, true, [](lv_event_t *) { if (act.musicAdded) act.musicAdded(); });
    pillButton(overlay, "Cancel", 12, 282, 80, false, [](lv_event_t *) { if (act.overlayDone) act.overlayDone(); });
}
void setUsbStatus(const char *t) { if (usbStatus) setText(usbStatus, t); }

void openNotice(const char *title, const char *body, const char *detail, const char *sub) {
    closeItemMenu();
    openOverlay("");
    const bool hasDetail = detail && detail[0];
    const bool hasSub = sub && sub[0];
    if (!hasDetail && !hasSub) {
        lv_obj_t *t = text(overlay, title, &lv_font_montserrat_28, kInk, 10, 118, 220);
        lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
        t = text(overlay, body, &lv_font_montserrat_14, kMuted, 20, 162, 200);
        lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
        return;
    }
    lv_obj_t *t = text(overlay, title, &lv_font_montserrat_28, kInk, 10, 78, 220);
    lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
    int y = 122;
    if (hasDetail) {
        t = text(overlay, detail, &lv_font_montserrat_20, kHi, 20, y, 200);
        lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
        y += 36;
    }
    if (hasSub) {
        t = text(overlay, sub, &lv_font_montserrat_14, kInk, 18, y, 204, LV_LABEL_LONG_DOT);
        lv_obj_set_height(t, 38);
        lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
    }
    t = text(overlay, body, &lv_font_montserrat_14, kMuted, 20, 236, 200);
    lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
}

void closeOverlay() {
    if (overlay) lv_obj_del(overlay);
    overlay = qr = qrLine1 = qrLine2 = overlayCorner = overlayTitle = qrToggle = usbStatus = nullptr;
    lv_obj_invalidate(lv_scr_act());
}

}
