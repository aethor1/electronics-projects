#pragma once
#include <cstdint>
#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace calc::units {
inline constexpr int base = 6, liters = 2, cubicMeters = 7, temperature = 4;
struct Prefix { const char *symbol; int power; const char *name; };
inline constexpr Prefix prefixes[] = {
    {"T", 12, "tera"},
    {"G", 9, "giga"},
    {"M", 6, "mega"},
    {"k", 3, "kilo"},
    {"h", 2, "hecto"},
    {"da", 1, "deka"},
    {"", 0, "base"},
    {"d", -1, "deci"},
    {"c", -2, "centi"},
    {"m", -3, "milli"},
    {"u", -6, "micro"},
    {"n", -9, "nano"},
    {"p", -12, "pico"},
};
struct PrefixUnit { const char *symbol; int power; const char *name; };
inline constexpr PrefixUnit prefixUnits[] = {
    {"g", 1, "gram"},
    {"m", 1, "meter"},
    {"L", 1, "liter"},
    {"s", 1, "second"},
    {"mol", 1, "mole"},
    {"J", 1, "joule"},
    {"m", 2, "meter"},
    {"m", 3, "meter"},
};
struct Unit { const char *symbol; int power; const char *name; int parent; const char *a, *b; };
inline constexpr Unit type1[] = {
    {"nm", 1, "nanometer", 4, "1E9", "1"},
    {"um", 1, "micrometer", 4, "1E6", "1"},
    {"mm", 1, "millimeter", 4, "1000", "1"},
    {"cm", 1, "centimeter", 4, "100", "1"},
    {"m", 1, "meter", -1, "1", "1"},
    {"km", 1, "kilometer", 4, "1", "1000"},
    {"in", 1, "inch", 3, "1", "2.54"},
    {"ft", 1, "foot", 6, "1", "12"},
    {"yd", 1, "yard", 7, "1", "3"},
    {"mi", 1, "mile", 7, "1", "5280"},
};
inline constexpr Unit type2[] = {
    {"ug", 1, "microgram", 2, "1E6", "1"},
    {"mg", 1, "milligram", 2, "1000", "1"},
    {"g", 1, "gram", -1, "1", "1"},
    {"kg", 1, "kilogram", 2, "1", "1000"},
    {"t", 1, "metric ton", 3, "1", "1000"},
    {"oz", 1, "ounce", 6, "16", "1"},
    {"lb", 1, "pound", 2, "1", "453.59237"},
    {"ton", 1, "short ton", 6, "1", "2000"},
};
inline constexpr Unit type3[] = {
    {"mL", 1, "milliliter", 1, "1000", "1"},
    {"L", 1, "liter", -1, "1", "1"},
    {"cm", 3, "centimeter", 0, "1", "1"},
    {"m", 3, "meter", 1, "1", "1000"},
    {"tsp", 1, "teaspoon", 10, "768", "1"},
    {"tbsp", 1, "tablespoon", 10, "256", "1"},
    {"floz", 1, "fluid ounce", 10, "128", "1"},
    {"cup", 1, "cup", 10, "16", "1"},
    {"pt", 1, "pint", 10, "8", "1"},
    {"qt", 1, "quart", 10, "4", "1"},
    {"gal", 1, "gallon", 1, "1", "3.785411784"},
};
inline constexpr Unit type4[] = {
    {"C", 1, "Celsius", -1, "1", "1"},
    {"F", 1, "Fahrenheit", -1, "1", "1"},
    {"K", 1, "kelvin", -1, "1", "1"},
};
inline constexpr Unit type5[] = {
    {"ms", 1, "millisecond", 1, "1000", "1"},
    {"s", 1, "second", -1, "1", "1"},
    {"min", 1, "minute", 1, "1", "60"},
    {"h", 1, "hour", 2, "1", "60"},
    {"day", 1, "day", 3, "1", "24"},
    {"wk", 1, "week", 4, "1", "7"},
    {"yr", 1, "year", 4, "1", "365.25"},
};
inline constexpr Unit type6[] = {
    {"m/s", 1, "meter/second", -1, "1", "1"},
    {"km/h", 1, "kilometer/hr", 0, "3.6", "1"},
    {"mph", 1, "mile/hour", 0, "1", "0.44704"},
    {"ft/s", 1, "foot/second", 0, "1", "0.3048"},
    {"knot", 1, "knot", 1, "1", "1.852"},
};
inline constexpr Unit type7[] = {
    {"mm", 2, "millimeter", 2, "1E6", "1"},
    {"cm", 2, "centimeter", 2, "1E4", "1"},
    {"m", 2, "meter", -1, "1", "1"},
    {"ha", 1, "hectare", 2, "1", "1E4"},
    {"km", 2, "kilometer", 3, "1", "100"},
    {"in", 2, "inch", 1, "1", "6.4516"},
    {"ft", 2, "foot", 5, "1", "144"},
    {"yd", 2, "yard", 6, "1", "9"},
    {"acre", 1, "acre", 6, "1", "43560"},
    {"mi", 2, "mile", 8, "1", "640"},
};
inline constexpr Unit type8[] = {
    {"Pa", 1, "pascal", -1, "1", "1"},
    {"kPa", 1, "kilopascal", 0, "1", "1000"},
    {"bar", 1, "bar", 1, "1", "100"},
    {"atm", 1, "atmosphere", 1, "1", "101.325"},
    {"mmHg", 1, "mm of mercury", 0, "1", "133.322387415"},
    {"torr", 1, "torr", 3, "760", "1"},
    {"psi", 1, "pound/sq inch", 0, "0.00064516", "4.4482216152605"},
};
inline constexpr Unit type9[] = {
    {"J", 1, "joule", -1, "1", "1"},
    {"kJ", 1, "kilojoule", 0, "1", "1000"},
    {"cal", 1, "calorie", 0, "1", "4.184"},
    {"kcal", 1, "kilocalorie", 2, "1", "1000"},
    {"eV", 1, "electronvolt", 0, "1", "1.602176634E-19"},
    {"Wh", 1, "watt-hour", 0, "1", "3600"},
    {"kWh", 1, "kilowatt-hour", 5, "1", "1000"},
    {"BTU", 1, "BTU", 0, "1", "1055.05585262"},
};
struct Type { const char *name; const Unit *units; int count, from, to; };
inline constexpr Type types[] = {
    {"Prefixes", nullptr, 0, 3, 6},
    {"Length", type1, 10, 6, 3},
    {"Mass", type2, 8, 6, 3},
    {"Volume", type3, 11, 10, 1},
    {"Temperature", type4, 3, 1, 0},
    {"Time", type5, 7, 2, 1},
    {"Speed", type6, 5, 2, 1},
    {"Area", type7, 10, 6, 2},
    {"Pressure", type8, 7, 3, 1},
    {"Energy", type9, 8, 2, 0},
};

using std::string;
struct Decimal { bool neg = false; string digits = "0"; int power = 0; bool ambiguous = false; };
struct Result { Decimal value; int sf = 0; int shift = 0; string error; };

inline bool digit(char c) { return c >= '0' && c <= '9'; }

inline string trim(const string &s) {
    const auto first = s.find_first_not_of(" \t\r\n\v\f");
    if (first == string::npos) return {};
    return s.substr(first, s.find_last_not_of(" \t\r\n\v\f") - first + 1);
}

inline string strip(const string &s) {
    const auto i = s.find_first_not_of('0');
    return i == string::npos ? "0" : s.substr(i);
}

inline Decimal parse(const string &input, string &error) {
    const string s = trim(input);
    auto fail = [&](const string &msg) { error = msg; return Decimal{}; };
    if (s.empty()) return fail("Type a value");
    const auto e = s.find_first_of("eE");
    int power = 0;
    if (e != string::npos) {
        if (s.find_first_of("eE", e + 1) != string::npos) return fail("Bad number: " + s);
        const string exp = s.substr(e + 1);
        const size_t start = !exp.empty() && (exp[0] == '+' || exp[0] == '-');
        if (exp.size() == start) return fail("Finish the exponent");
        for (size_t i = start; i < exp.size(); ++i) {
            if (!digit(exp[i])) return fail("Bad exponent: " + exp);
            if (power <= 99) power = power * 10 + exp[i] - '0';
        }
        if (power > 99) return fail("Exponent too big");
        if (exp[0] == '-') power = -power;
    }
    const bool neg = s[0] == '-';
    const string body = s.substr(neg, (e == string::npos ? s.size() : e) - (e == 0 ? 0 : neg));
    string digits;
    bool point = false;
    for (char c : body) {
        if (digit(c)) {
            digits += c;
            power -= point;
        } else if (c == '.' && !point) point = true;
        else return fail("Bad number: " + s);
    }
    if (digits.empty()) return fail("Bad number: " + s);
    digits = strip(digits);
    if (digits == "0") return {};
    bool ambiguous = false;
    while (!point && digits.back() == '0') {
        digits.pop_back();
        ++power;
        ambiguous = true;
    }
    return {neg, digits, power, ambiguous};
}

inline string plain(const Decimal &v) {
    if (v.digits == "0") return "0";
    const int k = int(v.digits.size()) + v.power;
    string s;
    if (v.power >= 0) {
        s = v.digits + string(v.power, '0');
        if (!v.power && v.digits.size() > 1 && v.digits.back() == '0') s += '.';
    } else if (k > 0) s = v.digits.substr(0, k) + "." + v.digits.substr(k);
    else s = "0." + string(-k, '0') + v.digits;
    return (v.neg ? "-" : "") + s;
}

inline string scientific(const Decimal &v) {
    if (v.digits == "0") return "0x10^0";
    const string m = v.digits.substr(0, 1) + (v.digits.size() == 1 ? "" : "." + v.digits.substr(1));
    return (v.neg ? "-" : "") + m + "x10^" + std::to_string(v.power + int(v.digits.size()) - 1);
}

inline string best(const Decimal &v) {
    const int n = int(v.digits.size()), e = v.power + n - 1;
    const bool ambiguous = e == n - 1 && n > 1 && v.digits.back() == '0';
    return v.digits == "0" || (-3 <= e && e < n && !ambiguous) ? plain(v) : scientific(v);
}

inline string powerText(int n) {
    if (0 <= n && n <= 3) return "1" + string(n, '0');
    if (-3 <= n && n < 0) return "0." + string(-n - 1, '0') + "1";
    return "10^" + std::to_string(n);
}

inline Result result(Decimal v, int shift = 0) {
    const int sf = int(v.digits.size());
    return {std::move(v), sf, shift, {}};
}

inline int compare(const string &a, const string &b) {
    if (a.size() != b.size()) return a.size() < b.size() ? -1 : 1;
    return a < b ? -1 : a != b;
}

inline string add(const string &a, const string &b) {
    string out;
    int carry = 0;
    for (int i = int(a.size()) - 1, j = int(b.size()) - 1; i >= 0 || j >= 0 || carry; --i, --j) {
        const int t = carry + (i < 0 ? 0 : a[i] - '0') + (j < 0 ? 0 : b[j] - '0');
        out += char('0' + t % 10);
        carry = t / 10;
    }
    std::reverse(out.begin(), out.end());
    return strip(out);
}

inline string subtract(const string &a, const string &b) {
    string out(a.size(), '0');
    int borrow = 0;
    for (int i = int(a.size()) - 1, j = int(b.size()) - 1; i >= 0; --i, --j) {
        const int t = a[i] - '0' - borrow - (j < 0 ? 0 : b[j] - '0');
        borrow = t < 0;
        out[i] = char('0' + t + 10 * borrow);
    }
    return strip(out);
}

inline string multiply(const string &a, const string &b) {
    if (a == "0" || b == "0") return "0";
    string out(a.size() + b.size(), '0');
    for (int i = int(a.size()) - 1; i >= 0; --i) {
        int carry = 0;
        for (int j = int(b.size()) - 1; j >= 0; --j) {
            const int t = out[i + j + 1] - '0' + (a[i] - '0') * (b[j] - '0') + carry;
            out[i + j + 1] = char('0' + t % 10);
            carry = t / 10;
        }
        out[i] = char('0' + carry);
    }
    return strip(out);
}

inline Decimal divide(const string &num, const string &den, int sf) {
    std::array<string, 10> multiples;
    for (int i = 1; i <= 9; ++i) multiples[i] = multiply(den, std::to_string(i));
    string remainder = "0", digits;
    int lead = 0;
    for (int i = 0; int(digits.size()) <= sf; ++i) {
        const char ch = i < int(num.size()) ? num[i] : '0';
        if (remainder == "0") remainder[0] = ch;
        else remainder += ch;
        int q = 9;
        while (q && compare(multiples[q], remainder) > 0) --q;
        if (q) remainder = subtract(remainder, multiples[q]);
        if (q || !digits.empty()) {
            if (digits.empty()) lead = int(num.size()) - 1 - i;
            digits += char('0' + q);
        }
        if (i + 1 >= int(num.size()) && remainder == "0" && !digits.empty()) {
            digits.resize(sf + 1, '0');
            break;
        }
    }
    int p = lead - sf + 1;
    const bool up = digits.back() >= '5';
    digits.pop_back();
    if (up) {
        digits = add(digits, "1");
        if (int(digits.size()) > sf) { digits.resize(sf); ++p; }
    }
    return {false, digits, p};
}

inline int size(int prefix, int unit) {
    return prefixes[prefix].power * prefixUnits[unit].power - (unit == liters ? 3 : 0);
}

inline int partner(int unit) {
    return unit == liters ? cubicMeters : unit == cubicMeters ? liters : unit;
}

inline Result convertPrefix(const string &value, int from, int to, int unit, int target) {
    if (target != unit && target != partner(unit)) return {{}, 0, 0, "Can't convert those units"};
    string error;
    auto v = parse(value, error);
    if (!error.empty()) return {{}, 0, 0, error};
    const int shift = size(from, unit) - size(to, target);
    if (v.digits != "0") v.power += shift;
    return result(v, shift);
}

struct PrefixStep { int numerator, np, nu, denominator, dp, du; };

inline void hop(std::vector<PrefixStep> &out, int from, int to, int unit) {
    if (from == to) return;
    if (from != base) out.push_back({prefixes[from].power * prefixUnits[unit].power, base, unit, 0, from, unit});
    if (to != base) out.push_back({0, to, unit, prefixes[to].power * prefixUnits[unit].power, base, unit});
}

inline std::vector<PrefixStep> prefixSteps(int from, int to, int unit, int target) {
    if (unit == target) {
        std::vector<PrefixStep> out;
        hop(out, from, to, unit);
        return out;
    }
    const auto via = [&](int a, int b) {
        std::vector<PrefixStep> out;
        hop(out, from, a, unit);
        out.push_back({size(a, unit) - size(b, target), b, target, 0, a, unit});
        hop(out, b, to, target);
        return out;
    };
    int a = base, b = base, count = int(via(base, base).size()) + 1;
    for (int i = 0; i < 13; ++i) {
        for (int j = 0; j < 13; ++j) {
            if ((i != from && j != to) || size(i, unit) != size(j, target)) continue;
            const int steps = 1 + (i != from) * ((i != base) + (from != base)) +
                              (j != to) * ((j != base) + (to != base));
            if (steps < count) { a = i; b = j; count = steps; }
        }
    }
    return via(a, b);
}

struct Step { const char *numerator; int from; const char *denominator; int to; };

inline std::vector<Step> chain(int type, int from, int to) {
    const Unit *u = types[type].units;
    std::vector<int> parents;
    for (int i = to; i >= 0; i = u[i].parent) parents.push_back(i);
    std::vector<Step> steps;
    auto common = std::find(parents.begin(), parents.end(), from);
    while (common == parents.end()) {
        const int p = u[from].parent;
        steps.push_back({u[from].b, p, u[from].a, from});
        from = p;
        common = std::find(parents.begin(), parents.end(), from);
    }
    while (common != parents.begin()) {
        const int i = *--common;
        steps.push_back({u[i].a, i, u[i].b, u[i].parent});
    }
    return steps;
}

struct Ratio {
    bool neg;
    string num, den;
    int power;
};

inline Ratio rationalAdd(const Ratio &r, const Decimal &c) {
    const int p = std::min(r.power, c.power);
    const string a = r.num == "0" ? r.num : r.num + string(r.power - p, '0');
    const string b = multiply(c.digits, r.den) + string(c.power - p, '0');
    if (r.neg == c.neg) return {r.neg, add(a, b), r.den, p};
    if (compare(a, b) < 0) return {c.neg, subtract(b, a), r.den, p};
    const string difference = subtract(a, b);
    return {r.neg && difference != "0", difference, r.den, p};
}

inline int lead(const Ratio &r) {
    const int k = int(r.num.size()) - int(r.den.size());
    const int cmp = k >= 0 ? compare(r.num, r.den + string(k, '0')) : compare(r.num + string(-k, '0'), r.den);
    return r.power + k - (cmp < 0);
}

inline Decimal roundRatio(const Ratio &r, bool significant, int precision) {
    if (r.num == "0") {
        const int p = significant ? 0 : std::min(0, precision);
        return {false, string(1 - p, '0'), p};
    }
    const int sf = significant ? precision : lead(r) - precision + 1;
    if (sf <= 0) {
        if (sf == 0 && divide(r.num, r.den, 6).digits[0] >= '5') return {r.neg, "1", precision};
        return roundRatio({false, "0", "1", 0}, false, precision);
    }
    auto v = divide(r.num, r.den, sf);
    v.neg = r.neg;
    v.power += r.power;
    if (!significant && v.power > precision) {
        v.digits += string(v.power - precision, '0');
        v.power = precision;
    }
    return v;
}

struct TempStep { string operation; Decimal value; string note; };
inline constexpr const char *tempFormulas[3][3] = {
    {"", "F = C x 9/5 + 32", "K = C + 273.15"},
    {"C = (F - 32) x 5/9", "", "K = (F - 32) x 5/9 + 273.15"},
    {"C = K - 273.15", "F = (K - 273.15) x 9/5 + 32", ""}
};

inline Decimal runTemperature(const Decimal &v, int from, int to, std::vector<TempStep> *work = nullptr,
                              bool *negative = nullptr) {
    Ratio r{v.neg, v.digits, "1", v.power};
    bool significant = false;
    int precision = v.power;
    const auto record = [&](const string &operation) {
        if (!work) return;
        static constexpr const char *places[] = {"thousandths", "hundredths", "tenths", "ones", "tens", "hundreds"};
        const string note = significant ? std::to_string(precision) + " s.f." :
                            -3 <= precision && precision <= 2 ? places[precision + 3] : "10^" + std::to_string(precision);
        work->push_back({operation, roundRatio(r, significant, precision), note});
    };
    const auto scale = [&](const char *a, const char *b) {
        if (!significant && r.num != "0") { precision = lead(r) - precision + 1; significant = true; }
        r.num = multiply(r.num, a);
        r.den = multiply(r.den, b);
        if (work) record(string("x ") + a + "/" + b);
    };
    const auto offset = [&](bool neg, const char *d, int p) {
        if (significant && r.num != "0") { precision = lead(r) - precision + 1; significant = false; }
        r = rationalAdd(r, {neg, d, p});
        if (work) record(string(neg ? "- " : "+ ") + plain({false, d, p}));
    };
    if (from != to) {
        if (from == 2) offset(true, "27315", -2);
        if (from == 1) { offset(true, "32", 0); scale("5", "9"); }
        if (to == 1) { scale("9", "5"); offset(false, "32", 0); }
        if (to == 2) offset(false, "27315", -2);
    }
    if (negative) {
        *negative = r.neg && r.num != "0";
        return {};
    }
    auto out = roundRatio(r, significant, precision);
    out.ambiguous = v.ambiguous;
    return out;
}

inline Result convert(const string &input, int type, int from, int to, std::vector<TempStep> *work = nullptr) {
    string error;
    const Decimal v = parse(input, error);
    if (!error.empty()) return {{}, 0, 0, error};
    if (type == temperature) {
        bool below;
        runTemperature(v, from, 2, nullptr, &below);
        if (below) return {{}, 0, 0, "Below absolute zero"};
        return result(runTemperature(v, from, to, work));
    }
    if (v.digits == "0") return result(v);
    string num = v.digits, den = "1";
    int p = v.power;
    for (const auto &step : chain(type, from, to)) {
        const auto a = parse(step.numerator, error), b = parse(step.denominator, error);
        num = multiply(num, a.digits);
        den = multiply(den, b.digits);
        p += a.power - b.power;
    }
    auto rounded = divide(num, den, int(v.digits.size()));
    rounded.neg = v.neg;
    rounded.power += p;
    rounded.ambiguous = v.ambiguous;
    return result(rounded);
}
}
