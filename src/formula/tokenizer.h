#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "model/diagnostic.h"

enum class TokenKind {
    Number,
    Text,
    Error,
    Cell,
    Name,
    Sheet,
    Operator,
    OpenParen,
    CloseParen,
    Comma,
    Colon,
    End,
};

struct Token {
    TokenKind kind = TokenKind::End;
    size_t start = 0; // in bytes, in the formula
    size_t length = 0;
    bool space_before = false;
    double number = 0;
    std::string text; // the unescaped text, sheet or name, or the operator or error as written
    int row = 0;      // for a cell, with column
    int column = 0;
    bool absolute_row = false;
    bool absolute_column = false;
};

// on failure, returns false and says why in problem, whose sheet and cell are left to the caller
bool read_tokens(const std::string &formula, std::vector<Token> &tokens, Diagnostic &problem);

// from 1, in characters, for a start in bytes
int character_position(const std::string &formula, size_t start);
