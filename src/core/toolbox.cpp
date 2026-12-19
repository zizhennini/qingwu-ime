// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
#include "toolbox.h"

#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <locale>
#include <random>
#include <sstream>

namespace qingwu {
namespace {

bool is_digit(char ch) { return ch >= '0' && ch <= '9'; }

bool is_hex_digit(char ch) {
    return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') ||
           (ch >= 'A' && ch <= 'F');
}

class CalculatorParser {
public:
    explicit CalculatorParser(const std::string& input) : input_(input) {}

    bool evaluate(double* result) {
        if (input_.empty()) return false;
        double value = 0.0;
        if (!expression(&value)) return false;
        if (pos_ != input_.size()) return false;
        if (!std::isfinite(value)) return false;
        *result = value;
        return true;
    }

private:
    bool expression(double* out) {
        if (!term(out)) return false;
        while (pos_ < input_.size() &&
               (input_[pos_] == '+' || input_[pos_] == '-')) {
            const char op = input_[pos_++];
            double rhs = 0.0;
            if (!term(&rhs)) return false;
            *out = op == '+' ? *out + rhs : *out - rhs;
            if (!std::isfinite(*out)) return false;
        }
        return true;
    }

    bool term(double* out) {
        if (!unary(out)) return false;
        while (pos_ < input_.size() &&
               (input_[pos_] == '*' || input_[pos_] == '/')) {
            const char op = input_[pos_++];
            double rhs = 0.0;
            if (!unary(&rhs)) return false;
            if (op == '/' && rhs == 0.0) return false;
            *out = op == '*' ? *out * rhs : *out / rhs;
            if (!std::isfinite(*out)) return false;
        }
        return true;
    }

    bool unary(double* out) {
        if (pos_ < input_.size() &&
            (input_[pos_] == '+' || input_[pos_] == '-')) {
            const char op = input_[pos_++];
            double value = 0.0;
            if (!unary(&value)) return false;
            *out = op == '-' ? -value : value;
            return std::isfinite(*out);
        }
        return power(out);
    }

    // Right-associative exponentiation; exponent may carry a unary sign.
    bool power(double* out) {
        if (!postfix(out)) return false;
        if (pos_ < input_.size() && input_[pos_] == '^') {
            ++pos_;
            double rhs = 0.0;
            if (!unary(&rhs)) return false;
            *out = std::pow(*out, rhs);
            if (!std::isfinite(*out)) return false;
        }
        return true;
    }

    bool postfix(double* out) {
        if (!primary(out)) return false;
        while (pos_ < input_.size() && input_[pos_] == '%') {
            ++pos_;
            *out /= 100.0;
        }
        return std::isfinite(*out);
    }

    bool primary(double* out) {
        if (pos_ >= input_.size()) return false;
        if (input_[pos_] == '(') {
            ++pos_;
            if (!expression(out)) return false;
            if (pos_ >= input_.size() || input_[pos_] != ')') return false;
            ++pos_;
            return true;
        }
        const std::size_t start = pos_;
        bool digits = false;
        while (pos_ < input_.size() && is_digit(input_[pos_])) {
            ++pos_;
            digits = true;
        }
        if (pos_ < input_.size() && input_[pos_] == '.') {
            ++pos_;
            while (pos_ < input_.size() && is_digit(input_[pos_])) {
                ++pos_;
                digits = true;
            }
        }
        if (!digits) return false;
        const std::string token = input_.substr(start, pos_ - start);
        errno = 0;
        char* end = nullptr;
        const double value = std::strtod(token.c_str(), &end);
        if (errno == ERANGE || end == token.c_str() ||
            static_cast<std::size_t>(end - token.c_str()) != token.size() ||
            !std::isfinite(value)) {
            return false;
        }
        *out = value;
        return true;
    }

    const std::string& input_;
    std::size_t pos_ = 0;
};

std::string format_number(double value) {
    if (!std::isfinite(value)) return {};
    if (value == 0.0) value = 0.0;  // normalise -0 to 0
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(12) << value;
    return out.str();
}

std::string four_digit_group(int group) {
    static const char* const kDigits[] = {"零", "壹", "贰", "叁", "肆",
                                          "伍", "陆", "柒", "捌", "玖"};
    static const int kWeights[] = {1000, 100, 10, 1};
    static const char* const kUnits[] = {"仟", "佰", "拾", ""};
    std::string out;
    bool pending_zero = false;
    for (int i = 0; i < 4; ++i) {
        const int digit = (group / kWeights[i]) % 10;
        if (digit == 0) {
            if (!out.empty()) pending_zero = true;
            continue;
        }
        if (pending_zero) {
            out += "零";
            pending_zero = false;
        }
        out += kDigits[digit];
        out += kUnits[i];
    }
    return out;
}

}  // namespace

bool is_calculator_expression_char(char ch) {
    return is_digit(ch) || ch == '.' || ch == '(' || ch == ')' ||
           ch == '+' || ch == '-' || ch == '*' || ch == '/' || ch == '^' ||
           ch == '%';
}

std::string evaluate_calculator(const std::string& expression) {
    CalculatorParser parser(expression);
    double value = 0.0;
    if (!parser.evaluate(&value)) return {};
    return format_number(value);
}

bool is_rmb_amount_char(char ch) { return is_digit(ch) || ch == '.'; }

std::string rmb_uppercase(const std::string& amount) {
    if (amount.empty() || amount.size() > 40) return {};
    for (char ch : amount) {
        if (!is_rmb_amount_char(ch)) return {};
    }
    const std::size_t dot = amount.find('.');
    if (dot != std::string::npos &&
        amount.find('.', dot + 1) != std::string::npos) {
        return {};
    }
    std::string integer = dot == std::string::npos ? amount
                                                    : amount.substr(0, dot);
    std::string fraction = dot == std::string::npos ? std::string{}
                                                     : amount.substr(dot + 1);
    if (integer.empty() && fraction.empty()) return {};
    if (dot != std::string::npos && fraction.empty()) return {};
    if (fraction.size() > 2) return {};
    if (integer.empty()) integer = "0";

    const std::size_t first_nonzero = integer.find_first_not_of('0');
    integer = first_nonzero == std::string::npos ? "0"
                                                 : integer.substr(first_nonzero);
    if (integer.size() > 12) return {};

    static const char* const kDigits[] = {"零", "壹", "贰", "叁", "肆",
                                          "伍", "陆", "柒", "捌", "玖"};
    static const char* const kGroupUnits[] = {"", "万", "亿"};
    const bool integer_zero = integer == "0";
    std::string integer_upper;
    if (!integer_zero) {
        const std::string padded(
            (4 - integer.size() % 4) % 4, '0');
        const std::string groups = padded + integer;
        const std::size_t group_count = groups.size() / 4;
        if (group_count > 3) return {};
        bool pending_zero = false;
        for (std::size_t i = 0; i < group_count; ++i) {
            const int group =
                std::stoi(groups.substr(i * 4, 4));
            if (group == 0) {
                if (!integer_upper.empty()) pending_zero = true;
                continue;
            }
            if (!integer_upper.empty() && (pending_zero || group < 1000)) {
                integer_upper += "零";
            }
            integer_upper += four_digit_group(group);
            integer_upper += kGroupUnits[group_count - 1 - i];
            pending_zero = false;
        }
    }

    const int jiao = fraction.size() >= 1 ? fraction[0] - '0' : 0;
    const int fen = fraction.size() >= 2 ? fraction[1] - '0' : 0;
    if (integer_zero && jiao == 0 && fen == 0) return "零元整";

    std::string out = integer_zero ? std::string{}
                                   : integer_upper + "元";
    if (jiao == 0 && fen == 0) {
        out += "整";
        return out;
    }
    if (jiao == 0) {
        if (!integer_zero) out += "零";
        out += kDigits[fen];
        out += "分";
        return out;
    }
    out += kDigits[jiao];
    out += "角";
    if (fen != 0) {
        out += kDigits[fen];
        out += "分";
    }
    return out;
}

std::string unicode_character(const std::string& input) {
    if (input.empty()) return {};
    std::string hex = input;
    if (hex.size() >= 2 && hex[0] == '0' &&
        (hex[1] == 'x' || hex[1] == 'X')) {
        hex.erase(0, 2);
    } else if (hex.size() >= 2 && (hex[0] == 'u' || hex[0] == 'U') &&
               hex[1] == '+') {
        hex.erase(0, 2);
    }
    if (hex.empty() || hex.size() > 6) return {};
    std::uint32_t codepoint = 0;
    for (char ch : hex) {
        if (!is_hex_digit(ch)) return {};
        const std::uint32_t digit =
            ch >= '0' && ch <= '9'
                ? static_cast<std::uint32_t>(ch - '0')
                : static_cast<std::uint32_t>(
                      (ch >= 'a' ? ch - 'a' : ch - 'A') + 10);
        codepoint = (codepoint << 4) | digit;
    }
    if (codepoint == 0 || codepoint > 0x10ffff ||
        (codepoint >= 0xd800 && codepoint <= 0xdfff) ||
        codepoint < 0x20 || (codepoint >= 0x7f && codepoint <= 0x9f)) {
        return {};
    }
    std::string out;
    if (codepoint <= 0x7f) {
        out.push_back(static_cast<char>(codepoint));
    } else if (codepoint <= 0x7ff) {
        out.push_back(static_cast<char>(0xc0 | (codepoint >> 6)));
        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    } else if (codepoint <= 0xffff) {
        out.push_back(static_cast<char>(0xe0 | (codepoint >> 12)));
        out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    } else {
        out.push_back(static_cast<char>(0xf0 | (codepoint >> 18)));
        out.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    }
    return out;
}

std::string random_uuid_v4() {
    static thread_local std::mt19937_64 generator([] {
        std::random_device rd;
        std::seed_seq seed{rd(), rd(), rd(), rd(), rd(), rd(), rd(), rd()};
        return std::mt19937_64(seed);
    }());
    unsigned char bytes[16];
    for (unsigned char& byte : bytes) {
        byte = static_cast<unsigned char>(generator() & 0xffu);
    }
    bytes[6] = static_cast<unsigned char>((bytes[6] & 0x0fu) | 0x40u);
    bytes[8] = static_cast<unsigned char>((bytes[8] & 0x3fu) | 0x80u);
    char buffer[37];
    std::snprintf(buffer, sizeof(buffer),
                  "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
                  bytes[0], bytes[1], bytes[2], bytes[3], bytes[4], bytes[5],
                  bytes[6], bytes[7], bytes[8], bytes[9], bytes[10], bytes[11],
                  bytes[12], bytes[13], bytes[14], bytes[15]);
    return std::string(buffer);
}

}  // namespace qingwu
