#include <cstdio>
#include <string>
#include <vector>

#include "check.h"
#include "formula/tokenizer.h"
#include "reader/xlsx_reader.h"

// between two tokens there are only spaces, so that nothing is lost or read twice
static bool fits(const std::string &formula, const std::vector<Token> &tokens)
{
    size_t end = 0;

    for (const Token &t : tokens) {
        if (t.start < end || t.start + t.length > formula.size())
            return false;
        std::string gap = formula.substr(end, t.start - end);
        if (gap.find_first_not_of(" \t\r\n") != std::string::npos || t.space_before == gap.empty())
            return false;
        if ((t.kind == TokenKind::End) != (t.length == 0))
            return false;
        end = t.start + t.length;
    }
    return !tokens.empty() && tokens.back().kind == TokenKind::End &&
           tokens.back().start == formula.size();
}

static void test_workbook(const std::string &path, int expected)
{
    Workbook workbook;
    Diagnostic problem;
    std::vector<Token> tokens;
    int texts = 0;

    CHECK(read_xlsx(path, workbook, problem));
    for (const Sheet &s : workbook.sheets)
        for (const Cell &c : s.cells) {
            if (c.formula.empty())
                continue;
            texts++;
            if (!read_tokens(c.formula, tokens, problem) || !fits(c.formula, tokens)) {
                printf("%s: %s\n", path.c_str(), c.formula.c_str());
                failures++;
            }
        }
    if (texts != expected) {
        printf("%s: %d formula texts, %d expected\n", path.c_str(), texts, expected);
        failures++;
    }
}

// one word per token, "_" marks a space before it
static std::string show(const Token &t)
{
    std::string space = t.space_before ? "_" : "";
    char number[32];

    switch (t.kind) {
    case TokenKind::Number:
        snprintf(number, sizeof number, "%.17g", t.number);
        return space + "num:" + number;
    case TokenKind::Text: return space + "text:" + t.text;
    case TokenKind::Error: return space + "error:" + t.text;
    case TokenKind::Cell:
        return space + "cell:" + (t.absolute_column ? "$" : "") + "c" + std::to_string(t.column) +
               (t.absolute_row ? "$" : "") + "r" + std::to_string(t.row);
    case TokenKind::Name: return space + "name:" + t.text;
    case TokenKind::Sheet: return space + "sheet:" + t.text;
    case TokenKind::Operator: return space + "op:" + t.text;
    case TokenKind::OpenParen: return space + "(";
    case TokenKind::CloseParen: return space + ")";
    case TokenKind::Comma: return space + ",";
    case TokenKind::Colon: return space + ":";
    case TokenKind::End: return space + "end";
    }
    return "";
}

struct Accepted {
    const char *formula;
    const char *tokens;
};

static const Accepted accepted[] = {
    // spaces
    {"", "end"},
    {"   ", "_end"},
    {" 1\t+\r\n2 ", "_num:1 _op:+ _num:2 _end"},
    {"A1 B1", "cell:c1r1 _cell:c2r1 end"},
    // cells and names
    {"A1", "cell:c1r1 end"},
    {"$A3*G$1", "cell:$c1r3 op:* cell:c7$r1 end"},
    {"$XFD$1048576", "cell:$c16384$r1048576 end"},
    {"LOG10", "cell:c8509r10 end"},
    {"LOG10(A1)", "name:LOG10 ( cell:c1r1 ) end"},
    {"LOG10 (1)", "cell:c8509r10 _( num:1 ) end"},
    {"XFE1", "name:XFE1 end"},
    {"A1048577", "name:A1048577 end"},
    {"A0", "name:A0 end"},
    {"A01", "name:A01 end"},
    {"a1", "name:a1 end"},
    {"A1B", "name:A1B end"},
    {"A1_", "name:A1_ end"},
    {"A1.x", "name:A1.x end"},
    {"A1?", "name:A1? end"},
    {"A1\xc3\xa9", "name:A1\xc3\xa9 end"},
    // words
    {"TRUE", "name:TRUE end"},
    {"_x.y?z \\a", "name:_x.y?z _name:\\a end"},
    {"SUM(A1:B2,3)", "name:SUM ( cell:c1r1 : cell:c2r2 , num:3 ) end"},
    {"Stock!A1", "sheet:Stock cell:c1r1 end"},
    {"A1!B2", "sheet:A1 cell:c2r2 end"},
    {"A1$B1", "name:A1 cell:$c2r1 end"},
    {"été!A1", "sheet:été cell:c1r1 end"},
    // quoted sheets
    {"'L''an 1'!A1", "sheet:L'an 1 cell:c1r1 end"},
    {"'a!b (1)'!$A$1", "sheet:a!b (1) cell:$c1$r1 end"},
    // numbers
    {"0", "num:0 end"},
    {"12.25", "num:12.25 end"},
    {"1.", "num:1 end"},
    {".5", "num:0.5 end"},
    {"1.5E+3", "num:1500 end"},
    {"2e-2", "num:0.02 end"},
    {"1E3", "num:1000 end"},
    {"1:3", "num:1 : num:3 end"},
    {"0E-400", "num:0 end"},
    {"2.2250738585072014E-308", "num:2.2250738585072014e-308 end"},
    // texts
    {"\"\"", "text: end"},
    {"\"dit \"\"oui\"\"\"", "text:dit \"oui\" end"},
    {"\"a 'b' #!\"&\"c\"", "text:a 'b' #! op:& text:c end"},
    // errors
    {"#DIV/0!", "error:#DIV/0! end"},
    {"#N/A", "error:#N/A end"},
    {"#NAME?", "error:#NAME? end"},
    {"#NULL!", "error:#NULL! end"},
    {"#NUM!", "error:#NUM! end"},
    {"#REF!", "error:#REF! end"},
    {"#VALUE!", "error:#VALUE! end"},
    {"Stock!#REF!", "sheet:Stock error:#REF! end"},
    // operators
    {"+-*/^&%=", "op:+ op:- op:* op:/ op:^ op:& op:% op:= end"},
    {"<><=>=<>", "op:<> op:<= op:>= op:<> end"},
    {"< >", "op:< _op:> end"},
    {"=<", "op:= op:< end"},
};

struct Refused {
    const char *formula;
    DiagnosticCode code;
    int position;
};

static const Refused refused[] = {
    {"$", DiagnosticCode::CharacterUnexpected, 1},
    {"1+$", DiagnosticCode::CharacterUnexpected, 3},
    {"$a1", DiagnosticCode::CharacterUnexpected, 1},
    {"$XFE1", DiagnosticCode::CharacterUnexpected, 1},
    {"$A$1(", DiagnosticCode::CharacterUnexpected, 1},
    {"$A$1!", DiagnosticCode::CharacterUnexpected, 1},
    {"A1$", DiagnosticCode::CharacterUnexpected, 3},
    {"[1]Data!A1", DiagnosticCode::CharacterUnexpected, 1},
    {"{1}", DiagnosticCode::CharacterUnexpected, 1},
    {"@A1", DiagnosticCode::CharacterUnexpected, 1},
    {"1;2", DiagnosticCode::CharacterUnexpected, 2},
    {"!A1", DiagnosticCode::CharacterUnexpected, 1},
    {"#N/B", DiagnosticCode::CharacterUnexpected, 1},
    {"#n/a", DiagnosticCode::CharacterUnexpected, 1},
    {"1+\x01", DiagnosticCode::CharacterUnexpected, 3},
    {".", DiagnosticCode::CharacterUnexpected, 1},
    {"\"é\"@", DiagnosticCode::CharacterUnexpected, 4},
    {"1E", DiagnosticCode::NumberInvalid, 1},
    {"1E+", DiagnosticCode::NumberInvalid, 1},
    {"1A", DiagnosticCode::NumberInvalid, 1},
    {"1_", DiagnosticCode::NumberInvalid, 1},
    {"1?", DiagnosticCode::NumberInvalid, 1},
    {"1.2.3", DiagnosticCode::NumberInvalid, 1},
    {"2+1E999", DiagnosticCode::NumberInvalid, 3},
    {"1E-999", DiagnosticCode::NumberInvalid, 1},
    {"1E-310", DiagnosticCode::NumberInvalid, 1},
    {"5E-324", DiagnosticCode::NumberInvalid, 1},
    {"A1&\"abc", DiagnosticCode::TextUnclosed, 4},
    {"\"abc\"\"", DiagnosticCode::TextUnclosed, 1},
    {"1+'abc", DiagnosticCode::SheetNameUnclosed, 3},
    {"'abc''!A1", DiagnosticCode::SheetNameUnclosed, 1},
    {"''!A1", DiagnosticCode::SheetNameInvalid, 1},
    {"'abc'", DiagnosticCode::SheetNameInvalid, 1},
    {"'abc' !A1", DiagnosticCode::SheetNameInvalid, 1},
    {"1+'[1]Data'!A1", DiagnosticCode::SheetNameInvalid, 3},
    {"'a]'!A1", DiagnosticCode::SheetNameInvalid, 1},
    {"'Jan:Dec'!A1", DiagnosticCode::SheetNameInvalid, 1},
    {"'a\\b'!A1", DiagnosticCode::SheetNameInvalid, 1},
    {"'a/b'!A1", DiagnosticCode::SheetNameInvalid, 1},
    {"'a?'!A1", DiagnosticCode::SheetNameInvalid, 1},
    {"'a*'!A1", DiagnosticCode::SheetNameInvalid, 1},
    {"'a['!A1", DiagnosticCode::SheetNameInvalid, 1},
    {"a\\b!A1", DiagnosticCode::SheetNameInvalid, 1},
    {"1+a?!A1", DiagnosticCode::SheetNameInvalid, 3},
};

static void test_cases()
{
    std::vector<Token> tokens;
    Diagnostic problem;

    for (const Accepted &a : accepted) {
        std::string shown;
        bool read = read_tokens(a.formula, tokens, problem);
        for (const Token &t : tokens)
            shown += (shown.empty() ? "" : " ") + show(t);
        if (!read || shown != a.tokens || !fits(a.formula, tokens)) {
            printf("accepted [%s]: got [%s]\n", a.formula, shown.c_str());
            failures++;
        }
    }

    for (const Refused &r : refused) {
        problem = {DiagnosticCode::FileUnreadable, "Stock", 3, 3, "old"};
        bool read = read_tokens(r.formula, tokens, problem);
        if (read || problem.code != r.code || problem.position != r.position) {
            printf("refused [%s]: code %d, position %d\n", r.formula, int(problem.code),
                   problem.position);
            failures++;
        }
        CHECK(tokens.empty());
        CHECK(problem.sheet == "Stock" && problem.row == 3 && problem.column == 3);
        CHECK(problem.detail.empty());
    }
}

int main(int argc, char **argv)
{
    std::string folder = argc > 1 ? argv[1] : "tests/workbooks";

    test_workbook(folder + "/grammar.xlsx", 34);
    test_workbook(folder + "/filled_down.xlsx", 2);
    test_workbook(folder + "/solar_plant.xlsx", 253);
    test_workbook(folder + "/unsupported.xlsx", 6);
    test_cases();
    return report();
}
