#include "reader/cell_value.h"

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include <pugixml.hpp>

std::string join_runs(pugi::xml_node n)
{
    std::string text = n.child("t").text().get();
    for (pugi::xml_node run : n.children("r"))
        text += run.child("t").text().get();
    return text;
}

static bool read_number(const char *text, double &x)
{
    char *end;
    x = strtod(text, &end);
    // strtod also accepts "nan" and "inf"
    return end != text && *end == '\0' && std::isfinite(x);
}

bool read_whole(const char *text, int &number)
{
    auto [rest, error] = std::from_chars(text, text + strlen(text), number);
    // from_chars also accepts a minus sign
    return *text != '-' && error == std::errc() && *rest == '\0';
}

bool read_value(pugi::xml_node c, const std::vector<std::string> &strings, Value &value)
{
    std::string type = c.attribute("t").as_string("n");

    if (type == "inlineStr") {
        value.type = ValueType::Text;
        value.text = join_runs(c.child("is"));
        return true;
    }

    pugi::xml_node v = c.child("v");
    if (!v)
        return true;
    const char *raw = v.text().get();

    if (type == "str" || type == "e") {
        value.type = type == "e" ? ValueType::Error : ValueType::Text;
        value.text = raw;
        return true;
    }
    if (type == "s") {
        int index = 0;
        if (!read_whole(raw, index) || size_t(index) >= strings.size())
            return false;
        value.type = ValueType::Text;
        value.text = strings[size_t(index)];
        return true;
    }
    if (type == "n" || type == "b") {
        // a formula that was never calculated
        if (*raw == '\0')
            return true;
        value.type = type == "b" ? ValueType::Boolean : ValueType::Number;
        return read_number(raw, value.number);
    }
    return false;
}
