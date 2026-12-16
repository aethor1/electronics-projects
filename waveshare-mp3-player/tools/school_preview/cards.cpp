#include "harness.h"

namespace games {
extern const App kCardsApp;
}

static int writeCount = 0;

static void swipeH(int x1, int x2, int y) {
    touchPt = {lv_coord_t(x1), lv_coord_t(y)};
    touchDown = true;
    run(30);
    for (int i = 1; i <= 6; ++i) {
        touchPt.x = lv_coord_t(x1 + (x2 - x1) * i / 6);
        run(20);
    }
    touchDown = false;
    run(60);
}

int main(int argc, char **argv) {
    start(argc, argv);
    auto origWrite = games::host.writeFile;
    games::host.writeFile = [](const char *path, const std::string &value) {
        ++writeCount;
        files[path] = value;
        return true;
    };
    (void)origWrite;

    files.clear();
    {
        lv_obj_t *c = openApp(games::kCardsApp);
        expect(shows("No decks yet. Make one here or in the Mac app."), "empty page text");
        expect(!games::kCardsApp.back(), "back leaves app from empty list");
        shot("01_empty");
        closeApp(games::kCardsApp, c);
    }

    files.clear();
    {
        const char *const deckFile = "/Player/cards/Bio 1.txt";
        lv_obj_t *c = openApp(games::kCardsApp);
        expect(tapText("New deck"), "start a new deck");
        run(40);
        shot("10_new_deck");
        expect(tapText("Create") && shows("Enter a deck name."), "blank deck name refused");
        keys({"B", "i", "o", "space", "123", "1"});
        shot("11_deck_name");
        expect(tapText("Create"), "create the deck");
        run(40);
        expect(files.count(deckFile) == 1 && files[deckFile].empty(), "new deck file is empty");
        expect(shows("This deck has no cards."), "new deck opens");
        shot("12_new_deck_page");

        expect(tapText("Add card"), "add the first card");
        run(40);
        expect(tapText("Next") && shows("Front cannot be blank."), "blank front refused");
        keys({"D", "n", "a", "space", "123", "π", "×", "÷", "²"});
        shot("13_symbols");
        keys({"abc", LV_SYMBOL_UP, "Q", LV_SYMBOL_NEW_LINE, "o", "k", LV_SYMBOL_BACKSPACE});
        shot("14_front");
        expect(tapText("Next"), "go to the back");
        run(40);
        keys({"A"});
        expect(games::kCardsApp.back(), "back returns to the front");
        run(40);
        expect(games::kCardsApp.back(), "back returns to the deck");
        run(40);
        expect(files[deckFile].empty(), "leaving the editor writes nothing");
        expect(tapText("Add card"), "reopen the draft");
        run(40);
        expect(tapText("Next"), "draft front kept");
        run(40);
        shot("15_back");

        auto write = games::host.writeFile;
        games::host.writeFile = [](const char *, const std::string &) { return false; };
        expect(tapText("Save") && shows("Could not save. Try again."), "failed write reported");
        shot("16_save_failed");
        games::host.writeFile = write;
        expect(tapText("Save"), "save again");
        run(40);
        expect(files[deckFile] == "Dna π×÷²Q\\no\tA\n", "card saved once, text kept after the failure");
        expect(shows("1 card, 0 known"), "deck page counts the new card");
        shot("17_deck_with_card");

        files[deckFile] += "From the Mac\tYes\n";
        expect(tapText("Add card"), "add a second card");
        run(40);
        keys({"T"});
        expect(tapText("Next"), "second card back");
        run(40);
        keys({"U"});
        closeApp(games::kCardsApp, c);
        expect(files[deckFile] == "Dna π×÷²Q\\no\tA\nFrom the Mac\tYes\nT\tU\n", "closing mid-card saves it and keeps the rest");

        c = openApp(games::kCardsApp);
        expect(shows("3 cards, 0 known"), "list counts all cards");
        expect(tapText("New deck"), "start a clashing deck");
        run(40);
        keys({"B", LV_SYMBOL_UP, "I", "o", "space", "123", "1"});
        expect(tapText("Create") && shows("That name is taken."), "same name in other capitals refused");
        closeApp(games::kCardsApp, c);
    }

    {
        const size_t before = heapUsed();
        size_t peak = before;
        for (int i = 0; i < 20; ++i) {
            lv_obj_t *c = openApp(games::kCardsApp);
            tapText("New deck");
            run(30);
            key("X");
            if (heapUsed() > peak) peak = heapUsed();
            closeApp(games::kCardsApp, c);
        }
        printf("heap editor before=%zu after=%zu peak=%zu\n", before, heapUsed(), peak);
        expect(heapUsed() <= before, "no memory leak closing the editor");
    }
    files.clear();

    const std::string longBack =
        "In any right triangle, the square of the hypotenuse equals the sum of the squares of the legs: "
        "a² + b² = c².\\n\\n"
        "Converse: if a² + b² = c², then the angle opposite side c is a right angle (90°).\\n\\n"
        "Special right triangles:\\n"
        "• 45°–45°–90° has sides 1 : 1 : √2\\n"
        "• 30°–60°–90° has sides 1 : √3 : 2\\n\\n"
        "Also remember the distance formula d = √((x₂ − x₁)² + (y₂ − y₁)²) and circle equation "
        "(x − h)² + (y − k)² = r² with circumference 2πr and area πr².";

    files["/Player/cards/Geometry.txt"] =
        "\xEF\xBB\xBF"
        "Area of a circle\tA = πr²\r\n"
        "30°–60°–90° sides\t1 : √3 : 2\n"
        "Long theorem proof\t" + longBack + "\n"
        "Señor & ángulo\tθ ≤ 180°, ΔABC ≅ ΔDEF\n";
    files["/Player/cards/Español.txt"] =
        "¿Cómo estás?\tHow are you?\n"
        "¡Buenos días!\tGood morning!\n";
    files["/Player/cards/.DS_Store"] = "ignored\tfile\n";
    files["/Player/cards/notes.md"] = "ignored\tmd\n";

    writeCount = 0;
    {
        lv_obj_t *c = openApp(games::kCardsApp);
        expect(shows("Geometry"), "Geometry deck listed");
        expect(shows("Español"), "Español deck listed");
        expect(shows("4 cards, 0 known"), "Geometry summary count");
        expect(!shows(".DS_Store"), "dotfile ignored");
        expect(!shows("notes"), "non-txt ignored");
        shot("02_list");

        expect(tapText("Geometry"), "open Geometry deck");
        run(40);
        expect(shows("Study"), "deck page Study button");
        expect(shows("Study all"), "deck page Study all button");
        expect(shows("Shuffle"), "deck page Shuffle toggle");
        expect(shows("Show back first"), "deck page Show back first toggle");
        expect(shows("Reset progress"), "deck page Reset progress button");
        shot("03_deck");

        expect(tapText("Study"), "start study round");
        run(40);
        expect(shows("1 of 4"), "card 1 of 4");
        expect(shows("Front"), "card Front tag");
        expect(shows("Area of a circle"), "card 1 front text");
        shot("04_card_front");

        tap(120, 150);
        run(40);
        expect(shows("Back"), "card flipped to Back");
        expect(shows("A = πr²"), "card 1 back text");
        expect(shows("Again"), "Again button visible after flip");
        expect(shows("Got it"), "Got it button visible after flip");
        expect(writeCount == 0, "no write on flip");
        shot("05_card_back");

        swipeH(60, 190, 150);
        run(40);
        expect(shows("2 of 4"), "swipe right advances to 2 of 4");
        expect(shows("30°–60°–90° sides"), "card 2 front");
        expect(writeCount == 0, "no write on swipe right");

        tap(120, 150);
        run(40);
        expect(shows("1 : √3 : 2"), "card 2 back");
        swipeH(190, 60, 150);
        run(40);
        expect(shows("2 of 4"), "swipe left keeps position 2 of 4");
        expect(shows("Long theorem proof"), "card 3 front");
        expect(writeCount == 0, "no write on swipe left");

        tap(120, 150);
        run(40);
        expect(shows("Back"), "long card flipped");
        shot("06_long_card");
        drag(120, 200, 90);
        run(40);
        expect(shows("Back"), "vertical scroll did not flip long card");
        expect(tapText("Got it"), "tap Got it on long card");
        run(40);

        expect(shows("3 of 4"), "card 4 position 3 of 4");
        expect(shows("Señor & ángulo"), "accent card front");
        tap(120, 150);
        run(40);
        expect(shows("θ ≤ 180°, ΔABC ≅ ΔDEF"), "math & accent back");
        expect(tapText("Got it"), "tap Got it on card 4");
        run(40);

        expect(shows("4 of 4"), "missed card returns at end");
        expect(shows("30°–60°–90° sides"), "missed card 2 returned");
        tap(120, 150);
        run(40);
        expect(tapText("Got it"), "finish round");
        run(40);

        expect(shows("3 of 4 first try"), "round done score");
        expect(shows("Study missed"), "Study missed button");
        expect(shows("Done"), "Done button");
        expect(writeCount == 1, "progress written once on round end");
        shot("07_round_done");

        expect(tapText("Study missed"), "start Study missed round");
        run(40);
        expect(shows("1 of 1"), "missed round 1 of 1");
        expect(shows("30°–60°–90° sides"), "missed card in Study missed");
        expect(games::kCardsApp.back(), "back from Study missed to deck page");
        run(40);
        expect(shows("4 cards, 3 known"), "deck page updated known count");

        expect(tapText("Reset progress"), "open reset confirm");
        run(40);
        expect(shows("Reset progress?"), "reset confirm shown");
        shot("08_reset_confirm");
        expect(tapText("Cancel"), "cancel reset");
        run(40);
        expect(shows("4 cards, 3 known"), "known preserved after cancel");

        expect(tapText("Show back first"), "toggle Show back first on");
        run(40);
        expect(tapText("Study"), "study remaining unknown card with back first");
        run(40);
        expect(shows("Back"), "starts on Back when Show back first is On");
        expect(shows("1 : √3 : 2"), "shows back text first");
        expect(games::kCardsApp.back(), "back from card to deck page");
        run(40);
        expect(shows("Study all"), "on deck page after back");
        expect(tapText("Show back first"), "toggle Show back first off");
        run(40);
        expect(games::kCardsApp.back(), "back from deck page to list");
        run(40);
        expect(shows("4 cards, 3 known"), "list updated known count");
        expect(!games::kCardsApp.back(), "back from list leaves app");

        closeApp(games::kCardsApp, c);
    }

    {
        lv_obj_t *c = openApp(games::kCardsApp);
        expect(tapText("Geometry"), "reopen Geometry for reset");
        run(40);
        expect(tapText("Reset progress"), "tap reset");
        run(40);
        expect(tapText("Reset"), "confirm reset");
        run(40);
        expect(shows("4 cards, 0 known"), "reset cleared known count");
        int writesBefore = writeCount;
        expect(games::kCardsApp.back(), "leave deck saves reset progress");
        run(40);
        expect(writeCount == writesBefore + 1, "reset progress written on leaving deck");
        closeApp(games::kCardsApp, c);
    }

    {
        const size_t before = heapUsed();
        size_t peak = before;
        for (int i = 0; i < 20; ++i) {
            files.erase("/Player/cards/progress/Geometry.txt");
            lv_obj_t *c = openApp(games::kCardsApp);
            tapText("Geometry");
            run(30);
            tapText("Study");
            run(30);
            tap(120, 150);
            run(30);
            tapText("Got it");
            run(30);
            if (heapUsed() > peak) peak = heapUsed();
            closeApp(games::kCardsApp, c);
        }
        printf("heap mid-round before=%zu after=%zu peak=%zu\n", before, heapUsed(), peak);
        expect(heapUsed() <= before, "no memory leak closing mid-round");
        expect(files.find("/Player/cards/progress/Geometry.txt") != files.end(), "progress saved on close mid-round");
    }

    files.clear();
    for (int i = 1; i <= 60; ++i) {
        char name[64];
        snprintf(name, sizeof(name), "/Player/cards/Deck %02d.txt", i);
        files[name] = "Q1\tA1\nQ2\tA2\nQ3\tA3\n";
    }
    {
        const size_t before60 = heapUsed();
        lv_obj_t *c = openApp(games::kCardsApp);
        const size_t used60 = heapUsed() - before60;
        printf("heap 60 decks delta=%zu\n", used60);
        expect(used60 < 20000, "60 decks stays well under 30 KB LVGL heap");
        expect(shows("Deck 01"), "60 decks list first item");
        expect(shows("1 / 5"), "60 decks pagination page 1");
        expect(shows("3 cards, 0 known"), "60 decks count");
        shot("09_60_decks");
        expect(tapText("Next"), "60 decks next page");
        run(40);
        expect(shows("2 / 5"), "60 decks pagination page 2");
        expect(shows("Deck 13"), "60 decks page 2 first item");
        expect(tapText("Deck 13"), "open Deck 13 from page 2");
        run(40);
        expect(shows("Study"), "Deck 13 opened");
        expect(games::kCardsApp.back(), "back to page 2");
        run(40);
        expect(shows("2 / 5"), "returned to page 2");
        expect(tapText("Prev"), "60 decks prev page");
        run(40);
        expect(shows("1 / 5"), "returned to page 1");
        closeApp(games::kCardsApp, c);
        expect(heapUsed() <= before60, "no memory leak after 60 decks");
    }

    checkLeak(games::kCardsApp);
    return failures;
}
