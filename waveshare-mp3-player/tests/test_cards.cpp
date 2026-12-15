#include "school/CardsCore.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

using namespace school::cards;

int failures = 0;

void expect(bool cond, const char *msg, int line) {
    if (!cond) {
        fprintf(stderr, "FAIL line %d: %s\n", line, msg);
        ++failures;
    }
}

#define CHECK(c) expect((c), #c, __LINE__)

uint32_t testRngState = 1;
uint32_t testRng() {
    testRngState ^= testRngState << 13;
    testRngState ^= testRngState >> 17;
    testRngState ^= testRngState << 5;
    return testRngState;
}

void testFileNames() {
    CHECK(isDeckFileName("Geometry.txt"));
    CHECK(isDeckFileName("a.txt"));
    CHECK(!isDeckFileName(".txt"));
    CHECK(!isDeckFileName(".hidden.txt"));
    CHECK(!isDeckFileName("._Geometry.txt"));
    CHECK(!isDeckFileName("notes.md"));
    CHECK(!isDeckFileName("progress"));
    CHECK(!isDeckFileName("DECK.TXT"));
    CHECK(!isDeckFileName(""));

    const auto names = filterDeckNames({
        "zeta.txt", ".DS_Store", "._mac.txt", "Algebra.txt", "notes.md", "biology.txt", "Algebra.txt", "progress"
    });
    CHECK(names.size() == 3);
    CHECK(names[0] == "Algebra");
    CHECK(names[1] == "biology");
    CHECK(names[2] == "zeta");
    CHECK(deckPath("Geometry") == "/Player/cards/Geometry.txt");
    CHECK(progressPath("Geometry") == "/Player/cards/progress/Geometry.txt");
}

void testParsingAndEscapes() {
    std::string raw = "\xEF\xBB\xBF"
                      "\r\n"
                      "no tab on this line\r\n"
                      "a^2 + b^2 = c^2\tPythagorean theorem\r\n"
                      "\n"
                      "Line 1\\nLine 2\tBack\\\\Slash\\\\nNotBreak\\x\\\n"
                      "Señor\tθ = 5√3 π²\r\n"
                      "first\tsecond\tthird";

    Deck d;
    CHECK(d.loadFromString(raw));
    CHECK(d.count() == 4);
    CHECK(strcmp(d.front(0), "a^2 + b^2 = c^2") == 0);
    CHECK(strcmp(d.back(0), "Pythagorean theorem") == 0);
    CHECK(strcmp(d.front(1), "Line 1\nLine 2") == 0);
    CHECK(strcmp(d.back(1), "Back\\Slash\\nNotBreak\\x\\") == 0);
    CHECK(strcmp(d.front(2), "Señor") == 0);
    CHECK(strcmp(d.back(2), "θ = 5√3 π²") == 0);
    CHECK(strcmp(d.front(3), "first") == 0);
    CHECK(strcmp(d.back(3), "second\tthird") == 0);

    for (size_t i = 0; i < d.count(); ++i) {
        const char *f = d.front(i);
        const char *b = d.back(i);
        CHECK(f >= d.text.data() && f <= d.text.data() + d.text.size());
        CHECK(b >= d.text.data() && b <= d.text.data() + d.text.size());
    }
}

void testLimits() {
    std::string many;
    for (int i = 0; i < 510; ++i) {
        many += "Q" + std::to_string(i) + "\tA" + std::to_string(i) + "\n";
    }
    Deck d;
    CHECK(d.loadFromString(many));
    CHECK(d.count() == kMaxCards);
    CHECK(strcmp(d.front(0), "Q0") == 0);
    CHECK(strcmp(d.front(499), "Q499") == 0);

    const DeckSummary sum = summarizeDeck("Many", many, "");
    CHECK(sum.total == kMaxCards);
    CHECK(sum.known == 0);

    std::string exact64k;
    exact64k.reserve(kMaxDeckBytes);
    exact64k.append("Front\t");
    exact64k.append(kMaxDeckBytes - exact64k.size(), 'x');
    CHECK(exact64k.size() == kMaxDeckBytes);
    CHECK(d.loadFromString(exact64k));
    CHECK(d.count() == 1);
    CHECK(strlen(d.back(0)) == kMaxDeckBytes - 6);

    std::string over64k = exact64k + "y";
    CHECK(over64k.size() == kMaxDeckBytes + 1);
    CHECK(!d.loadFromString(over64k));
    CHECK(d.count() == 0);
    CHECK(summarizeDeck("Over", over64k, "").total == 0);
}

void testHashAndProgress() {
    const uint32_t h1 = fnv1a("front", 5, "back", 4);
    uint32_t ref = 2166136261u;
    const char *joined = "front\tback";
    for (size_t i = 0; joined[i]; ++i) {
        ref ^= uint8_t(joined[i]);
        ref *= 16777619u;
    }
    CHECK(h1 == ref);

    char hex[9];
    formatHash(h1, hex);
    CHECK(strlen(hex) == 8);
    uint32_t parsed = 0;
    CHECK(parseHexHash(hex, 8, parsed));
    CHECK(parsed == h1);
    CHECK(parseHexHash("0A1B2C3D", 8, parsed));
    CHECK(parsed == 0x0A1B2C3Du);
    CHECK(!parseHexHash("0A1B2C3", 7, parsed));
    CHECK(!parseHexHash("0A1B2C3G", 8, parsed));

    const char *ef = "a\\nb\\\\c";
    const char *eb = "d\\\\e\\nf";
    const char *uf = "a\nb\\c";
    const char *ub = "d\\e\nf";
    CHECK(fnv1aEscaped(ef, strlen(ef), eb, strlen(eb)) == fnv1a(uf, strlen(uf), ub, strlen(ub)));

    Deck d1;
    CHECK(d1.loadFromString("Q1\tA1\nQ2\tA2\nQ3\tA3\nQ4\tA4\n"));
    d1.known[0] = 1;
    d1.known[2] = 1;
    const std::string saved = d1.serializeProgress();

    const std::string editedRaw = "Q3\tA3\nQ2\tA2 edited\nQ5\tA5\nQ1\tA1\n";
    Deck d2;
    CHECK(d2.loadFromString(editedRaw));
    d2.applyProgress("\xEF\xBB\xBF\r\n" + saved + "garbage\r\n");
    CHECK(d2.knownCount() == 2);
    CHECK(d2.isKnown(0));
    CHECK(!d2.isKnown(1));
    CHECK(!d2.isKnown(2));
    CHECK(d2.isKnown(3));

    const DeckSummary s = summarizeDeck("Edited", editedRaw, saved);
    CHECK(s.total == 4);
    CHECK(s.known == 2);

    Deck dup;
    CHECK(dup.loadFromString("Same\tCard\nSame\tCard\nOther\tOne\n"));
    dup.known[0] = 1;
    dup.known[1] = 1;
    const std::string dupSaved = dup.serializeProgress();
    CHECK(parseProgress(dupSaved).size() == 1);
    const DeckSummary dupSum = summarizeDeck("Dup", "Same\tCard\nSame\tCard\nOther\tOne\n", dupSaved);
    CHECK(dupSum.total == 3);
    CHECK(dupSum.known == 2);
}

void testRoundOrderAndGrading() {
    Deck d;
    CHECK(d.loadFromString("C0\tB0\nC1\tB1\nC2\tB2\nC3\tB3\nC4\tB4\n"));
    d.known[1] = 1;
    d.known[3] = 1;

    Round r;
    r.start(d, false, false, false);
    CHECK(r.total == 3);
    CHECK(r.queue.size() == 3);
    CHECK(r.queue[0] == 0 && r.queue[1] == 2 && r.queue[2] == 4);
    CHECK(!r.showingBack());
    r.flip();
    CHECK(r.showingBack());
    r.flip();
    CHECK(!r.showingBack());

    r.start(d, true, false, true);
    CHECK(r.total == 5);
    CHECK(r.showingBack());
    r.flip();
    CHECK(!r.showingBack());

    testRngState = 42;
    r.start(d, true, true, false, testRng);
    CHECK(r.total == 5);
    bool sameOrder = true;
    for (uint16_t i = 0; i < 5; ++i) {
        if (r.queue[i] != i) sameOrder = false;
    }
    CHECK(!sameOrder);

    d.resetProgress();
    d.progressDirty = false;
    r.start(d, false, false, false);
    CHECK(r.position() == 1);
    r.gradeGotIt(d);
    CHECK(d.isKnown(0));
    CHECK(d.progressDirty);
    CHECK(r.firstTry == 1);
    CHECK(r.position() == 2);

    r.gradeAgain(d);
    CHECK(!d.isKnown(1));
    CHECK(r.missed.size() == 1 && r.missed[0] == 1);
    CHECK(r.queue[0] == 2 && r.queue[1] == 3 && r.queue[2] == 4 && r.queue[3] == 1);

    r.gradeGotIt(d);
    r.gradeGotIt(d);
    r.gradeGotIt(d);
    CHECK(r.currentCard() == 1);
    r.gradeGotIt(d);
    CHECK(r.empty());
    CHECK(r.firstTry == 4);
    CHECK(r.total == 5);
    CHECK(!d.isKnown(1));
    CHECK(d.knownCount() == 4);

    d.progressDirty = false;
    r.start(d, true, false, false);
    CHECK(d.isKnown(0));
    r.gradeAgain(d);
    CHECK(!d.isKnown(0));
    CHECK(d.progressDirty);

    Round missedRound;
    missedRound.startWithIndices(d, r.missed, false, false);
    CHECK(missedRound.total == 1);
    CHECK(missedRound.currentCard() == 0);
    missedRound.gradeGotIt(d);
    CHECK(missedRound.empty());
    CHECK(d.isKnown(0));
}

void testAgainSpacingSizes() {
    auto makeDeck = [](int n) {
        std::string s;
        for (int i = 0; i < n; ++i) s += "F" + std::to_string(i) + "\tB" + std::to_string(i) + "\n";
        Deck d;
        d.loadFromString(s);
        return d;
    };

    {
        Deck d = makeDeck(1);
        Round r;
        r.start(d, true, false, false);
        r.gradeAgain(d);
        CHECK(r.queue.size() == 1 && r.queue[0] == 0);
    }
    {
        Deck d = makeDeck(2);
        Round r;
        r.start(d, true, false, false);
        r.gradeAgain(d);
        CHECK(r.queue.size() == 2 && r.queue[0] == 1 && r.queue[1] == 0);
    }
    {
        Deck d = makeDeck(3);
        Round r;
        r.start(d, true, false, false);
        r.gradeAgain(d);
        CHECK(r.queue.size() == 3 && r.queue[0] == 1 && r.queue[1] == 2 && r.queue[2] == 0);
    }
    {
        Deck d = makeDeck(4);
        Round r;
        r.start(d, true, false, false);
        r.gradeAgain(d);
        CHECK(r.queue.size() == 4 && r.queue[0] == 1 && r.queue[1] == 2 && r.queue[2] == 3 && r.queue[3] == 0);
    }
    {
        Deck d = makeDeck(500);
        Round r;
        r.start(d, true, false, false);
        r.gradeAgain(d);
        CHECK(r.queue.size() == 500);
        CHECK(r.queue[0] == 1 && r.queue[1] == 2 && r.queue[2] == 3 && r.queue[3] == 0 && r.queue[4] == 4);
        r.gradeAgain(d);
        CHECK(r.queue[0] == 2 && r.queue[1] == 3 && r.queue[2] == 0 && r.queue[3] == 1 && r.queue[4] == 4);
        int seenBeforeZero = 0;
        while (r.currentCard() != 0) {
            ++seenBeforeZero;
            r.gradeGotIt(d);
        }
        CHECK(seenBeforeZero == 2);
        r.gradeGotIt(d);
        CHECK(r.currentCard() == 1);
        CHECK(!d.isKnown(0));
        CHECK(!d.isKnown(1));
        CHECK(d.isKnown(2));
        CHECK(d.isKnown(3));
    }
}

void testResetProgressDirty() {
    Deck d;
    CHECK(d.loadFromString("A\tB\nC\tD\n"));
    d.resetProgress();
    CHECK(!d.progressDirty);
    d.known[0] = 1;
    d.resetProgress();
    CHECK(d.progressDirty);
    CHECK(d.knownCount() == 0);
}

void testEscapeAndAppend() {
    CHECK(kMaxDecks == 60);
    CHECK(kMaxSideBytes == 400);
    CHECK(kMaxDeckNameBytes == 40);

    CHECK(escapeSide("a\\b") == "a\\\\b");
    CHECK(escapeSide("line1\nline2") == "line1\\nline2");
    CHECK(escapeSide("\\n") == "\\\\n");
    CHECK(escapeSide("col1\tcol2\r\nend") == "col1 col2\\nend");

    std::string raw;
    const std::string trickyFront = "path\\to\\file\nliteral \\n \"quoted\" 'single' θ = 5√3 π² Señor";
    const std::string trickyBack = "line A\nline B\\end \\n 2³ × 3 ÷ 90°";
    CHECK(appendCard(raw, trickyFront, trickyBack));
    Deck d;
    CHECK(d.loadFromString(raw));
    CHECK(d.count() == 1);
    CHECK(trickyFront == d.front(0));
    CHECK(trickyBack == d.back(0));

    std::string noLf = "Q1\tA1";
    CHECK(appendCard(noLf, "Q2", "A2"));
    CHECK(noLf == "Q1\tA1\nQ2\tA2\n");
    CHECK(d.loadFromString(noLf));
    CHECK(d.count() == 2);
    CHECK(strcmp(d.front(0), "Q1") == 0 && strcmp(d.back(0), "A1") == 0);
    CHECK(strcmp(d.front(1), "Q2") == 0 && strcmp(d.back(1), "A2") == 0);

    std::string crlf = "C1\tB1\r\n";
    CHECK(appendCard(crlf, "C2", "B2"));
    CHECK(d.loadFromString(crlf));
    CHECK(d.count() == 2);
    CHECK(strcmp(d.front(0), "C1") == 0 && strcmp(d.back(0), "B1") == 0);
    CHECK(strcmp(d.front(1), "C2") == 0 && strcmp(d.back(1), "B2") == 0);

    std::string bomOnly = "\xEF\xBB\xBF";
    CHECK(appendCard(bomOnly, "First", "Card"));
    CHECK(d.loadFromString(bomOnly));
    CHECK(d.count() == 1);
    CHECK(strcmp(d.front(0), "First") == 0 && strcmp(d.back(0), "Card") == 0);

    std::string emptyRaw;
    CHECK(appendCard(emptyRaw, "Note only", ""));
    CHECK(emptyRaw == "Note only\t\n");
    CHECK(d.loadFromString(emptyRaw));
    CHECK(d.count() == 1);
    CHECK(strcmp(d.front(0), "Note only") == 0 && strcmp(d.back(0), "") == 0);

    std::string unchanged = "Keep\tMe\n";
    CHECK(!appendCard(unchanged, "", "Back"));
    CHECK(!appendCard(unchanged, "   \t\r\n ", "Back"));
    CHECK(unchanged == "Keep\tMe\n");

    std::string exact = "A\tB\n";
    const size_t rem = kMaxDeckBytes - exact.size();
    std::string fitFront(rem - 2, 'f');
    CHECK(appendCard(exact, fitFront, ""));
    CHECK(exact.size() == kMaxDeckBytes);
    const std::string savedExact = exact;
    CHECK(!appendCard(exact, "x", ""));
    CHECK(exact == savedExact);

    std::string nearLimit(kMaxDeckBytes - 3, 'a');
    nearLimit.back() = '\n';
    const std::string nearCopy = nearLimit;
    CHECK(!appendCard(nearLimit, "ab", ""));
    CHECK(nearLimit == nearCopy);

    std::string deckRaw = "Q1\tA1\nQ2\tA2\n";
    CHECK(d.loadFromString(deckRaw));
    d.known[0] = 1;
    const std::string prog = d.serializeProgress();
    CHECK(appendCard(deckRaw, "Q3", "A3"));
    CHECK(d.loadFromString(deckRaw));
    d.applyProgress(prog);
    CHECK(d.count() == 3);
    CHECK(d.isKnown(0));
    CHECK(!d.isKnown(1));
    CHECK(!d.isKnown(2));
    CHECK(strcmp(d.front(2), "Q3") == 0 && strcmp(d.back(2), "A3") == 0);
}

void testDeckNames() {
    CHECK(cleanDeckName("  Geometry  ") == "Geometry");
    CHECK(cleanDeckName("   ") == "");
    CHECK(cleanDeckName("Algebra 2") == "Algebra 2");

    const std::vector<std::string> files = {"Geometry.txt", "GEOMETRY2.TXT", "notes.md", "Bio.txt"};
    CHECK(deckNameTaken(files, "geometry"));
    CHECK(deckNameTaken(files, "GEOMETRY"));
    CHECK(deckNameTaken(files, "Geometry"));
    CHECK(deckNameTaken(files, "geometry2"));
    CHECK(deckNameTaken(files, "bio"));
    CHECK(!deckNameTaken(files, "notes"));
    CHECK(!deckNameTaken(files, "Physics"));
}

}

int main() {
    testFileNames();
    testParsingAndEscapes();
    testLimits();
    testHashAndProgress();
    testRoundOrderAndGrading();
    testAgainSpacingSizes();
    testResetProgressDirty();
    testEscapeAndAppend();
    testDeckNames();
    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("all cards core tests passed\n");
    return 0;
}
