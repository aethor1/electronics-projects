#pragma once
#include <cmath>
#include <stdint.h>
#include <stdio.h>
#include <string>

namespace school {

constexpr double kPi = 3.14159265358979323846;

class MathReader {
public:
    static bool read(const std::string &text, double &out) {
        MathReader reader(text);
        double value = 0;
        if (!reader.sum(value) || reader.at_ != text.size() || !std::isfinite(value)) return false;
        out = value;
        return true;
    }

private:
    explicit MathReader(const std::string &text) : text_(text) {}

    bool take(const char *token) {
        const size_t size = std::char_traits<char>::length(token);
        if (text_.compare(at_, size, token)) return false;
        at_ += size;
        return true;
    }
    bool minus() { return take("−") || take("-"); }
    bool sum(double &out) {
        const bool negative = minus();
        if (!product(out)) return false;
        if (negative) out = -out;
        for (;;) {
            double next = 0;
            if (take("+")) {
                if (!product(next)) return false;
                out += next;
            } else if (minus()) {
                if (!product(next)) return false;
                out -= next;
            } else return true;
        }
    }
    bool product(double &out) {
        if (!factor(out)) return false;
        for (;;) {
            double next = 0;
            if (take("/")) {
                if (!factor(next) || next == 0) return false;
                out /= next;
            } else if (startsFactor()) {
                if (!factor(next)) return false;
                out *= next;
            } else return true;
        }
    }
    bool startsFactor() const {
        return !text_.compare(at_, 3, "√") || !text_.compare(at_, 2, "π") || !text_.compare(at_, 1, "(") || digit();
    }
    bool digit() const { return at_ < text_.size() && ((text_[at_] >= '0' && text_[at_] <= '9') || text_[at_] == '.'); }
    bool factor(double &out) {
        if (take("√")) {
            if (!factor(out) || out < 0) return false;
            out = std::sqrt(out);
            return true;
        }
        if (take("π")) { out = kPi; return true; }
        if (take("(")) return sum(out) && take(")");
        if (!digit()) return false;
        double place = 1;
        bool point = false, any = false;
        out = 0;
        for (; digit(); ++at_) {
            if (text_[at_] == '.') {
                if (point) return false;
                point = true;
                continue;
            }
            any = true;
            out = out * 10 + (text_[at_] - '0');
            if (point) place *= 10;
        }
        out /= place;
        return any;
    }

    const std::string &text_;
    size_t at_ = 0;
};

inline double tidy(double v) { return std::fabs(v) < 1e-11 ? 0 : v; }

inline std::string withMinus(std::string text) {
    if (!text.empty() && text[0] == '-') text.replace(0, 1, "−");
    return text;
}

inline std::string decimal(double v, int places = 4) {
    v = tidy(v);
    char text[48];
    const double size = std::fabs(v);
    if (size && (size >= 1e9 || size < 0.001)) {
        snprintf(text, sizeof(text), "%.4e", v);
        std::string mantissa(text);
        const size_t e = mantissa.find('e');
        const int power = std::stoi(mantissa.substr(e + 1));
        mantissa.resize(e);
        while (mantissa.back() == '0') mantissa.pop_back();
        if (mantissa.back() == '.') mantissa.pop_back();
        static const char *const raised[] = {"⁰", "¹", "²", "³", "⁴", "⁵", "⁶", "⁷", "⁸", "⁹"};
        std::string up = power < 0 ? "⁻" : "";
        for (const char c : std::to_string(power < 0 ? -power : power)) up += raised[c - '0'];
        return withMinus(mantissa) + "×10" + up;
    }
    snprintf(text, sizeof(text), "%.*f", places, v);
    std::string out(text);
    if (out.find('.') != std::string::npos) {
        while (out.back() == '0') out.pop_back();
        if (out.back() == '.') out.pop_back();
    }
    return out == "-0" ? "0" : withMinus(out);
}

inline bool ratio(double v, int64_t most, int64_t &top, int64_t &bottom) {
    if (!std::isfinite(v) || std::fabs(v) > 1e9) return false;
    double x = v;
    int64_t h0 = 1, h1 = 0, k0 = 0, k1 = 1;
    for (int i = 0; i < 24; ++i) {
        const double whole = std::floor(x);
        if (std::fabs(whole) > 1e9) return false;
        const int64_t h = int64_t(whole) * h0 + h1, k = int64_t(whole) * k0 + k1;
        if (k > most) return false;
        h1 = h0; h0 = h; k1 = k0; k0 = k;
        if (std::fabs(v - double(h) / double(k)) <= 6e-14 * std::fmax(1, std::fabs(v))) {
            top = h; bottom = k;
            return true;
        }
        x = 1 / (x - whole);
    }
    return false;
}

inline std::string fraction(int64_t top, int64_t bottom, const std::string &sign) {
    std::string out = top < 0 ? "−" : "";
    const int64_t size = top < 0 ? -top : top;
    if (size != 1 || sign.empty()) out += std::to_string(size);
    out += sign;
    if (bottom != 1) out += "/" + std::to_string(bottom);
    return out;
}

inline std::string radical(double v, const std::string &suffix) {
    int64_t p, q;
    if (!ratio(v * v, 400, p, q) || p > 100000000) return "";
    int64_t inside = p * q, outside = 1;
    for (int64_t k = 2; k * k <= inside; ++k)
        while (inside % (k * k) == 0) { inside /= k * k; outside *= k; }
    if (inside == 1 || inside > 99999) return "";
    int64_t a = outside, b = q;
    while (b) { const int64_t r = a % b; a = b; b = r; }
    outside /= a; q /= a;
    return fraction(v < 0 ? -outside : outside, q, suffix + "√" + std::to_string(inside));
}

inline std::string exact(double v) {
    v = tidy(v);
    int64_t p, q;
    if (ratio(v, 400, p, q)) return fraction(p, q, "");
    const std::string out = radical(v, "");
    if (!out.empty()) return out;
    if (ratio(v / kPi, 400, p, q)) return fraction(p, q, "π");
    return radical(v / kPi, "π");
}

inline bool shortDecimal(double v) {
    const double scaled = v * 10000;
    return std::fabs(v) < 1e9 && std::fabs(scaled - std::round(scaled)) < 1e-7 && (v == 0 || std::fabs(v) >= 0.001);
}

inline std::string brief(double v) {
    v = tidy(v);
    if (shortDecimal(v)) return decimal(v);
    const std::string out = exact(v);
    return out.empty() ? decimal(v) : out;
}

inline std::string show(double v) {
    v = tidy(v);
    if (shortDecimal(v)) return decimal(v);
    const std::string out = exact(v);
    return out.empty() ? "≈ " + decimal(v) : out + " ≈ " + decimal(v);
}

inline std::string degrees(double v) {
    v = std::fabs(v - std::round(v)) < 1e-9 ? std::round(v) : v;
    const double scaled = v * 100;
    return (std::fabs(scaled - std::round(scaled)) < 1e-7 ? "" : "≈ ") + decimal(v, 2) + "°";
}

}
