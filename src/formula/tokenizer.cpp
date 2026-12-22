#include "formula/tokenizer.h"

#include <cfloat>
#include <charconv>

#include "model/cell_ref.h"

static char char_at(const std::string &formula, size_t i)
{
    return i < formula.size() ? formula[i] : '\0';
}

static bool is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static bool is_digit(char c)
{
    return c >= '0' && c <= '9';
}

static bool is_upper(char c)
{
    return c >= 'A' && c <= 'Z';
}

// bytes above 0x7F belong to accented letters and other alphabets
static bool starts_word(char c)
{
    return is_upper(c) || (c >= 'a' && c <= 'z') || c == '_' || c == '\\' ||
           static_cast<unsigned char>(c) >= 0x80;
}

static bool continues_word(char c)
{
    return starts_word(c) || is_digit(c) || c == '.' || c == '?';
}

// false when there is no cell here, which is not a failure: it may be a name
static bool read_cell(const std::string &formula, Token &token)
{
    std::string ref;
    size_t i = token.start;

    bool absolute_column = char_at(formula, i) == '$';
    i += absolute_column;
    while (is_upper(char_at(formula, i)))
        ref += formula[i++];
    bool absolute_row = char_at(formula, i) == '$';
    i += absolute_row;
    while (is_digit(char_at(formula, i)))
        ref += formula[i++];

    char next = char_at(formula, i);
    if (continues_word(next) || next == '$' || next == '(' || next == '!')
        return false;
    int row = 0, column = 0;
    const char *rest = read_cell_ref(ref.c_str(), row, column);
    if (!rest || *rest != '\0')
        return false;

    token.kind = TokenKind::Cell;
    token.length = i - token.start;
    token.row = row;
    token.column = column;
    token.absolute_row = absolute_row;
    token.absolute_column = absolute_column;
    return true;
}

static bool read_word(const std::string &formula, Token &token, DiagnosticCode &code)
{
    size_t i = token.start + 1;
    while (continues_word(char_at(formula, i)))
        i++;
    token.text = formula.substr(token.start, i - token.start);
    token.kind = TokenKind::Name;
    if (char_at(formula, i) == '!') {
        // the other characters excel forbids in a sheet name cannot be part of a word
        if (token.text.find_first_of("\\?") != std::string::npos) {
            code = DiagnosticCode::SheetNameInvalid;
            return false;
        }
        token.kind = TokenKind::Sheet;
        i++;
    }
    token.length = i - token.start;
    return true;
}

static void skip_digits(const std::string &formula, size_t &i)
{
    while (is_digit(char_at(formula, i)))
        i++;
}

static bool read_number(const std::string &formula, Token &token, DiagnosticCode &code)
{
    size_t i = token.start;

    skip_digits(formula, i);
    if (char_at(formula, i) == '.') {
        i++;
        skip_digits(formula, i);
    }
    if (char_at(formula, i) == 'E' || char_at(formula, i) == 'e') {
        size_t digits = i + 1;
        if (char_at(formula, digits) == '+' || char_at(formula, digits) == '-')
            digits++;
        if (is_digit(char_at(formula, digits))) {
            i = digits;
            skip_digits(formula, i);
        }
    }

    // from_chars ignores the locale, unlike strtod
    const char *first = formula.data() + token.start;
    auto read = std::from_chars(first, formula.data() + i, token.number);
    // excel has no subnormal numbers
    bool subnormal = token.number != 0 && token.number < DBL_MIN;
    if (read.ec != std::errc() || subnormal || continues_word(char_at(formula, i))) {
        code = DiagnosticCode::NumberInvalid;
        return false;
    }
    token.kind = TokenKind::Number;
    token.length = i - token.start;
    return true;
}

// reads from the opening quote to the closing one, a doubled quote standing for itself
static bool read_quoted(const std::string &formula, Token &token)
{
    char quote = formula[token.start];

    for (size_t i = token.start + 1; i < formula.size(); i++) {
        if (formula[i] == quote) {
            if (char_at(formula, i + 1) != quote) {
                token.length = i + 1 - token.start;
                return true;
            }
            i++;
        }
        token.text += formula[i];
    }
    return false;
}

static bool read_text(const std::string &formula, Token &token, DiagnosticCode &code)
{
    token.kind = TokenKind::Text;
    if (read_quoted(formula, token))
        return true;
    code = DiagnosticCode::TextUnclosed;
    return false;
}

static bool read_quoted_sheet(const std::string &formula, Token &token, DiagnosticCode &code)
{
    if (!read_quoted(formula, token)) {
        code = DiagnosticCode::SheetNameUnclosed;
        return false;
    }
    // excel forbids these in a sheet name: they hide another workbook or a range of sheets
    if (token.text.empty() || token.text.find_first_of("[]:\\/?*") != std::string::npos ||
        char_at(formula, token.start + token.length) != '!') {
        code = DiagnosticCode::SheetNameInvalid;
        return false;
    }
    token.kind = TokenKind::Sheet;
    token.length++;
    return true;
}

static bool read_fixed(const std::string &formula, Token &token, TokenKind kind,
                       const char *written)
{
    std::string expected = written;
    if (formula.compare(token.start, expected.size(), expected) != 0)
        return false;
    token.kind = kind;
    token.length = expected.size();
    if (kind == TokenKind::Error || kind == TokenKind::Operator)
        token.text = expected;
    return true;
}

static bool read_error(const std::string &formula, Token &token, DiagnosticCode &code)
{
    for (const char *error : {"#DIV/0!", "#N/A", "#NAME?", "#NULL!", "#NUM!", "#REF!", "#VALUE!"})
        if (read_fixed(formula, token, TokenKind::Error, error))
            return true;
    code = DiagnosticCode::CharacterUnexpected;
    return false;
}

static bool read_symbol(const std::string &formula, Token &token, DiagnosticCode &code)
{
    // the two-character operators come first, to be matched whole
    for (const char *op : {"<=", ">=", "<>", "+", "-", "*", "/", "^", "&", "%", "=", "<", ">"})
        if (read_fixed(formula, token, TokenKind::Operator, op))
            return true;
    if (read_fixed(formula, token, TokenKind::OpenParen, "(") ||
        read_fixed(formula, token, TokenKind::CloseParen, ")") ||
        read_fixed(formula, token, TokenKind::Comma, ",") ||
        read_fixed(formula, token, TokenKind::Colon, ":"))
        return true;
    code = DiagnosticCode::CharacterUnexpected;
    return false;
}

static bool read_token(const std::string &formula, Token &token, DiagnosticCode &code)
{
    char c = formula[token.start];

    if (c == '"')
        return read_text(formula, token, code);
    if (c == '\'')
        return read_quoted_sheet(formula, token, code);
    if (c == '#')
        return read_error(formula, token, code);
    if (is_digit(c) || (c == '.' && is_digit(char_at(formula, token.start + 1))))
        return read_number(formula, token, code);
    if (read_cell(formula, token))
        return true;
    if (starts_word(c))
        return read_word(formula, token, code);
    return read_symbol(formula, token, code);
}

static int character_position(const std::string &formula, size_t start)
{
    int position = 1;
    // the following bytes of a utf-8 character are 0x80 to 0xBF
    for (size_t i = 0; i < start; i++)
        position += (static_cast<unsigned char>(formula[i]) & 0xC0) != 0x80;
    return position;
}

bool read_tokens(const std::string &formula, std::vector<Token> &tokens, Diagnostic &problem)
{
    size_t i = 0;

    tokens.clear();
    while (true) {
        Token token;
        while (is_space(char_at(formula, i))) {
            token.space_before = true;
            i++;
        }
        token.start = i;
        if (i == formula.size()) {
            tokens.push_back(token);
            return true;
        }
        if (!read_token(formula, token, problem.code)) {
            // a partial list must not pass for the whole formula
            tokens.clear();
            problem.position = character_position(formula, token.start);
            problem.detail.clear();
            return false;
        }
        i += token.length;
        tokens.push_back(token);
    }
}
