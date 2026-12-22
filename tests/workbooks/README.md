# Test workbooks

| File | Formulas | What it tests |
|---|---|---|
| `grammar.xlsx` | 34 | one pitfall per row, expected values also in `grammar.csv` |
| `filled_down.xlsx` | 572 | shared formulas, down a column and over a rectangle |
| `solar_plant.xlsx` | 253 | a realistic case: the financing of a fictional solar plant |
| `unsupported.xlsx` | 6 | what must be refused, with no cached value |
| `unusual.xlsx` | 2 | rare cases of the format, written by hand |
| `array_without_range.xlsx` | 2 | `unusual.xlsx` without the range of its array, must be rejected |
| `table_with_bad_range.xlsx` | 2 | `unusual.xlsx` with the range of its data table damaged, must be rejected |

`python3 make_workbooks.py` builds them again, with openpyxl and LibreOffice. The sheets hold French labels on
purpose: accents and apostrophes in names are part of the test.

**Their limit:** none was saved by Excel. The values of `grammar.xlsx` are those expected from Excel, and
LibreOffice confirms them. Those of `filled_down.xlsx` and `solar_plant.xlsx` come from LibreOffice. The filled
column and three outputs of `solar_plant.xlsx` were calculated separately in Python, with no notable difference.
