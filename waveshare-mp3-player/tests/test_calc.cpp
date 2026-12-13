#include "../src/school/MolesCore.h"
#include "../src/school/UnitsCore.h"
#include "../src/school/AtomsCore.h"
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

using std::string;
using Fields = std::vector<string>;

struct Output {
    Fields fields;
    void add(const string &s) { fields.push_back(s); }
    void add(const char *s) { fields.emplace_back(s); }
    template <typename T> void add(T value) { fields.push_back(std::to_string(value)); }
    template <typename... T> void put(const T &...items) { (add(items), ...); }
    void real(double value) {
        uint64_t bits;
        static_assert(sizeof(value) == sizeof(bits));
        std::memcpy(&bits, &value, sizeof(bits));
        add(bits);
    }
    uint64_t signature() const {
        uint64_t h = 14695981039346656037ull;
        for (size_t i = 0; i < fields.size(); ++i) {
            if (i) h = (h ^ 31) * 1099511628211ull;
            for (const unsigned char c : fields[i]) h = (h ^ c) * 1099511628211ull;
        }
        return h;
    }
};

static Fields split(const string &line) {
    Fields fields;
    size_t start = 0;
    for (;;) {
        const auto tab = line.find('\t', start);
        fields.push_back(line.substr(start, tab - start));
        if (tab == string::npos) return fields;
        start = tab + 1;
    }
}

static void compoundFields(Output &o, const calc::moles::Compound &c) {
    using namespace calc::moles;
    o.put("ok", c.formula, c.particle, molarMass(c).text);
    for (const auto &el : c.elements)
        o.put(calc::chem::elements[el.z - 1].symbol, el.count, elementMass(el.z).text);
}

static Output moles(const Fields &in) {
    using namespace calc::moles;
    Output o;
    if (in[0] == "lazy") {
        const auto parsed = parseSymbols(in[1]);
        if (!parsed.error.empty()) { o.put("error", parsed.error); return o; }
        std::vector<ElementCount> els;
        Count n = std::stoull(in[2]);
        for (int z : parsed.elements) els.push_back({z, n++});
        const auto c = fromCounts(els);
        if (!c.error.empty()) o.put("error", c.error);
        else compoundFields(o, c);
        return o;
    }
    auto c = parseFormula(in[1]);
    const int particle = std::stoi(in[7]);
    if (particle >= 0) c.particle = Particle(particle);
    const Entity given{Unit(std::stoi(in[3])), std::stoi(in[4])};
    const Entity find{Unit(std::stoi(in[5])), std::stoi(in[6])};
    const auto r = solve(c, in[2], given, find);
    if (!r.error.empty()) { o.put("error", r.error); return o; }
    compoundFields(o, c);
    o.real(r.value);
    o.put(r.sf, r.given.sf, r.given.ambiguous, r.capped, r.given.text, r.answer, r.full,
          unitLabel(c, given, true), unitLabel(c, find));
    for (const auto &step : r.steps) {
        for (const auto *term : {&step.top, &step.bottom}) {
            o.real(term->value);
            o.put(term->number, term->entity.unit, term->entity.z);
        }
    }
    return o;
}

static Output units(const Fields &in) {
    using namespace calc::units;
    Output o;
    const int type = std::stoi(in[0]), from = std::stoi(in[1]), to = std::stoi(in[2]);
    const int unit = type ? 0 : std::stoi(in[3]), target = type ? 0 : std::stoi(in[4]);
    std::vector<TempStep> work;
    const Result r = type ? convert(in[3], type, from, to, &work) : convertPrefix(in[5], from, to, unit, target);
    if (!r.error.empty()) { o.put("error", r.error); return o; }
    const auto &v = r.value;
    o.put("ok", v.neg, v.digits, v.power, r.sf, v.ambiguous, v.digits.find_first_not_of('0') == string::npos,
          plain(v), scientific(v), best(v));
    if (!type) {
        o.add(r.shift);
        for (const auto &s : prefixSteps(from, to, unit, target))
            o.put(s.numerator, s.np, s.nu, s.denominator, s.dp, s.du);
    } else if (type == temperature) {
        o.add(tempFormulas[from][to]);
        for (const auto &s : work) o.put(s.operation, s.value.neg, s.value.digits, s.value.power, s.note);
    } else for (const auto &s : chain(type, from, to)) o.put(s.numerator, s.from, s.denominator, s.to);
    return o;
}

static Output atoms(const Fields &in) {
    using namespace calc::atoms;
    Output o;
    if (in[0] == "letter") {
        o.add("ok");
        for (int z : calc::chem::candidates(in[1][0])) o.add(calc::chem::elements[z - 1].symbol);
        return o;
    }
    Values typed;
    for (int i = 0; i < FieldCount; ++i)
        if (in[i + 1] != "_") typed[i] = std::stoll(in[i + 1]);
    const auto r = solve(typed);
    if (!r.error.empty()) o.put("error", r.error);
    else if (!r.fields[Z]) o.add("empty");
    else {
        o.add("ok");
        for (const auto &n : r.fields) o.add(*n);
        const int z = int(*r.fields[Z]), q = int(*r.fields[Charge]);
        const auto &el = calc::chem::elements[z - 1];
        o.put(r.estimated, el.symbol, el.name, el.classMass, estimate(z), chargeText(q), chargeSup(q), kind(q));
    }
    return o;
}

static int verify(const string &dir, const char *app, Output (*run)(const Fields &)) {
    std::ifstream source(dir + "/" + app + ".tsv");
    string line;
    int rows = 0, failed = 0;
    int errors = 0;
    while (std::getline(source, line)) {
        ++rows;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        auto fields = split(line);
        const auto want = std::stoull(fields.back(), nullptr, 16);
        fields.pop_back();
        const Output actual = run(fields);
        if (actual.fields.front() == "error") ++errors;
        if (actual.signature() == want) continue;
        if (++failed <= 10) {
            std::cerr << app << " row " << rows << ": " << line << "\n  C++";
            for (const auto &field : actual.fields) std::cerr << " | " << field;
            std::cerr << '\n';
        }
    }
    std::cout << app << ": " << rows - failed << '/' << rows << " match (" << errors << " error cases)\n";
    return failed || rows < 3000 || !errors;
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    const int m = verify(argv[1], "moles", moles);
    const int u = verify(argv[1], "units", units);
    const int a = verify(argv[1], "atoms", atoms);
    return m || u || a;
}
