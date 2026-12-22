"""Writes the small workbooks of the tests of the commands."""
import zipfile
from xml.sax.saxutils import quoteattr, escape

base = "http://schemas.openxmlformats.org"
main_ns = f'xmlns="{base}/spreadsheetml/2006/main"'
rel_ns = f"{base}/officeDocument/2006/relationships"


def relations(*triples):
    body = "".join(f'<Relationship Id="{i}" Type="{rel_ns}/{t}" Target="{c}"/>' for i, t, c in triples)
    return f'<Relationships xmlns="{base}/package/2006/relationships">{body}</Relationships>'


def cell(ref, content, attributes=""):
    return f'<c r="{ref}"{attributes}>{content}</c>'


def write_workbook(path, sheets, names):
    """sheets gives the rows of each sheet in XML, names the target of each defined name."""
    listed = list(enumerate(sheets.items(), 1))
    # a line end in an attribute is read as a space, unless it is written as a number
    tags = "".join(f'<sheet name={quoteattr(name)} sheetId="{i}" r:id="s{i}"/>' for i, (name, _) in listed)
    defined = "".join(f"<definedName name={quoteattr(n)}>{escape(t)}</definedName>" for n, t in names.items())
    parts = {
        "_rels/.rels": relations(("a", "officeDocument", "xl/workbook.xml")),
        "xl/_rels/workbook.xml.rels": relations(*((f"s{i}", "worksheet", f"worksheets/s{i}.xml") for i, _ in listed)),
        "xl/workbook.xml": f"""<workbook {main_ns} xmlns:r="{rel_ns}"><sheets>{tags}</sheets>
            <definedNames>{defined}</definedNames></workbook>""",
    }
    for i, (_, rows) in listed:
        parts[f"xl/worksheets/s{i}.xml"] = f"<worksheet {main_ns}><sheetData>{rows}</sheetData></worksheet>"
    with zipfile.ZipFile(path, "w") as z:
        for name, text in parts.items():
            z.writestr(name, text)
