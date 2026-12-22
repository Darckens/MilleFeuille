#include <cstring>

#include "check.h"
#include "model/cell_ref.h"

int main()
{
    int r = 0, c = 0;
    const char *rest = read_cell_ref("XFD1048576", r, c);
    CHECK(rest && *rest == '\0' && r == 1048576 && c == 16384);
    rest = read_cell_ref("AB12:C3", r, c);
    CHECK(rest && strcmp(rest, ":C3") == 0 && r == 12 && c == 28);
    for (const char *wrong : {"XFE1", "A1048577", "A0", "A01", "A", "12", "", "a1"})
        CHECK(!read_cell_ref(wrong, r, c));

    for (int n = 1; n <= 16384; n++)
        CHECK(read_cell_ref(write_cell_ref(7, n).c_str(), r, c) && c == n && r == 7);

    Range a;
    CHECK(read_range("C3:A1", a) && a.top == 1 && a.left == 1 && a.bottom == 3 && a.right == 3);
    CHECK(read_range("B2", a) && a.top == 2 && a.bottom == 2);
    CHECK(!read_range("A1:", a) && !read_range("A1;B2", a) && !read_range("A1:B2:C3", a));

    // B2:C3 against each corner, then one row or column away on each side
    const Range middle = {2, 2, 3, 3};
    for (const Range &near : {Range{1, 1, 2, 2}, Range{3, 3, 4, 4}, Range{1, 3, 2, 4}, middle})
        CHECK(overlap(middle, near) && overlap(near, middle));
    for (const Range &far :
         {Range{1, 2, 1, 3}, Range{4, 2, 4, 3}, Range{2, 1, 3, 1}, Range{2, 4, 3, 4}})
        CHECK(!overlap(middle, far) && !overlap(far, middle));

    return report();
}
