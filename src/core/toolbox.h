// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
//
// Local, offline-only quick toolbox: arithmetic evaluation, Chinese financial
// numerals (RMB uppercase), Unicode codepoint to UTF-8, and UUID v4.
// No external libraries or data files are needed.
#pragma once

#include <string>

namespace qingwu {

// True for characters accepted inside a calculator expression (digits,
// decimal point, parentheses, and + - * / ^ %). '=' is handled separately as
// the explicit commit key.
bool is_calculator_expression_char(char ch);

// Evaluates an ASCII arithmetic expression. Returns an empty string when the
// expression is incomplete, malformed, divides by zero or overflows.
std::string evaluate_calculator(const std::string& expression);

// True for digits and '.', accepted in an RMB amount.
bool is_rmb_amount_char(char ch);

// Converts "1234.56" to "壹仟贰佰叁拾肆元伍角陆分". Up to 12 integer digits
// and 2 fractional digits. Returns empty on malformed input.
std::string rmb_uppercase(const std::string& amount);

// Converts a Unicode scalar written in hex ("4e2d", optional "0x"/"u+" and
// "U+" style prefixes are lowercased by the engine) to a UTF-8 character.
// Returns empty for incomplete input, surrogates, out-of-range codepoints or
// control characters.
std::string unicode_character(const std::string& input);

// Generates a random lowercase RFC 4122 version 4 UUID.
std::string random_uuid_v4();

}  // namespace qingwu
