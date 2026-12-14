#pragma once
#include "ChemData.h"
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <optional>

namespace calc::moles {
using std::string;
using Count = uint64_t;
enum Unit { Grams, Mol, Particles };
enum Particle { Molecules, FormulaUnits, Atoms };
inline constexpr const char *particleNames[] = {"molecules", "formula units", "atoms"};
inline constexpr const char *particleShort[] = {"molec", "f.u.", "atoms"};
inline constexpr double avogadro = 6.02214076e23;

struct ElementCount { int z; Count count; };
struct Compound {
    string formula;
    std::vector<ElementCount> elements;
    Particle particle = Atoms;
    string error;
    Count count(int z) const {
        for (const auto &el : elements) if (el.z == z) return el.count;
        return 0;
    }
};

inline bool digit(char ch) { return '0' <= ch && ch <= '9'; }
inline bool upper(char ch) { return 'A' <= ch && ch <= 'Z'; }
inline bool lower(char ch) { return 'a' <= ch && ch <= 'z'; }

inline string unknown(const string &sym, const string &previous) {
    if (sym.size() == 1 && previous.size() == 1) {
        const string candidate = previous + char(sym[0] + 'a' - 'A');
        if (chem::atomicNumber(candidate))
            return "No element " + sym + ". Meant " + candidate + "? Press [x,t,0,n] before " + sym;
    }
    return "Unknown element: " + sym;
}

inline Particle defaultParticle(const Compound &c) {
    if (c.elements.size() == 1 && c.elements.front().count == 1) return Atoms;
    if (c.formula.find("NH4") != string::npos) return FormulaUnits;
    for (const auto &el : c.elements) if (!chem::elements[el.z - 1].nonmetal) return FormulaUnits;
    return Molecules;
}

class Parser {
public:
    Compound parse(const string &formula) {
        string normalized;
        for (size_t i = 0; i < formula.size(); ++i) {
            if (formula[i] == ' ') continue;
            result_.formula += formula[i];
            if (formula.compare(i, 2, "·") == 0) {
                result_.formula += formula[++i];
                normalized += '*';
            } else normalized += formula[i] == '.' ? '*' : formula[i];
        }
        if (normalized.empty()) result_.error = "Type a formula";
        size_t start = 0;
        while (result_.error.empty()) {
            const auto end = normalized.find('*', start);
            part_ = normalized.substr(start, end - start);
            pos_ = 0;
            if (part_.empty()) { result_.error = "Empty part around *"; break; }
            const Count coefficient = number();
            if (!result_.error.empty()) break;
            if (pos_ == part_.size()) { result_.error = "Coefficient with no formula"; break; }
            merge(result_.elements, group(0, 0), coefficient);
            if (end == string::npos) break;
            start = end + 1;
        }
        if (result_.error.empty()) result_.particle = defaultParticle(result_);
        return std::move(result_);
    }
private:
    Compound result_;
    string part_;
    size_t pos_ = 0;

    Count number() {
        const size_t start = pos_;
        Count n = 0;
        while (pos_ < part_.size() && digit(part_[pos_])) {
            const int d = part_[pos_++] - '0';
            if (n > (std::numeric_limits<Count>::max() - d) / 10) {
                result_.error = "Count is too large";
                return 0;
            }
            n = n * 10 + d;
        }
        if (pos_ == start) return 1;
        if (!n) result_.error = "Count can't be 0";
        return n;
    }

    void add(std::vector<ElementCount> &out, int z, Count n) {
        for (auto &el : out) {
            if (el.z != z) continue;
            if (n > std::numeric_limits<Count>::max() - el.count) result_.error = "Count is too large";
            else el.count += n;
            return;
        }
        out.push_back({z, n});
    }

    void merge(std::vector<ElementCount> &out, const std::vector<ElementCount> &sub, Count factor) {
        if (!result_.error.empty() || !factor) return;
        for (const auto &el : sub) {
            if (el.count > std::numeric_limits<Count>::max() / factor) {
                result_.error = "Count is too large";
                return;
            }
            add(out, el.z, el.count * factor);
            if (!result_.error.empty()) return;
        }
    }

    std::vector<ElementCount> group(char close, int depth) {
        std::vector<ElementCount> out;
        string previous;
        if (depth >= 32) { result_.error = "Too many nested groups"; return out; }
        while (pos_ < part_.size() && result_.error.empty()) {
            const char ch = part_[pos_++];
            if (ch == '(' || ch == '[') {
                const auto sub = group(ch == '(' ? ')' : ']', depth + 1);
                if (result_.error.empty()) merge(out, sub, number());
                previous.clear();
            } else if (ch == ')' || ch == ']') {
                if (ch != close) result_.error = string("Unmatched ") + ch;
                else if (out.empty()) result_.error = "Empty ( )";
                return out;
            } else if (upper(ch)) {
                string sym(1, ch);
                if (pos_ < part_.size() && lower(part_[pos_])) sym += part_[pos_++];
                const int z = chem::atomicNumber(sym);
                if (!z) result_.error = unknown(sym, previous);
                else add(out, z, number());
                previous = sym;
            } else if (lower(ch)) result_.error = string("Lowercase 1st letter: ") + ch;
            else if (digit(ch)) result_.error = "Number in wrong place";
            else {
                const auto start = pos_ - 1;
                while (pos_ < part_.size() && (uint8_t(part_[pos_]) & 0xc0) == 0x80) ++pos_;
                result_.error = "Bad character: " + part_.substr(start, pos_ - start);
            }
        }
        if (close && result_.error.empty()) result_.error = string("Missing ") + close;
        return out;
    }
};

inline Compound parseFormula(const string &formula) { return Parser{}.parse(formula); }

struct Symbols { std::vector<int> elements; string error; };

inline Symbols parseSymbols(const string &input) {
    string s;
    for (char ch : input) if (ch != ',' && ch != ' ') s += ch;
    Symbols out;
    if (s.empty()) out.error = "Type at least one element";
    string previous;
    for (size_t i = 0; i < s.size();) {
        const char ch = s[i++];
        if (!upper(ch)) {
            out.error = string("Elements only (no numbers): ") + ch;
            break;
        }
        string sym(1, ch);
        if (i < s.size() && lower(s[i])) sym += s[i++];
        const int z = chem::atomicNumber(sym);
        if (!z) { out.error = unknown(sym, previous); break; }
        if (std::find(out.elements.begin(), out.elements.end(), z) != out.elements.end()) {
            out.error = "Listed twice: " + sym;
            break;
        }
        out.elements.push_back(z);
        previous = sym;
    }
    return out;
}

inline Compound fromCounts(const std::vector<ElementCount> &elements) {
    Compound out;
    for (const auto &el : elements) {
        const char *sym = chem::elements[el.z - 1].symbol;
        if (!el.count) { out.error = string("Count for ") + sym + " must be >= 1"; return out; }
        out.formula += sym;
        if (el.count != 1) out.formula += std::to_string(el.count);
    }
    out.elements = elements;
    out.particle = defaultParticle(out);
    return out;
}

struct Number {
    double value = 0;
    int sf = 0;
    bool ambiguous = false;
    string text, error;
};

inline Number parseNumber(const string &input) {
    Number out;
    const auto fail = [&](const string &error) { out.error = error; return out; };
    const auto start = input.find_first_not_of(" \t\n\r\f\v");
    if (start == string::npos) return fail("Enter a value");
    const string t = input.substr(start, input.find_last_not_of(" \t\n\r\f\v") - start + 1);
    const auto e = t.find_first_of("eE");
    if (e != string::npos && t.find_first_of("eE", e + 1) != string::npos) return fail("Bad number: " + t);
    const string m = t.substr(0, e);
    int exponent = 0;
    if (e != string::npos) {
        const string exp = t.substr(e + 1);
        const size_t first = !exp.empty() && (exp[0] == '-' || exp[0] == '+');
        if (exp.size() == first) return fail("Missing exponent");
        for (size_t i = first; i < exp.size(); ++i) {
            if (!digit(exp[i])) return fail("Bad exponent: " + exp);
            if (exponent <= 1000000) exponent = exponent * 10 + exp[i] - '0';
        }
        if (exp[0] == '-') exponent = -exponent;
    }
    const size_t sign = !m.empty() && (m[0] == '-' || m[0] == '+');
    bool point = false;
    string digits;
    for (size_t i = sign; i < m.size(); ++i) {
        if (digit(m[i])) digits += m[i];
        else if (m[i] == '.' && !point) point = true;
        else return fail("Bad number: " + t);
    }
    if (digits.empty()) return fail("Bad number: " + t);
    const size_t first = digits.find_first_not_of('0');
    out.sf = 1;
    if (first != string::npos) {
        const size_t last = point ? digits.size() - 1 : digits.find_last_not_of('0');
        out.sf = int(last - first + 1);
        out.ambiguous = last != digits.size() - 1;
    }
    out.value = std::strtod(t.c_str(), nullptr);
    out.text = m + (e == string::npos ? "" : "x10^" + std::to_string(exponent));
    return out;
}

inline string massText(double value) {
    char buffer[96];
    std::snprintf(buffer, sizeof(buffer), "%.4f", value);
    string s(buffer);
    if (s.find('.') != string::npos) {
        while (s.back() == '0') s.pop_back();
        if (s.back() == '.') s.pop_back();
    }
    return s;
}

struct Mass { double value; string text; };

inline Mass elementMass(int z) {
    const char *s = chem::elements[z - 1].precise;
    return {std::strtod(s, nullptr), s};
}

inline Mass molarMass(const Compound &c) {
    double total = 0;
    for (const auto &el : c.elements) {
        const double part = double(el.count) * elementMass(el.z).value;
        total += part;
    }
    return {total, massText(total)};
}

inline string format(double value, int sf, bool full = false) {
    if (!value) return "0";
    if (!std::isfinite(value)) return "Out of range";
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%.*e", sf - 1, std::abs(value));
    string digits(buffer);
    const auto marker = digits.find('e');
    const int exp = std::atoi(digits.c_str() + marker + 1);
    digits.resize(marker);
    const auto point = digits.find('.');
    if (point != string::npos) digits.erase(point, 1);
    const bool ambiguous = exp == sf - 1 && sf > 1 && digits.back() == '0';
    if (full) while (digits.size() > 1 && digits.back() == '0') digits.pop_back();
    string out = value < 0 ? "-" : "";
    if (-3 <= exp && exp < sf && (full || !ambiguous)) {
        const int k = exp + 1;
        if (k <= 0) return out + "0." + string(-k, '0') + digits;
        if (k >= int(digits.size())) return out + digits + string(k - digits.size(), '0');
        return out + digits.substr(0, k) + "." + digits.substr(k);
    }
    return out + digits.substr(0, 1) + (digits.size() > 1 ? "." + digits.substr(1) : "") +
           "x10^" + std::to_string(exp);
}

struct Entity { Unit unit; int z; };
struct Term { double value; string number; Entity entity; };
struct Step { Term top, bottom; };

struct Result {
    Number given;
    std::vector<Step> steps;
    double value = 0;
    int sf = 0;
    bool capped = false;
    string answer, full, error;
};

inline const char *unitWord(const Compound &c, Entity e, bool shortName = false) {
    if (e.unit == Grams) return "g";
    if (e.unit == Mol) return "mol";
    const int particle = e.z ? Atoms : c.particle;
    return shortName ? particleShort[particle] : particleNames[particle];
}

inline string unitLabel(const Compound &c, Entity e, bool shortName = false) {
    return string(unitWord(c, e, shortName)) + " " + (e.z ? chem::elements[e.z - 1].symbol : c.formula);
}

inline Result solve(const Compound &c, const string &input, Entity given, Entity find) {
    Result out;
    out.given = parseNumber(input);
    const auto fail = [&](const string &error) { out.error = error; return out; };
    if (!c.error.empty()) return fail(c.error);
    if (!out.given.error.empty()) return fail(out.given.error);
    if (out.given.value <= 0) return fail("Value must be > 0");
    if (given.unit == find.unit && given.z == find.z) return fail("Given and Find are the same");
    for (int z : {given.z, find.z})
        if (z && !c.count(z)) return fail(string(chem::elements[z - 1].symbol) + " is not in " + c.formula);
    const auto oneMol = [](int z) { return Term{1.0, "1", {Mol, z}}; };
    const auto term = [&](Entity e) {
        if (e.unit == Particles) return Term{avogadro, "6.02214076x10^23", e};
        const auto m = e.z ? elementMass(e.z) : molarMass(c);
        return Term{m.value, m.text, e};
    };
    const auto count = [&](int z) {
        const Count n = c.count(z);
        return Term{double(n), std::to_string(n), {Mol, z}};
    };
    if (given.unit != Mol) out.steps.push_back({oneMol(given.z), term(given)});
    if (given.z != find.z) {
        if (given.z) out.steps.push_back({oneMol(0), count(given.z)});
        if (find.z) out.steps.push_back({count(find.z), oneMol(0)});
    }
    if (find.unit != Mol) out.steps.push_back({term(find), oneMol(find.z)});
    double v = out.given.value;
    for (const auto &step : out.steps) v = v * step.top.value / step.bottom.value;
    if (!std::isfinite(v)) return fail("Out of range");
    out.value = v;
    out.sf = out.given.ambiguous ? 6 : std::min(out.given.sf, 6);
    out.capped = !out.given.ambiguous && out.given.sf > 6;
    out.answer = format(v, out.sf);
    out.full = format(v, 10, true);
    return out;
}
}
