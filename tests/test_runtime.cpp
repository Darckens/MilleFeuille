#include <cfloat>
#include <cstdio>
#include <string>

#include "check.h"
#include "runtime/runtime.h"

static const Value empty;
static const Value yes = boolean(true);
static const Value no = boolean(false);
static const Value unknown = error(ErrorCode::Unknown);

static bool is_number(const Value &v, double expected)
{
    return v.type == Type::Number && v.number == expected;
}

static bool is_error(const Value &v, ErrorCode code)
{
    return v.type == Type::Error && v.code == code;
}

static const unsigned char yes_text[] = {'V', 0};
static const unsigned char no_text[] = {'F', 0};

static std::string shown(const Value &v)
{
    std::string text;
    FILE *file = tmpfile();
    CHECK(file != nullptr);
    if (!file)
        return text;
    print_value(file, v, yes_text, no_text);
    rewind(file);
    for (int c = getc(file); c != EOF; c = getc(file))
        text += char(c);
    fclose(file);
    return text;
}

static void check_operations()
{
    CHECK(is_number(add(number(1), number(2)), 3));
    CHECK(is_number(subtract(number(1), number(3)), -2));
    CHECK(is_number(multiply(number(4), number(3)), 12));
    CHECK(is_number(divide(number(1), number(8)), 0.125));
    CHECK(is_number(negate(number(3)), -3));
    CHECK(is_number(percent(number(50)), 0.5));
    CHECK(is_number(power(number(2), number(-1)), 0.5));

    CHECK(is_number(add(empty, number(2)), 2));
    CHECK(is_number(multiply(number(2), empty), 0));
    CHECK(is_number(add(yes, number(1)), 2));
    CHECK(is_number(subtract(no, yes), -1));
    CHECK(is_number(negate(negate(yes)), 1));
    CHECK(is_number(negate(empty), 0));
    CHECK(is_number(percent(yes), 0.01));

    CHECK(is_error(divide(number(1), number(0)), ErrorCode::Div0));
    CHECK(is_error(divide(number(0), number(0)), ErrorCode::Div0));
    CHECK(is_error(divide(number(1), number(-0.0)), ErrorCode::Div0));
    CHECK(is_error(divide(number(1), empty), ErrorCode::Div0));
    CHECK(is_error(divide(number(1), no), ErrorCode::Div0));
}

static void check_power()
{
    CHECK(is_error(power(number(0), number(0)), ErrorCode::Num));
    CHECK(is_error(power(empty, empty), ErrorCode::Num));
    CHECK(is_error(power(number(0), number(-1)), ErrorCode::Div0));
    CHECK(is_error(power(number(-0.0), number(-0.5)), ErrorCode::Div0));
    CHECK(is_number(power(number(0), number(2)), 0));
    CHECK(is_number(power(number(5), number(0)), 1));
    CHECK(is_number(power(number(-2), number(3)), -8));
    CHECK(is_number(power(number(-2), number(2)), 4));
    CHECK(is_number(power(number(-2), number(-1)), -0.5));
    CHECK(is_error(power(number(-8), number(0.5)), ErrorCode::Unknown));
    CHECK(is_error(power(number(-8), number(-1.5)), ErrorCode::Unknown));
}

static void check_limits()
{
    CHECK(is_error(add(number(DBL_MAX), number(DBL_MAX)), ErrorCode::Num));
    CHECK(is_error(subtract(number(-DBL_MAX), number(DBL_MAX)), ErrorCode::Num));
    CHECK(is_error(multiply(number(1e300), number(1e10)), ErrorCode::Num));
    CHECK(is_error(divide(number(1e300), number(1e-10)), ErrorCode::Num));
    CHECK(is_error(power(number(10), number(400)), ErrorCode::Num));
    // too close to zero for excel, which has no subnormal number
    CHECK(is_error(multiply(number(DBL_MIN), number(0.5)), ErrorCode::Unknown));
    CHECK(is_error(divide(number(-DBL_MIN), number(2)), ErrorCode::Unknown));
    CHECK(is_error(percent(number(DBL_MIN)), ErrorCode::Unknown));
    CHECK(is_number(multiply(number(DBL_MIN), number(1)), DBL_MIN));
    CHECK(is_number(power(number(0.5), number(5000)), 0));
}

static void check_errors()
{
    using Operation = Value (*)(const Value &, const Value &);
    const Value left = error(ErrorCode::NotAvailable), right = error(ErrorCode::Ref);

    for (Operation op : {add, subtract, multiply, divide, power}) {
        CHECK(is_error(op(left, number(1)), ErrorCode::NotAvailable));
        CHECK(is_error(op(number(1), right), ErrorCode::Ref));
        CHECK(is_error(op(number(0), right), ErrorCode::Ref));
        CHECK(is_error(op(left, number(0)), ErrorCode::NotAvailable));
        CHECK(is_error(op(left, right), ErrorCode::NotAvailable));
        CHECK(is_error(op(right, left), ErrorCode::Ref));
        // the left error is the result whatever the right one is, but not the other way round
        CHECK(is_error(op(left, unknown), ErrorCode::NotAvailable));
        CHECK(is_error(op(unknown, left), ErrorCode::Unknown));
    }
    CHECK(is_error(negate(left), ErrorCode::NotAvailable));
    CHECK(is_error(percent(left), ErrorCode::NotAvailable));
}

static void check_results()
{
    CHECK(is_number(result(empty), 0));
    CHECK(result(yes).type == Type::Boolean && result(yes).number == 1);
    CHECK(is_number(result(number(4)), 4));
    CHECK(is_error(result(error(ErrorCode::Name)), ErrorCode::Name));

    CHECK(shown(number(5)) == "5");
    CHECK(shown(number(-0.0)) == "0");
    CHECK(shown(number(0.1)) == "0.1");
    CHECK(shown(number(1183172655.56529)) == "1183172655.56529");
    CHECK(shown(number(-1e300)) == "-1e+300");
    CHECK(shown(yes) == "V" && shown(no) == "F");
    CHECK(shown(error(ErrorCode::Null)) == "#NULL!");
    CHECK(shown(error(ErrorCode::Div0)) == "#DIV/0!");
    CHECK(shown(error(ErrorCode::Value)) == "#VALUE!");
    CHECK(shown(error(ErrorCode::Ref)) == "#REF!");
    CHECK(shown(error(ErrorCode::Name)) == "#NAME?");
    CHECK(shown(error(ErrorCode::Num)) == "#NUM!");
    CHECK(shown(error(ErrorCode::NotAvailable)) == "#N/A");
}

static void check_arguments()
{
    for (const char *text : {"0,07", "abc", "1x", "inf", "-inf", "nan", "", " 1", "1 ", "+1",
                             "0x10", "1e999", "1e-310", "1e", "."}) {
        double x = 3;
        if (read_number(text, x)) {
            printf("read [%s]\n", text);
            failures++;
        }
    }
    double x = 3;
    CHECK(read_number("0.07", x) && x == 0.07);
    CHECK(read_number("-1.5e3", x) && x == -1500);
    CHECK(read_number("0", x) && x == 0);
}

int main()
{
    check_operations();
    check_power();
    check_limits();
    check_errors();
    check_results();
    check_arguments();
    return report();
}
