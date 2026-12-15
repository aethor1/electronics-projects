#include "CardsCore.h"
#include "Kit.h"
#include "games/Swipe.h"
#include <stdio.h>
#include <string.h>

namespace {

using namespace school::cards;

enum class View : uint8_t { List, DeckPage, Card, RoundDone, Edit };
enum class EditStep : uint8_t { Name, Front, Back };
enum class KeyMode : uint8_t { Lower, Upper, Symbols };
enum class SaveCardResult : uint8_t { Ok, BlankFront, ReadFailed, TooBig, WriteFailed };

constexpr int kCardX = 10;
constexpr int kCardY = 28;
constexpr int kCardW = 220;
constexpr int kCardH = 206;
constexpr int kCardPad = 12;
constexpr int kTextW = kCardW - kCardPad * 2;
constexpr int kTextH = kCardH - kCardPad * 2;
constexpr int kEditorKeypadHeight = 160;
constexpr size_t kDecksPerPage = 12;
constexpr const char *kNameAcceptedChars =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_'()&";

const char *const kLowerCardKeys[] = {
    "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
    "a", "s", "d", "f", "g", "h", "j", "k", "l", "\n",
    LV_SYMBOL_UP, "z", "x", "c", "v", "b", "n", "m", LV_SYMBOL_BACKSPACE, "\n",
    "123", ",", "space", ".", LV_SYMBOL_NEW_LINE, ""};

const char *const kUpperCardKeys[] = {
    "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
    "A", "S", "D", "F", "G", "H", "J", "K", "L", "\n",
    LV_SYMBOL_UP, "Z", "X", "C", "V", "B", "N", "M", LV_SYMBOL_BACKSPACE, "\n",
    "123", ",", "space", ".", LV_SYMBOL_NEW_LINE, ""};

const char *const kSymCardKeys[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "-", "/", ":", ";", "(", ")", "&", "@", "\"", "\n",
    "+", "=", "?", "!", "'", "×", "÷", "_", "\n",
    "√", "π", "θ", "²", "³", "°", LV_SYMBOL_BACKSPACE, "\n",
    "abc", ",", "space", ".", LV_SYMBOL_NEW_LINE, ""};

const char *const kLowerNameKeys[] = {
    "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
    "a", "s", "d", "f", "g", "h", "j", "k", "l", "\n",
    LV_SYMBOL_UP, "z", "x", "c", "v", "b", "n", "m", LV_SYMBOL_BACKSPACE, "\n",
    "123", "-", "space", "_", ""};

const char *const kUpperNameKeys[] = {
    "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
    "A", "S", "D", "F", "G", "H", "J", "K", "L", "\n",
    LV_SYMBOL_UP, "Z", "X", "C", "V", "B", "N", "M", LV_SYMBOL_BACKSPACE, "\n",
    "123", "-", "space", "_", ""};

const char *const kSymNameKeys[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "-", "_", "'", "(", ")", "&", LV_SYMBOL_BACKSPACE, "\n",
    "abc", "space", ""};

const char *const kShiftPrimary[] = {LV_SYMBOL_UP, ""};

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

EditStep editStep = EditStep::Name;
KeyMode keyMode = KeyMode::Upper;
std::string draftName;
std::string draftFront;
std::string draftBack;

lv_obj_t *posLabel = nullptr;
lv_obj_t *tagBox = nullptr;
lv_obj_t *tagLabel = nullptr;
lv_obj_t *cardBox = nullptr;
lv_obj_t *cardLabel = nullptr;
lv_obj_t *hintLabel = nullptr;
lv_obj_t *againBtn = nullptr;
lv_obj_t *gotItBtn = nullptr;
lv_obj_t *editArea = nullptr;
lv_obj_t *editMsg = nullptr;
school::Keypad keypad;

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
    editArea = nullptr;
    editMsg = nullptr;
    keypad.forget();
    cardSwipe.cancel();
    cardMoved = false;
    cardSwiped = false;
}

void clearDrafts() {
    draftName.clear();
    draftFront.clear();
    draftBack.clear();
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
void openEditScreen();

void loadDeckAt(int index) {
    if (index < 0 || size_t(index) >= decks.size()) return;
    if (decks[size_t(index)].name != currentDeckName) clearDrafts();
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

void onNewDeck(lv_event_t *) {
    if (decks.size() >= kMaxDecks) return;
    clearDrafts();
    editStep = EditStep::Name;
    openEditScreen();
}

void onAddCard(lv_event_t *) {
    if (deck.count() >= kMaxCards) return;
    editStep = EditStep::Front;
    openEditScreen();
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
        lv_obj_t *box = school::panel(page, 14, 54, school::kWidth - 28, 98, ui::theme.panel, 12);
        lv_obj_set_style_border_width(box, 1, 0);
        lv_obj_set_style_border_color(box, hex(ui::theme.line), 0);
        lv_obj_t *msg = school::text(box, 14, 20, school::kWidth - 56,
                                     "No decks yet. Make one here or in the Mac app.",
                                     &school_font_14, school::Ink::Muted, LV_TEXT_ALIGN_CENTER);
        lv_obj_center(msg);
        school::button(page, 14, 166, school::kWidth - 28, 40, "New deck", onNewDeck, nullptr, true);
        return;
    }

    if (decks.size() <= kDecksPerPage) {
        listPage = 0;
        lv_obj_t *page = screen.open(root, true);
        school::button(page, 8, 8, school::kWidth - 16, 36, "New deck", onNewDeck, nullptr, false);
        std::vector<school::MenuItem> items;
        items.reserve(decks.size());
        for (const auto &d : decks) {
            items.push_back({d.name, cardsSummaryText(d.total, d.known)});
        }
        school::menu(page, 52, items, loadDeckAt);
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

    int menuY = 52;
    if (decks.size() >= kMaxDecks) {
        school::text(listArea, 10, 12, school::kWidth - 20, "60 decks is the limit.",
                     &school_font_12, school::Ink::Muted, LV_TEXT_ALIGN_CENTER);
        menuY = 34;
    } else {
        school::button(listArea, 8, 8, school::kWidth - 16, 36, "New deck", onNewDeck, nullptr, false);
    }

    std::vector<school::MenuItem> items;
    items.reserve(end - start);
    for (size_t i = start; i < end; ++i) {
        items.push_back({decks[i].name, cardsSummaryText(decks[i].total, decks[i].known)});
    }
    school::menu(listArea, menuY, items, onListItemChosen);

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
        school::text(page, 16, 94, 208, "This deck has no cards.", &school_font_14, school::Ink::Muted,
                     LV_TEXT_ALIGN_CENTER);
        school::button(page, 10, 134, 220, 40, "Add card", onAddCard, nullptr, true);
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
        school::button(page, 10, 62, 106, 38, "Study", onStartStudy, nullptr, true);
    } else {
        lv_obj_t *disabled = school::panel(page, 10, 62, 106, 38, ui::theme.panel, 10);
        lv_obj_t *lbl = school::text(disabled, 0, 0, 100, "All known", &school_font_14, school::Ink::Muted,
                                     LV_TEXT_ALIGN_CENTER);
        lv_obj_center(lbl);
    }

    school::button(page, 124, 62, 106, 38, "Study all", onStartStudyAll, nullptr, !hasUnknown);

    if (total < kMaxCards) {
        school::button(page, 10, 106, 220, 38, "Add card", onAddCard, nullptr, false);
    } else {
        lv_obj_t *disabled = school::panel(page, 10, 106, 220, 38, ui::theme.panel, 10);
        lv_obj_t *lbl = school::text(disabled, 0, 0, 210, "500 cards is the limit", &school_font_14, school::Ink::Muted,
                                     LV_TEXT_ALIGN_CENTER);
        lv_obj_center(lbl);
    }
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

SaveCardResult saveCardToDisk(const std::string &front, const std::string &back) {
    if (currentDeckName.empty()) return SaveCardResult::ReadFailed;
    if (isBlankSide(front)) return SaveCardResult::BlankFront;
    std::string raw;
    if (!games::host.readFile || !games::host.readFile(deckPath(currentDeckName).c_str(), raw, kMaxDeckBytes)) {
        return SaveCardResult::ReadFailed;
    }
    if (!appendCard(raw, front, back)) return SaveCardResult::TooBig;
    if (!games::host.writeFile || !games::host.writeFile(deckPath(currentDeckName).c_str(), raw)) {
        return SaveCardResult::WriteFailed;
    }
    return SaveCardResult::Ok;
}

const char *editHintText() {
    if (editStep == EditStep::Name) return "Letters, numbers, spaces";
    if (editStep == EditStep::Front) return "Question or prompt";
    return "Optional, can be blank";
}

void setEditMessage(const char *msg, bool error) {
    if (!editMsg) return;
    school::setText(editMsg, msg);
    lv_obj_set_style_text_color(editMsg, school::color(error ? school::Ink::Danger : school::Ink::Muted), 0);
}

const char *const *currentKeypadMap() {
    const bool isName = editStep == EditStep::Name;
    if (keyMode == KeyMode::Upper) return isName ? kUpperNameKeys : kUpperCardKeys;
    if (keyMode == KeyMode::Symbols) return isName ? kSymNameKeys : kSymCardKeys;
    return isName ? kLowerNameKeys : kLowerCardKeys;
}

void applyKeypadMode() {
    keypad.change(currentKeypadMap(), keyMode == KeyMode::Upper ? kShiftPrimary : nullptr);
}

void onEditKey(const char *key) {
    if (!editArea || !key) return;
    setEditMessage(editHintText(), false);
    if (!strcmp(key, LV_SYMBOL_UP)) {
        keyMode = (keyMode == KeyMode::Upper) ? KeyMode::Lower : KeyMode::Upper;
        applyKeypadMode();
        return;
    }
    if (!strcmp(key, "123")) {
        keyMode = KeyMode::Symbols;
        applyKeypadMode();
        return;
    }
    if (!strcmp(key, "abc")) {
        keyMode = KeyMode::Lower;
        applyKeypadMode();
        return;
    }
    if (!strcmp(key, LV_SYMBOL_BACKSPACE)) {
        lv_textarea_del_char(editArea);
        return;
    }
    const bool isNewline = !strcmp(key, LV_SYMBOL_NEW_LINE);
    if (isNewline && editStep == EditStep::Name) return;
    const char *insert = !strcmp(key, "space") ? " " : isNewline ? "\n" : key;
    if (editStep != EditStep::Name) {
        const char *cur = lv_textarea_get_text(editArea);
        if (strlen(cur) + strlen(insert) > kMaxSideBytes) {
            setEditMessage("This side is full.", true);
            return;
        }
    }
    lv_textarea_add_text(editArea, insert);
    if (keyMode == KeyMode::Upper && key[0] >= 'A' && key[0] <= 'Z' && key[1] == '\0') {
        keyMode = KeyMode::Lower;
        applyKeypadMode();
    }
}

void onEditPrimary(lv_event_t *) {
    if (!editArea) return;
    if (editStep == EditStep::Name) {
        const std::string name = cleanDeckName(lv_textarea_get_text(editArea));
        if (name.empty()) {
            setEditMessage("Enter a deck name.", true);
            return;
        }
        if (name.size() > kMaxDeckNameBytes) {
            setEditMessage("Name is too long.", true);
            return;
        }
        if (games::host.listFiles && deckNameTaken(games::host.listFiles(kDecksDir), name)) {
            setEditMessage("That name is taken.", true);
            return;
        }
        if (!games::host.writeFile || !games::host.writeFile(deckPath(name).c_str(), std::string())) {
            setEditMessage("Could not save. Try again.", true);
            return;
        }
        scanDecks();
        int found = -1;
        for (size_t i = 0; i < decks.size(); ++i) {
            if (decks[i].name == name) {
                found = int(i);
                break;
            }
        }
        clearDrafts();
        if (found >= 0) {
            listPage = size_t(found) / kDecksPerPage;
            loadDeckAt(found);
        } else {
            openDeckList();
        }
        return;
    }
    if (editStep == EditStep::Front) {
        draftFront = lv_textarea_get_text(editArea);
        if (isBlankSide(draftFront)) {
            setEditMessage("Front cannot be blank.", true);
            return;
        }
        editStep = EditStep::Back;
        openEditScreen();
        return;
    }
    draftBack = lv_textarea_get_text(editArea);
    const SaveCardResult res = saveCardToDisk(draftFront, draftBack);
    if (res == SaveCardResult::ReadFailed) {
        setEditMessage("Could not save", true);
        return;
    }
    if (res == SaveCardResult::WriteFailed) {
        setEditMessage("Could not save. Try again.", true);
        return;
    }
    if (res == SaveCardResult::TooBig) {
        setEditMessage("Deck is full.", true);
        return;
    }
    if (res == SaveCardResult::BlankFront) {
        setEditMessage("Front cannot be blank.", true);
        return;
    }
    clearDrafts();
    saveProgressIfDirty();
    if (currentDeckIndex >= 0 && size_t(currentDeckIndex) < decks.size()) {
        loadDeckAt(currentDeckIndex);
    } else {
        openDeckList();
    }
}

void openEditScreen() {
    forgetCardWidgets();
    view = View::Edit;
    const char *title = editStep == EditStep::Name ? "New deck" : editStep == EditStep::Front ? "Front" : "Back (optional)";
    const char *action = editStep == EditStep::Name ? "Create" : editStep == EditStep::Front ? "Next" : "Save";
    const std::string &initial =
        editStep == EditStep::Name ? draftName : editStep == EditStep::Front ? draftFront : draftBack;
    setTitle(title);

    lv_obj_t *page = screen.open(root, false);
    editArea = lv_textarea_create(page);
    lv_obj_remove_style_all(editArea);
    lv_obj_set_pos(editArea, 8, 8);
    lv_obj_set_size(editArea, school::kWidth - 16, 84);
    lv_obj_set_style_bg_color(editArea, hex(ui::theme.panel), 0);
    lv_obj_set_style_bg_opa(editArea, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(editArea, hex(ui::theme.accent), 0);
    lv_obj_set_style_border_width(editArea, 1, 0);
    lv_obj_set_style_border_opa(editArea, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(editArea, 10, 0);
    lv_obj_set_style_pad_all(editArea, 8, 0);
    lv_obj_set_style_text_font(editArea, &school_font_16, 0);
    lv_obj_set_style_text_color(editArea, school::color(school::Ink::Normal), 0);
    lv_obj_set_style_clip_corner(editArea, true, 0);
    lv_obj_set_style_border_color(editArea, hex(ui::theme.hi), LV_PART_CURSOR);
    lv_obj_set_style_border_width(editArea, 2, LV_PART_CURSOR);
    lv_obj_set_style_border_side(editArea, LV_BORDER_SIDE_LEFT, LV_PART_CURSOR);
    lv_obj_set_style_border_opa(editArea, LV_OPA_COVER, LV_PART_CURSOR);
    lv_obj_set_style_anim_time(editArea, 0, LV_PART_CURSOR);
    lv_obj_set_scrollbar_mode(editArea, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_style_width(editArea, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(editArea, hex(ui::theme.hi), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(editArea, LV_OPA_60, LV_PART_SCROLLBAR);
    lv_obj_clear_flag(editArea, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(editArea, LV_OBJ_FLAG_SCROLL_ELASTIC);
    lv_obj_clear_flag(editArea, LV_OBJ_FLAG_SCROLL_MOMENTUM);
    lv_obj_clear_flag(editArea, LV_OBJ_FLAG_SCROLL_CHAIN);
    lv_obj_add_flag(editArea, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_textarea_set_cursor_click_pos(editArea, true);

    if (editStep == EditStep::Name) {
        lv_textarea_set_one_line(editArea, true);
        lv_obj_set_size(editArea, school::kWidth - 16, 84);
        lv_obj_set_scroll_dir(editArea, LV_DIR_HOR);
        lv_textarea_set_accepted_chars(editArea, kNameAcceptedChars);
        lv_textarea_set_max_length(editArea, kMaxDeckNameBytes);
    } else {
        lv_textarea_set_one_line(editArea, false);
        lv_obj_set_scroll_dir(editArea, LV_DIR_VER);
        lv_textarea_set_max_length(editArea, 0);
    }
    lv_textarea_set_text(editArea, initial.c_str());
    lv_textarea_set_cursor_pos(editArea, LV_TEXTAREA_CURSOR_LAST);
    lv_event_send(editArea, LV_EVENT_FOCUSED, nullptr);

    editMsg = school::text(page, 10, 98, 138, editHintText(), &school_font_12, school::Ink::Muted);
    school::button(page, 152, 96, 80, 32, action, onEditPrimary, nullptr, true);

    keyMode = initial.empty() ? KeyMode::Upper : KeyMode::Lower;
    keypad.open(page, currentKeypadMap(), onEditKey, keyMode == KeyMode::Upper ? kShiftPrimary : nullptr,
                kEditorKeypadHeight);
}

void open(lv_obj_t *parent) {
    root = parent;
    screen.forget();
    forgetCardWidgets();
    clearDrafts();
    deck.clear();
    round.clear();
    listPage = 0;
    currentDeckIndex = -1;
    currentDeckName.clear();
    confirmReset = false;
    editStep = EditStep::Name;
    keyMode = KeyMode::Upper;
    scanDecks();
    openDeckList();
}

void close() {
    if (view == View::Edit && (editStep == EditStep::Front || editStep == EditStep::Back)) {
        if (editArea) {
            if (editStep == EditStep::Front) draftFront = lv_textarea_get_text(editArea);
            else draftBack = lv_textarea_get_text(editArea);
        }
        if (!isBlankSide(draftFront)) {
            saveCardToDisk(draftFront, draftBack);
        }
    }
    saveProgressIfDirty();
    screen.forget();
    forgetCardWidgets();
    root = nullptr;
    deck.clear();
    round.clear();
    decks.clear();
    decks.shrink_to_fit();
    clearDrafts();
    draftName.shrink_to_fit();
    draftFront.shrink_to_fit();
    draftBack.shrink_to_fit();
    listPage = 0;
    currentDeckIndex = -1;
    currentDeckName.clear();
    confirmReset = false;
    editStep = EditStep::Name;
    keyMode = KeyMode::Upper;
    view = View::List;
}

bool back() {
    if (view == View::Edit) {
        if (editStep == EditStep::Back) {
            if (editArea) draftBack = lv_textarea_get_text(editArea);
            editStep = EditStep::Front;
            openEditScreen();
            return true;
        }
        if (editStep == EditStep::Front) {
            if (editArea) draftFront = lv_textarea_get_text(editArea);
            openDeckPage();
            return true;
        }
        draftName.clear();
        openDeckList();
        return true;
    }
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
        clearDrafts();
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
