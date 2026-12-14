#pragma once
#include <cstdint>
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace calc::chem {
struct Element { const char *symbol, *name, *precise, *classMass; bool nonmetal; };
inline constexpr Element elements[] = {
    {"H", "Hydrogen", "1.008", "1.008", true},
    {"He", "Helium", "4.002602", "4.003", true},
    {"Li", "Lithium", "6.94", "6.94", false},
    {"Be", "Beryllium", "9.0121831", "9.01", false},
    {"B", "Boron", "10.81", "10.81", true},
    {"C", "Carbon", "12.011", "12.01", true},
    {"N", "Nitrogen", "14.007", "14.01", true},
    {"O", "Oxygen", "15.999", "16.00", true},
    {"F", "Fluorine", "18.998403163", "19.00", true},
    {"Ne", "Neon", "20.1797", "20.18", true},
    {"Na", "Sodium", "22.98976928", "22.99", false},
    {"Mg", "Magnesium", "24.305", "24.31", false},
    {"Al", "Aluminum", "26.9815385", "26.98", false},
    {"Si", "Silicon", "28.085", "28.09", true},
    {"P", "Phosphorus", "30.973761998", "30.97", true},
    {"S", "Sulfur", "32.06", "32.07", true},
    {"Cl", "Chlorine", "35.45", "35.44", true},
    {"Ar", "Argon", "39.948", "39.95", true},
    {"K", "Potassium", "39.0983", "39.10", false},
    {"Ca", "Calcium", "40.078", "40.08", false},
    {"Sc", "Scandium", "44.955908", "44.96", false},
    {"Ti", "Titanium", "47.867", "47.87", false},
    {"V", "Vanadium", "50.9415", "50.95", false},
    {"Cr", "Chromium", "51.9961", "52", false},
    {"Mn", "Manganese", "54.938044", "54.94", false},
    {"Fe", "Iron", "55.845", "55.85", false},
    {"Co", "Cobalt", "58.933194", "58.93", false},
    {"Ni", "Nickel", "58.6934", "58.69", false},
    {"Cu", "Copper", "63.546", "63.55", false},
    {"Zn", "Zinc", "65.38", "65.41", false},
    {"Ga", "Gallium", "69.723", "69.72", false},
    {"Ge", "Germanium", "72.630", "72.64", true},
    {"As", "Arsenic", "74.921595", "74.92", true},
    {"Se", "Selenium", "78.971", "78.96", true},
    {"Br", "Bromine", "79.904", "79.9", true},
    {"Kr", "Krypton", "83.798", "83.80", true},
    {"Rb", "Rubidium", "85.4678", "85.47", false},
    {"Sr", "Strontium", "87.62", "87.62", false},
    {"Y", "Yttrium", "88.90584", "88.91", false},
    {"Zr", "Zirconium", "91.224", "91.22", false},
    {"Nb", "Niobium", "92.90637", "92.91", false},
    {"Mo", "Molybdenum", "95.95", "95.94", false},
    {"Tc", "Technetium", "98", "(98)", false},
    {"Ru", "Ruthenium", "101.07", "101.07", false},
    {"Rh", "Rhodium", "102.90550", "102.91", false},
    {"Pd", "Palladium", "106.42", "106.42", false},
    {"Ag", "Silver", "107.8682", "107.87", false},
    {"Cd", "Cadmium", "112.414", "112.41", false},
    {"In", "Indium", "114.818", "114.82", false},
    {"Sn", "Tin", "118.710", "118.71", false},
    {"Sb", "Antimony", "121.760", "121.76", true},
    {"Te", "Tellurium", "127.60", "127.6", true},
    {"I", "Iodine", "126.90447", "126.9", true},
    {"Xe", "Xenon", "131.293", "131.29", true},
    {"Cs", "Cesium", "132.90545196", "132.91", false},
    {"Ba", "Barium", "137.327", "137.33", false},
    {"La", "Lanthanum", "138.90547", "138.91", false},
    {"Ce", "Cerium", "140.116", "140.12", false},
    {"Pr", "Praseodymium", "140.90766", "140.91", false},
    {"Nd", "Neodymium", "144.242", "144.27", false},
    {"Pm", "Promethium", "145", "(145)", false},
    {"Sm", "Samarium", "150.36", "150.36", false},
    {"Eu", "Europium", "151.964", "151.96", false},
    {"Gd", "Gadolinium", "157.25", "157.25", false},
    {"Tb", "Terbium", "158.92535", "158.93", false},
    {"Dy", "Dysprosium", "162.500", "162.5", false},
    {"Ho", "Holmium", "164.93033", "164.93", false},
    {"Er", "Erbium", "167.259", "167.26", false},
    {"Tm", "Thulium", "168.93422", "168.93", false},
    {"Yb", "Ytterbium", "173.045", "173.04", false},
    {"Lu", "Lutetium", "174.9668", "174.97", false},
    {"Hf", "Hafnium", "178.49", "178.49", false},
    {"Ta", "Tantalum", "180.94788", "180.95", false},
    {"W", "Tungsten", "183.84", "183.84", false},
    {"Re", "Rhenium", "186.207", "186.21", false},
    {"Os", "Osmium", "190.23", "190.23", false},
    {"Ir", "Iridium", "192.217", "192.22", false},
    {"Pt", "Platinum", "195.084", "195.08", false},
    {"Au", "Gold", "196.966569", "196.97", false},
    {"Hg", "Mercury", "200.592", "200.59", false},
    {"Tl", "Thallium", "204.38", "204.38", false},
    {"Pb", "Lead", "207.2", "207.2", false},
    {"Bi", "Bismuth", "208.98040", "208.98", false},
    {"Po", "Polonium", "209", "(209)", false},
    {"At", "Astatine", "210", "(210)", true},
    {"Rn", "Radon", "222", "(222)", true},
    {"Fr", "Francium", "223", "(223)", false},
    {"Ra", "Radium", "226", "(226)", false},
    {"Ac", "Actinium", "227", "(227)", false},
    {"Th", "Thorium", "232.0377", "232.04", false},
    {"Pa", "Protactinium", "231.03588", "231.04", false},
    {"U", "Uranium", "238.02891", "238.03", false},
    {"Np", "Neptunium", "237", "(237)", false},
    {"Pu", "Plutonium", "244", "(244)", false},
    {"Am", "Americium", "243", "(243)", false},
    {"Cm", "Curium", "247", "(247)", false},
    {"Bk", "Berkelium", "247", "(247)", false},
    {"Cf", "Californium", "251", "(251)", false},
    {"Es", "Einsteinium", "252", "(252)", false},
    {"Fm", "Fermium", "257", "(257)", false},
    {"Md", "Mendelevium", "258", "(258)", false},
    {"No", "Nobelium", "259", "(259)", false},
    {"Lr", "Lawrencium", "262", "(262)", false},
    {"Rf", "Rutherfordium", "267", "(261)", false},
    {"Db", "Dubnium", "268", "(262)", false},
    {"Sg", "Seaborgium", "269", "(266)", false},
    {"Bh", "Bohrium", "270", "(264)", false},
    {"Hs", "Hassium", "269", "(277)", false},
    {"Mt", "Meitnerium", "278", "(268)", false},
    {"Ds", "Darmstadtium", "281", "(271)", false},
    {"Rg", "Roentgenium", "282", "(272)", false},
    {"Cn", "Copernicium", "285", "(285)", false},
    {"Nh", "Nihonium", "286", "(289)", false},
    {"Fl", "Flerovium", "289", "(289)", false},
    {"Mc", "Moscovium", "290", "(290)", false},
    {"Lv", "Livermorium", "293", "(293)", false},
    {"Ts", "Tennessine", "294", "(294)", true},
    {"Og", "Oganesson", "294", "(294)", true},
};
inline constexpr int common[] = {1, 6, 7, 8, 11, 17, 19, 20, 12, 16, 15, 26, 29, 30, 13, 35, 53, 9, 47, 3, 56, 25, 24, 27, 28, 82, 50, 80, 79, 14, 2, 10, 18, 36, 54, 5, 4, 38, 55, 37, 22, 23, 48, 78, 33, 34, 92, 31, 32, 51, 83, 74, 42, 86, 88, 87, 46, 40, 81};

inline int atomicNumber(std::string_view symbol) {
    for (int i = 0; i < 118; ++i)
        if (symbol == elements[i].symbol) return i + 1;
    return 0;
}

inline std::vector<int> candidates(char letter) {
    std::vector<int> out;
    const auto append = [&](int z) {
        if (elements[z - 1].symbol[0] == letter &&
            std::find(out.begin(), out.end(), z) == out.end()) out.push_back(z);
    };
    if (const int z = atomicNumber(std::string_view(&letter, 1))) append(z);
    for (int z : common) append(z);
    for (int z = 1; z <= 118; ++z) append(z);
    return out;
}
}
