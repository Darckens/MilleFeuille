# Excel pitfalls

## The format

- An `.xlsx` file is a zip of XML. The order of the sheets comes from `workbook.xml`, their file from
  `workbook.xml.rels`. One cannot be deduced from the other.
- Link targets are relative or absolute (`/xl/...`).
- A text is in `sharedStrings.xml` (`t="s"`), in place (`t="inlineStr"`) or comes from a formula (`t="str"`).
- A formatted text is split into `<r>` runs. The `<rPh>` elements are phonetic hints, to be ignored.
- pugixml drops a text made only of spaces by default, hence the `parse_ws_pcdata_single` option.
- The `r="A1"` positions are optional on rows and cells.
- A chart sheet counts in `localSheetId`, even though it holds no cell. The same goes for the macro and dialog sheets,
  which `mf` does not read. A formula that reads a sheet of these kinds is refused: its cells would pass for empty ones.
- `fullPrecision="0"` or `"false"` on `calcPr`, in `workbook.xml`, is the option "Set precision as displayed": Excel
  calculates with the values rounded as they are displayed. `mf` rejects such a workbook, and any value of this setting
  that it does not understand.

## Formulas in the file

- A shared formula (`t="shared"`) has its text in one cell only. The others carry just the `si` number, which is
  local to the sheet.
- A cell that follows a shared formula can push one of its references off the sheet. Excel may wrap around to the
  other side. To be checked in Excel, refused for now.
- Only the master cell of a shared formula gives its text: the standard says to ignore the text of the others. The
  master is the first one, and only it carries `ref`. `mf` does not rely on that: it refuses the whole group when
  two texts differ.
- `ref` gives the extent of a shared formula. A cell of the group outside it is accepted for now: what Excel does
  is to be checked.
- An array formula (`t="array"`) is written in its first cell only. Its neighbours look like constants: they must
  be refused too, or the result is silently wrong. Only `ref` tells how far it extends: when it is missing or
  cannot be read, the workbook is rejected.
- The range saved with a dynamic array is that of the last calculation: another scenario could fill more cells. From
  memory, to be checked in Excel, and to be decided before `batch`.
- A data table (`t="dataTable"`) looks the same. The file records its input cells (`r1`, `r2`): scenarios could
  be read from them one day.
- The limit of 8192 characters is applied to the text in the file. Excel may apply it to the typed formula, which
  is shorter when the file adds prefixes such as `_xlfn.`. To be checked in Excel.
- The canonical text of `write_tree` can be longer than the original: `1E9` becomes `1e+09`, and `Stock!A1` becomes
  `'Stock'!A1`. A formula close to the limit may be refused when read again.

## The grammar

Precedence, from strongest to weakest, according to
[Microsoft](https://support.microsoft.com/en-us/excel/calculation-operators-and-precedence-in-excel):

1. references: `:`, space (intersection), `,` (union)
2. unary minus
3. `%`
4. `^`
5. `*` `/`
6. `+` `-`
7. `&`
8. comparisons

- `-2^2` is 4, but `0-2^2` is -4.
- Equal precedence goes from left to right, even for `^`: `2^3^2` is 64.
- A comma separates arguments inside a call and joins references elsewhere.
- Spaces do not matter, except between two references where they mean intersection. Intersection and union: to
  be refused.
- `LOG10(` is a function, `LOG10` alone is a cell.
- An argument may be empty: `IF(TRUE,,5)` is 0.
- An apostrophe is doubled in a sheet name: `'L''an 1'!A1`.
- Inside the quotes, `'[1]Data'!A1` hides another workbook and `'Jan:Dec'!A1` a range of sheets.
  The range of sheets also exists without quotes: `Jan:Dec!A1`.
- A name followed by `(` or `!` is never a cell.
- A range used where one value is expected, `A1:A3*2`, `ABS(A1:A3)`, `IF(A1:A3,1,2)` or `A1:A3` alone, means the cell
  of the same row or an array, depending on the version and on how the formula was entered. The tree accepts it: a
  later step must refuse it. `SUMPRODUCT((A1:A3>0)*B1:B3)` is legitimate: that function expects arrays.
- `SUMIF(A1:A10,">0",B1)` reads `B1:B10`: the third argument takes the shape of the first. The formula names only `B1`,
  so its tree does not show every cell it reads. `mf` refuses a `SUMIF` whose first and third arguments are not
  cells or ranges of the same shape.
- A defined name may hold a relative reference, which moves with the cell that uses it. `mf` refuses such a name.
- A name of a sheet hides the one of the workbook, whatever the case, accents included. `mf` ignores the case of ascii
  letters only: it refuses an accented name that would come from the workbook when the sheet has an accented name with
  the same ascii letters.
- Defined names, functions and sheets ignore case: `prix` and `PRIX` are the same name. The tree keeps them as
  written.
- Text comparison ignores case: `"A"="a"` is true.
- `ROUND` rounds halves away from zero: `ROUND(-2.5,0)` is -3.

## Calculations

- `IF` and `INDEX` use only some of the cells that they name. `mf` counts every cell they could read, so it can refuse
  as circular a workbook that Excel may calculate. To be checked in Excel.
- Excel seems to turn some results very close to zero into zero after a final subtraction. Enclosing
  parentheses are reported to disable it: `=1*(0.5-0.4-0.1)` and `=(0.5-0.4-0.1)` against `=0.5-0.4-0.1`. To be
  checked in Excel before relying on it.
- A negative number to a power that is not an integer, `(-8)^0.5` or `(-8)^(1/3)`: what Excel gives is to be checked in
  Excel. A generated program stops rather than print a result that depends on it.
- A result between 0 and 2.2E-308, too small for a normal number: Excel has no subnormal number, but what it gives
  instead, probably 0, is to be checked in Excel. A generated program stops here too.
- `0^0` is `#NUM!`, 0 to a negative power is `#DIV/0!`, and a result too large is `#NUM!`.
- With two errors in an operation, the left one wins.
- A formula that only names an empty cell gives 0. One that only names a boolean, or puts `+` before it, gives the
  boolean, whereas `--TRUE` is 1.
- Excel has no negative zero: it is printed 0.
- Excel keeps 15 significant digits of a typed number. What it does with a longer literal in a file is unknown.
  To be checked in Excel.
- The test workbooks were calculated by LibreOffice, with 15 digits. See
  [tests/workbooks](../tests/workbooks/README.md).
