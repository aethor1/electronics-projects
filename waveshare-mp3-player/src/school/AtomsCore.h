#pragma once
#include "ChemData.h"
#include <array>
#include <cstdint>
#include <limits>
#include <optional>

namespace calc::atoms {
enum Field { Symbol, Z, A, Protons, Neutrons, Electrons, Charge, FieldCount };
using Values = std::array<std::optional<int64_t>, FieldCount>;

inline int estimate(int z) {
    const std::string mass = chem::elements[z - 1].classMass;
    const auto dot = mass.find('.');
    return std::stoi(mass.substr(mass.front() == '(' ? 1 : 0)) +
           (dot != std::string::npos && mass[dot + 1] >= '5');
}

inline std::string chargeText(int64_t q) {
    return (q > 0 ? "+" : "") + std::to_string(q);
}

inline std::string chargeSup(int64_t q) {
    if (!q) return {};
    const std::string number = std::to_string(q);
    return (q == 1 || q == -1 ? "" : number.substr(q < 0)) + (q < 0 ? "-" : "+");
}

inline const char *kind(int64_t q) {
    return q == 0 ? "neutral atom" : q > 0 ? "cation" : "anion";
}

struct Result {
    Values fields{};
    bool estimated = false;
    std::string error;
};

inline Result solve(const Values &g) {
    const auto fail = [](const std::string &error) { return Result{{}, false, error}; };
    const auto max = std::numeric_limits<int64_t>::max();
    const auto min = std::numeric_limits<int64_t>::min();
    for (const auto &v : g)
        if (v && (*v < min / 2 || *v > max / 2)) return fail("Number is too large");
    const std::pair<const char *, std::optional<int64_t>> sources[] = {
        {"Sym", g[Symbol]}, {"Z", g[Z]}, {"p", g[Protons]},
        {"A-n", g[A] && g[Neutrons] ? std::optional<int64_t>(*g[A] - *g[Neutrons]) : std::nullopt},
        {"e+chg", g[Electrons] && g[Charge] ? std::optional<int64_t>(*g[Electrons] + *g[Charge]) : std::nullopt}
    };
    const char *first = nullptr;
    int64_t z = 0;
    for (const auto &[name, value] : sources) {
        if (!value) continue;
        if (!first) { first = name; z = *value; }
        else if (*value != z)
            return fail(std::string(first) + " says Z=" + std::to_string(z) + ", " +
                        name + " says " + std::to_string(*value));
    }
    if (!first) return {};
    if (z < 1 || z > 118) return fail("No element has Z=" + std::to_string(z));
    const bool estimated = !g[A] && !g[Neutrons];
    const int64_t a = g[A].value_or(g[Neutrons] ? z + *g[Neutrons] : estimate(int(z)));
    if (a < z) return fail("A can't be less than Z=" + std::to_string(z));
    const int64_t q = g[Charge].value_or(g[Electrons] ? z - *g[Electrons] : 0);
    if (z - q < 0) return fail("Charge can't be over +" + std::to_string(z));
    return {{z, z, a, z, a - z, z - q, q}, estimated, {}};
}
}
