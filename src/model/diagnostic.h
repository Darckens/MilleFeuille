#pragma once

#include <string>

enum class DiagnosticCode {
    // the workbook cannot be read
    FileUnreadable,
    PartMissing,
    PartInvalidXml,
    NoSheet,
    SheetWithoutFile,
    SheetWithoutCells,
    PositionInvalid,
    ValueInvalid,
    RangeInvalid,
    NameScopeInvalid,
    CellTwice,
    PrecisionAsDisplayed,
    SettingInvalid,
    // the cell is refused
    ArrayFormula,
    DataTable,
    UnknownFormulaType,
    CharacterUnexpected,
    NumberInvalid,
    TextUnclosed,
    SheetNameUnclosed,
    SheetNameInvalid,
    OperandMissing,
    TokenUnexpected,
    ParenthesisUnclosed,
    FormulaTooLong,
    FormulaTooDeep,
    ReferenceOutside,
    SharedGroupInvalid,
    FunctionUnsupported,
    SheetUnknown,
    SheetNotWorksheet, // detail holds the name of the sheet that is read
    NameUnknown,
    NameUnsupported,
    SumRangeShape,
    CircularReference,
    MoreCycles, // no cell: how many are not reported
    TooManyReads,
    // a place chosen as an input or an output; detail holds its text when there is no cell
    PlaceUnknown,
    PlaceNotOne,
    PlaceNotWorksheet,
    InputInArray,
    InputTwice,
    OutputInArray,
    OutputTwice,
    OutputNoFormula,
    OutputIsInput,
    OutputBlocked,
    // needed by an output or given as an input, but not calculated yet by the generated program;
    // detail holds the function at fault, if any
    NotGenerated,
};

struct Diagnostic {
    DiagnosticCode code = DiagnosticCode::FileUnreadable;
    std::string sheet;
    int row = 0; // 0 when no cell is at fault
    int column = 0;
    std::string detail; // the part of the file or the text at fault
    int position = 0;   // in characters from 1, 0 when no formula is at fault
};
