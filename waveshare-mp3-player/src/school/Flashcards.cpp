#include "CardsCore.h"
#include "Kit.h"
#include "games/Swipe.h"
#include <stdio.h>
#include <string.h>

namespace {

using namespace school::cards;

enum class View : uint8_t { List, DeckPage, Card, RoundDone };

constexpr int kCardX = 10;
constexpr int kCardY = 28;
constexpr int kCardW = 220;
constexpr int kCardH = 206;
constexpr int kCardPad = 12;
constexpr int kTextW = kCardW - kCardPad * 2;
constexpr int kTextH = kCardH - kCardPad * 2;
constexpr size_t kDecksPerPage = 12;

lv_obj_t *root = nullptr;
school::Screen screen;
View view = View::List;

std::vector<DeckSummary> decks;
size_t listPage = 0;
int currentDeckIndex = -1;
std::string currentDeckName;
Deck deck;
Round round;

bool shuffleOn = false;
bool showBackFirst = false;
bool confirmReset = false;

lv_obj_t *posLabel = nullptr;
lv_obj_t *tagBox = nullptr;
lv_obj_t *tagLabel = nullptr;
lv_obj_t *cardBox = nullptr;
lv_obj_t *cardLabel = nullptr;
lv_obj_t *hintLabel = nullptr;
lv_obj_t *againBtn = nullptr;
lv_obj_t *gotItBtn = nullptr;

games::Swipe cardSwipe{false};
lv_point_t cardPressPt{0, 0};
bool cardMoved = false;
bool cardSwiped = false;

lv_color_t hex(uint32_t c) { return lv_color_hex(c); }

void setTitle(const char *title) {
    if (games::host.setTitle) games::host.setTitle(title);
}

void forgetCardWidgets() {
    posLabel = nullptr;
    tagBox = nullptr;
    tagLabel = nullptr;
    cardBox = nullptr;
    cardLabel = nullptr;
    hintLabel = nullptr;
    againBtn = nullptr;
    gotItBtn = nullptr;
    cardSwipe.cancel();
    cardMoved = false;
    cardSwiped = false;
}

std::string cardsSummaryText(size_t total, size_t known) {
    char buf[48];
    snprintf(buf, sizeof(buf), "%u %s, %u known", unsigned(total), total == 1 ? "card" : "cards", unsigned(known));
    return std::string(buf);
}

void syncCurrentSummary() {
    if (currentDeckIndex >= 0 && size_t(currentDeckIndex) < decks.size()) {
        decks[size_t(currentDeckIndex)].total = uint16_t(deck.count());
        decks[size_t(currentDeckIndex)].known = uint16_t(deck.knownCount());
    }
}

void saveProgressIfDirty() {
    if (!deck.progressDirty || currentDeckName.empty()) return;
    if (games::host.writeFile) {
        if (games::host.writeFile(progressPath(currentDeckName).c_str(), deck.serializeProgress())) {
            deck.progressDirty = false;
        }
    }
    syncCurrentSummary();
}

void scanDecks() {
    decks.clear();
    if (!games::host.listFiles) return;
    const auto names = filterDeckNames(games::host.listFiles(kDecksDir));
    decks.reserve(names.size());
    std::string raw;
    std::string prog;
    for (const auto &name : names) {
        raw.clear();
        prog.clear();
        if (games::host.readFile) {
            games::host.readFile(deckPath(name).c_str(), raw, kMaxDeckBytes);
            games::host.readFile(progressPath(name).c_str(), prog, kMaxProgressBytes);
        }
        decks.push_back(summarizeDeck(name, raw, prog));
    }
}

void openDeckList();
void openDeckPage();
void openCardScreen();
void openRoundDone();

void loadDeckAt(int index) {
    if (index < 0 || size_t(index) >= decks.size()) return;
    currentDeckIndex = index;
    currentDeckName = decks[size_t(index)].name;
    std::string raw;
    if (games::host.readFile && games::host.readFile(deckPath(currentDeckName).c_str(), raw, kMaxDeckBytes)) {
        deck.loadFromString(std::move(raw));
    } else {
        deck.clear();
    }
    std::string prog;
    if (games::host.readFile && games::host.readFile(progressPath(currentDeckName).c_str(), prog, kMaxProgressBytes)) {
        deck.applyProgress(prog);
    }
    syncCurrentSummary();
    confirmReset = false;
    openDeckPage();
}

void onListItemChosen(int localIndex) {
    loadDeckAt(int(listPage * kDecksPerPage) + localIndex);
}

void onPrevPage(lv_event_t *) {
    if (listPage > 0) {
        --listPage;
        openDeckList();
    }
}

void onNextPage(lv_event_t *) {
    const size_t totalPages = (decks.size() + kDecksPerPage - 1) / kDecksPerPage;
    if (listPage + 1 < totalPages) {
        ++listPage;
        openDeckList();
    }
}

void openDeckList() {
    forgetCardWidgets();
    view = View::List;
    confirmReset = false;
    setTitle("Flashcards");
    if (decks.empty()) {
        lv_obj_t *page = screen.open(root, false);
        lv_obj_t *box = school::panel(page, 14, 72, school::kWidth - 28, 124, ui::theme.panel, 12);
        lv_obj_set_style_border_width(box, 1, 0);
        lv_obj_set_style_border_color(box, hex(ui::theme.line), 0);
        lv_obj_t *msg = school::text(box, 14, 24, school::kWidth - 56,
                                     "No decks yet. Make one in the Mac app, then plug in the player.",
                                     &school_font_14, school::Ink::Muted, LV_TEXT_ALIGN_CENTER);
        lv_obj_center(msg);
        return;
    }

    if (decks.size() <= kDecksPerPage) {
        listPage = 0;
        lv_obj_t *page = screen.open(root, true);
        std::vector<school::MenuItem> items;
        items.reserve(decks.size());
        for (const auto &d : decks) {
            items.push_back({d.name, cardsSummaryText(d.total, d.known)});
        }
        school::menu(page, 8, items, loadDeckAt);
        return;
    }

    const size_t totalPages = (decks.size() + kDecksPerPage - 1) / kDecksPerPage;
    if (listPage >= totalPages) listPage = totalPages - 1;
    const size_t start = listPage * kDecksPerPage;
    const size_t end = start + kDecksPerPage < decks.size() ? start + kDecksPerPage : decks.size();

    lv_obj_t *page = screen.open(root, false);
    lv_obj_t *listArea = school::panel(page, 0, 0, school::kWidth, school::kHeight - 44, ui::theme.body);
    lv_obj_add_flag(listArea, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(listArea, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(listArea, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_style_width(listArea, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(listArea, hex(ui::theme.hi), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(listArea, LV_OPA_60, LV_PART_SCROLLBAR);

    std::vector<school::MenuItem> items;
    items.reserve(end - start);
    for (size_t i = start; i < end; ++i) {
        items.push_back({decks[i].name, cardsSummaryText(decks[i].total, decks[i].known)});
    }
    school::menu(listArea, 8, items, onListItemChosen);

    school::panel(page, 0, school::kHeight - 44, school::kWidth, 1, ui::theme.line);
    if (listPage > 0) {
        school::button(page, 10, school::kHeight - 38, 68, 32, "Prev", onPrevPage, nullptr, false);
    } else {
        lv_obj_t *p = school::panel(page, 10, school::kHeight - 38, 68, 32, ui::theme.panel, 10);
        lv_obj_t *l = school::text(p, 0, 0, 62, "Prev", &school_font_14, school::Ink::Muted, LV_TEXT_ALIGN_CENTER);
        lv_obj_center(l);
    }

    char pgBuf[24];
    snprintf(pgBuf, sizeof(pgBuf), "%u / %u", unsigned(listPage + 1), unsigned(totalPages));
    school::text(page, 82, school::kHeight - 29, 76, pgBuf, &school_font_12, school::Ink::Muted, LV_TEXT_ALIGN_CENTER);

    if (listPage + 1 < totalPages) {
        school::button(page, 162, school::kHeight - 38, 68, 32, "Next", onNextPage, nullptr, false);
    } else {
        lv_obj_t *n = school::panel(page, 162, school::kHeight - 38, 68, 32, ui::theme.panel, 10);
        lv_obj_t *l = school::text(n, 0, 0, 62, "Next", &school_font_14, school::Ink::Muted, LV_TEXT_ALIGN_CENTER);
        lv_obj_center(l);
    }
}

void onStartStudy(lv_event_t *) {
    if (deck.unknownCount() == 0) return;
    round.start(deck, false, shuffleOn, showBackFirst, games::host.random);
    if (!round.empty()) openCardScreen();
}

void onStartStudyAll(lv_event_t *) {
    if (deck.count() == 0) return;
    round.start(deck, true, shuffleOn, showBackFirst, games::host.random);
    if (!round.empty()) openCardScreen();
}

void onToggleShuffle(lv_event_t *) {
    shuffleOn = !shuffleOn;
    openDeckPage();
}

void onToggleBackFirst(lv_event_t *) {
    showBackFirst = !showBackFirst;
    openDeckPage();
}

void onAskReset(lv_event_t *) {
    if (deck.knownCount() == 0) return;
    confirmReset = true;
    openDeckPage();
}

void onCancelReset(lv_event_t *) {
    confirmReset = false;
    openDeckPage();
}

void onConfirmReset(lv_event_t *) {
    deck.resetProgress();
    syncCurrentSummary();
    confirmReset = false;
    openDeckPage();
}

lv_obj_t *toggleRow(lv_obj_t *parent, int y, const char *label, bool on, lv_event_cb_t cb) {
    lv_obj_t *row = school::panel(parent, 10, y, 220, 36, ui::theme.panel, 10);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(row, hex(ui::theme.panelHi), LV_STATE_PRESSED);
    lv_obj_add_event_cb(row, cb, LV_EVENT_CLICKED, nullptr);
    school::text(row, 12, 10, 152, label, &school_font_14, school::Ink::Normal);
    school::text(row, 166, 10, 42, on ? "On" : "Off", &school_font_14,
                 on ? school::Ink::High : school::Ink::Muted, LV_TEXT_ALIGN_RIGHT);
    return row;
}

void openDeckPage() {
    forgetCardWidgets();
    view = View::DeckPage;
    setTitle(currentDeckName.c_str());
    lv_obj_t *page = screen.open(root, false);

    const size_t total = deck.count();
    const size_t known = deck.knownCount();
    const bool hasUnknown = total > known;

    lv_obj_t *summary = school::panel(page, 10, 8, 220, 46, ui::theme.panel, 10);
    school::text(summary, 12, 8, 196, cardsSummaryText(total, known).c_str(), &school_font_14, school::Ink::Normal);
    lv_obj_t *track = school::panel(summary, 12, 32, 196, 5, ui::theme.line, 3);
    if (total > 0 && known > 0) {
        const int fillW = int((known * 196u) / total);
        school::panel(track, 0, 0, fillW < 5 ? 5 : fillW, 5, ui::theme.accent, 3);
    }

    if (total == 0) {
        school::text(page, 16, 104, 208, "This deck has no cards.", &school_font_14, school::Ink::Muted,
                     LV_TEXT_ALIGN_CENTER);
        return;
    }

    if (confirmReset) {
        lv_obj_t *box = school::panel(page, 10, 68, 220, 148, ui::theme.panel, 12);
        lv_obj_set_style_border_width(box, 1, 0);
        lv_obj_set_style_border_color(box, hex(ui::theme.danger), 0);
        school::text(box, 12, 14, 196, "Reset progress?", &school_font_16, school::Ink::Normal, LV_TEXT_ALIGN_CENTER);
        school::text(box, 12, 42, 196, "Known cards in this deck will be marked as new.", &school_font_12,
                     school::Ink::Muted, LV_TEXT_ALIGN_CENTER);
        school::button(box, 12, 96, 92, 38, "Cancel", onCancelReset, nullptr, false);
        lv_obj_t *resetBtn = school::button(box, 116, 96, 92, 38, "Reset", onConfirmReset, nullptr, true);
        lv_obj_set_style_bg_color(resetBtn, hex(ui::theme.danger), 0);
        lv_obj_set_style_bg_color(resetBtn, hex(ui::theme.danger), LV_STATE_PRESSED);
        return;
    }

    if (hasUnknown) {
        school::button(page, 10, 62, 220, 38, "Study", onStartStudy, nullptr, true);
    } else {
        lv_obj_t *disabled = school::panel(page, 10, 62, 220, 38, ui::theme.panel, 10);
        lv_obj_t *lbl = school::text(disabled, 0, 0, 210, "Study (all known)", &school_font_14, school::Ink::Muted,
                                     LV_TEXT_ALIGN_CENTER);
        lv_obj_center(lbl);
    }

    school::button(page, 10, 106, 220, 38, "Study all", onStartStudyAll, nullptr, !hasUnknown);
    toggleRow(page, 152, "Shuffle", shuffleOn, onToggleShuffle);
    toggleRow(page, 194, "Show back first", showBackFirst, onToggleBackFirst);

    lv_obj_t *resetRow = school::panel(page, 10, 240, 220, 38, ui::theme.panel, 10);
    if (known > 0) {
        lv_obj_add_flag(resetRow, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(resetRow, hex(ui::theme.panelHi), LV_STATE_PRESSED);
        lv_obj_add_event_cb(resetRow, onAskReset, LV_EVENT_CLICKED, nullptr);
    }
    lv_obj_t *resetLbl = school::text(resetRow, 0, 0, 210, "Reset progress", &school_font_14,
                                      known > 0 ? school::Ink::Danger : school::Ink::Muted, LV_TEXT_ALIGN_CENTER);
    lv_obj_center(resetLbl);
}

void setHidden(lv_obj_t *obj, bool hide) {
    if (!obj) return;
    if (hide) lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

void updateCardView() {
    if (!cardBox || !cardLabel || round.empty()) return;
    const uint16_t idx = round.currentCard();
    const bool back = round.showingBack();
    const char *txt = back ? deck.back(idx) : deck.front(idx);

    char posBuf[24];
    snprintf(posBuf, sizeof(posBuf), "%u of %u", unsigned(round.position()), unsigned(round.total));
    school::setText(posLabel, posBuf);
    school::setText(tagLabel, back ? "Back" : "Front");
    lv_obj_set_style_bg_color(tagBox, hex(back ? ui::theme.accent : ui::theme.panelHi), 0);
    lv_obj_set_style_bg_color(cardBox, hex(back ? ui::theme.panelHi : ui::theme.panel), 0);
    lv_obj_set_style_border_color(cardBox, hex(back ? ui::theme.accent : ui::theme.line), 0);

    static const lv_font_t *const kFonts[] = {&school_font_20, &school_font_16, &school_font_14, &school_font_12};
    const lv_font_t *chosen = &school_font_12;
    lv_point_t sz{0, 0};
    bool fits = false;
    for (const lv_font_t *f : kFonts) {
        lv_txt_get_size(&sz, txt, f, 0, 0, kTextW, LV_TEXT_FLAG_NONE);
        if (sz.y <= kTextH) {
            chosen = f;
            fits = true;
            break;
        }
    }

    lv_obj_set_style_text_font(cardLabel, chosen, 0);
    lv_obj_set_style_text_align(cardLabel, fits ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_width(cardLabel, kTextW);
    lv_label_set_text(cardLabel, txt);

    lv_obj_scroll_to(cardBox, 0, 0, LV_ANIM_OFF);
    if (fits) {
        lv_obj_clear_flag(cardBox, LV_OBJ_FLAG_SCROLLABLE);
        int y = (kCardH - int(sz.y)) / 2;
        if (y < kCardPad) y = kCardPad;
        lv_obj_set_pos(cardLabel, kCardPad, y);
        lv_obj_set_style_pad_bottom(cardBox, 0, 0);
    } else {
        lv_obj_add_flag(cardBox, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(cardBox, LV_DIR_VER);
        lv_obj_set_pos(cardLabel, kCardPad, kCardPad);
        lv_obj_set_style_pad_bottom(cardBox, kCardPad, 0);
    }

    setHidden(hintLabel, round.flipped);
    setHidden(againBtn, !round.flipped);
    setHidden(gotItBtn, !round.flipped);
}

void finishGrade() {
    if (round.empty()) {
        saveProgressIfDirty();
        syncCurrentSummary();
        openRoundDone();
    } else {
        updateCardView();
    }
}

void applyAgain() {
    if (round.empty()) return;
    round.gradeAgain(deck);
    finishGrade();
}

void applyGotIt() {
    if (round.empty()) return;
    round.gradeGotIt(deck);
    finishGrade();
}

void onAgainClick(lv_event_t *) { applyAgain(); }

void onGotItClick(lv_event_t *) { applyGotIt(); }

void onCardTouch(lv_event_t *e) {
    const lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *in = lv_indev_get_act();
    if (!in) return;
    lv_point_t pt{};
    lv_indev_get_point(in, &pt);

    if (code == LV_EVENT_PRESSED) {
        cardPressPt = pt;
        cardMoved = false;
        cardSwiped = false;
        cardSwipe.press(int(pt.x), int(pt.y));
        return;
    }
    if (code == LV_EVENT_PRESS_LOST) {
        cardSwipe.cancel();
        return;
    }
    if (code == LV_EVENT_PRESSING) {
        if (games::Swipe::absInt(int(pt.x) - int(cardPressPt.x)) > 6 ||
            games::Swipe::absInt(int(pt.y) - int(cardPressPt.y)) > 6) {
            cardMoved = true;
        }
        const auto d = cardSwipe.move(int(pt.x), int(pt.y));
        if (round.flipped && (d == games::Swipe::Dir::Left || d == games::Swipe::Dir::Right)) {
            cardSwiped = true;
            if (d == games::Swipe::Dir::Left) applyAgain();
            else applyGotIt();
        }
        return;
    }
    if (code == LV_EVENT_RELEASED) {
        if (cardSwiped) {
            cardSwiped = false;
            return;
        }
        const auto d = cardSwipe.release(int(pt.x), int(pt.y));
        if (round.flipped && (d == games::Swipe::Dir::Left || d == games::Swipe::Dir::Right)) {
            if (d == games::Swipe::Dir::Left) applyAgain();
            else applyGotIt();
            return;
        }
        if (!cardMoved) {
            round.flip();
            updateCardView();
        }
    }
}

void openCardScreen() {
    forgetCardWidgets();
    view = View::Card;
    setTitle(currentDeckName.c_str());
    lv_obj_t *page = screen.open(root, false);

    posLabel = school::text(page, 12, 6, 130, "", &school_font_12, school::Ink::Muted);
    tagBox = school::panel(page, 174, 4, 56, 20, ui::theme.panelHi, 6);
    tagLabel = school::text(tagBox, 0, 2, 56, "", &school_font_12, school::Ink::Normal, LV_TEXT_ALIGN_CENTER);

    cardBox = school::panel(page, kCardX, kCardY, kCardW, kCardH, ui::theme.panel, 12);
    lv_obj_add_flag(cardBox, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_border_width(cardBox, 1, 0);
    lv_obj_set_style_border_color(cardBox, hex(ui::theme.line), 0);
    lv_obj_set_scrollbar_mode(cardBox, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_style_width(cardBox, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(cardBox, hex(ui::theme.hi), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(cardBox, LV_OPA_60, LV_PART_SCROLLBAR);
    lv_obj_add_event_cb(cardBox, onCardTouch, LV_EVENT_PRESSED, nullptr);
    lv_obj_add_event_cb(cardBox, onCardTouch, LV_EVENT_PRESSING, nullptr);
    lv_obj_add_event_cb(cardBox, onCardTouch, LV_EVENT_RELEASED, nullptr);
    lv_obj_add_event_cb(cardBox, onCardTouch, LV_EVENT_PRESS_LOST, nullptr);

    cardLabel = school::text(cardBox, kCardPad, kCardPad, kTextW, "", &school_font_14, school::Ink::Normal,
                             LV_TEXT_ALIGN_CENTER);
    lv_obj_clear_flag(cardLabel, LV_OBJ_FLAG_CLICKABLE);

    hintLabel = school::text(page, 10, 254, 220, "Tap card to flip", &school_font_12, school::Ink::Muted,
                             LV_TEXT_ALIGN_CENTER);
    againBtn = school::button(page, 10, 242, 106, 42, "Again", onAgainClick, nullptr, false);
    gotItBtn = school::button(page, 124, 242, 106, 42, "Got it", onGotItClick, nullptr, true);

    updateCardView();
}

void onStudyMissed(lv_event_t *) {
    if (round.missed.empty()) return;
    std::vector<uint16_t> missed = round.missed;
    round.startWithIndices(deck, std::move(missed), shuffleOn, showBackFirst, games::host.random);
    if (!round.empty()) openCardScreen();
}

void onRoundDoneBack(lv_event_t *) {
    openDeckPage();
}

void openRoundDone() {
    forgetCardWidgets();
    view = View::RoundDone;
    setTitle(currentDeckName.c_str());
    lv_obj_t *page = screen.open(root, false);

    lv_obj_t *box = school::panel(page, 10, 18, 220, 114, ui::theme.panel, 12);
    lv_obj_set_style_border_width(box, 1, 0);
    lv_obj_set_style_border_color(box, hex(ui::theme.line), 0);
    school::text(box, 10, 14, 200, "Round complete", &school_font_14, school::Ink::High, LV_TEXT_ALIGN_CENTER);

    char scoreBuf[40];
    snprintf(scoreBuf, sizeof(scoreBuf), "%u of %u first try", unsigned(round.firstTry), unsigned(round.total));
    school::text(box, 10, 44, 200, scoreBuf, &school_font_20, school::Ink::Normal, LV_TEXT_ALIGN_CENTER);

    char subBuf[48];
    if (round.missed.empty()) {
        snprintf(subBuf, sizeof(subBuf), "Nice work.");
    } else {
        snprintf(subBuf, sizeof(subBuf), "%u missed in this round", unsigned(round.missed.size()));
    }
    school::text(box, 10, 82, 200, subBuf, &school_font_12, school::Ink::Muted, LV_TEXT_ALIGN_CENTER);

    if (!round.missed.empty()) {
        school::button(page, 10, 150, 220, 40, "Study missed", onStudyMissed, nullptr, true);
        school::button(page, 10, 198, 220, 40, "Done", onRoundDoneBack, nullptr, false);
    } else {
        school::button(page, 10, 150, 220, 40, "Done", onRoundDoneBack, nullptr, true);
    }
}

void open(lv_obj_t *parent) {
    root = parent;
    screen.forget();
    forgetCardWidgets();
    deck.clear();
    round.clear();
    listPage = 0;
    currentDeckIndex = -1;
    currentDeckName.clear();
    confirmReset = false;
    scanDecks();
    openDeckList();
}

void close() {
    saveProgressIfDirty();
    screen.forget();
    forgetCardWidgets();
    root = nullptr;
    deck.clear();
    round.clear();
    decks.clear();
    decks.shrink_to_fit();
    listPage = 0;
    currentDeckIndex = -1;
    currentDeckName.clear();
    confirmReset = false;
    view = View::List;
}

bool back() {
    if (view == View::Card || view == View::RoundDone) {
        openDeckPage();
        return true;
    }
    if (view == View::DeckPage) {
        if (confirmReset) {
            confirmReset = false;
            openDeckPage();
            return true;
        }
        saveProgressIfDirty();
        deck.clear();
        round.clear();
        currentDeckIndex = -1;
        currentDeckName.clear();
        openDeckList();
        return true;
    }
    return false;
}

}

namespace games {
extern const App kCardsApp{"cards", "Flashcards", "Study decks", open, close, true, back};
}
