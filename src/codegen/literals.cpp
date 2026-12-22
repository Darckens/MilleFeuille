#include "codegen/literals.h"

#include <charconv>
#include <cmath>

static std::string number_literal(double number)
{
    char text[32];
    auto written = std::to_chars(text, text + sizeof text, number);
    std::string literal(text, written.ptr);
    // 5 would be an int
    if (literal.find_first_of(".e") == std::string::npos)
        literal += ".0";
    return literal;
}

// nullptr when the runtime does not have this error
static const char *error_literal(const std::string &error)
{
    static const char *const errors[][2] = {
        {"#NULL!", "error(ErrorCode::Null)"},       {"#DIV/0!", "error(ErrorCode::Div0)"},
        {"#VALUE!", "error(ErrorCode::Value)"},     {"#REF!", "error(ErrorCode::Ref)"},
        {"#NAME?", "error(ErrorCode::Name)"},       {"#NUM!", "error(ErrorCode::Num)"},
        {"#N/A", "error(ErrorCode::NotAvailable)"},
    };
    for (const auto &[text, literal] : errors)
        if (error == text)
            return literal;
    return nullptr;
}

bool value_literal(const Value &value, std::string &literal)
{
    switch (value.type) {
    case ValueType::Empty: literal = "Value()"; return true;
    case ValueType::Number:
        literal = "number(" + number_literal(value.number) + ")";
        // excel has no subnormal numbers
        return value.number == 0 || std::isnormal(value.number);
    case ValueType::Boolean:
        literal = value.number != 0 ? "boolean(true)" : "boolean(false)";
        return true;
    case ValueType::Error: {
        const char *known = error_literal(value.text);
        literal = known ? known : "";
        return known != nullptr;
    }
    case ValueType::Text: break;
    }
    return false;
}

std::string bytes_literal(const std::string &text)
{
    std::string literal = "{";
    for (char c : text)
        literal += std::to_string(int(static_cast<unsigned char>(c))) + ", ";
    return literal + "0}";
}
