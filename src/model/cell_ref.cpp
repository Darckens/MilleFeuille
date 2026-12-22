#include "model/cell_ref.h"

#include <algorithm>

bool overlap(const Range &a, const Range &b)
{
    return a.top <= b.bottom && b.top <= a.bottom && a.left <= b.right && b.left <= a.right;
}

const char *read_cell_ref(const char *text, int &row, int &column)
{
    int c = 0, r = 0;

    for (; *text >= 'A' && *text <= 'Z'; text++) {
        c = c * 26 + (*text - 'A' + 1);
        if (c > last_column)
            return nullptr;
    }
    if (c == 0 || *text == '0')
        return nullptr;

    for (; *text >= '0' && *text <= '9'; text++) {
        r = r * 10 + (*text - '0');
        if (r > last_row)
            return nullptr;
    }
    if (r == 0)
        return nullptr;

    row = r;
    column = c;
    return text;
}

bool read_range(const char *text, Range &range)
{
    int r1, c1, r2, c2;

    const char *rest = read_cell_ref(text, r1, c1);
    if (!rest)
        return false;
    if (*rest == '\0') {
        range = {r1, c1, r1, c1};
        return true;
    }
    if (*rest != ':')
        return false;
    rest = read_cell_ref(rest + 1, r2, c2);
    if (!rest || *rest != '\0')
        return false;

    range = {std::min(r1, r2), std::min(c1, c2), std::max(r1, r2), std::max(c1, c2)};
    return true;
}

std::string write_cell_ref(int row, int column)
{
    std::string letters;
    // this numbering has no zero digit: AA comes after Z
    for (; column > 0; column = (column - 1) / 26)
        letters.insert(letters.begin(), char('A' + (column - 1) % 26));
    return letters + std::to_string(row);
}
