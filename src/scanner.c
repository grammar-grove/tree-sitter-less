#include "tree_sitter/parser.h"

#include <wctype.h>

enum TokenType {
    DESCENDANT_OP,
};

void *tree_sitter_less_external_scanner_create(void) { return NULL; }

void tree_sitter_less_external_scanner_destroy(void *payload) { (void)payload; }

unsigned tree_sitter_less_external_scanner_serialize(void *payload, char *buffer) {
    (void)payload;
    (void)buffer;
    return 0;
}

void tree_sitter_less_external_scanner_deserialize(void *payload, const char *buffer, unsigned length) {
    (void)payload;
    (void)buffer;
    (void)length;
}

static void skip(TSLexer *lexer) {
    while (iswspace(lexer->lookahead)) {
        lexer->advance(lexer, false);
    }
}

// `when (...)` and `when not (...)` after a selector are a guard.
static bool is_guard(TSLexer *lexer) {
    for (const char *c = "when"; *c != '\0'; c++) {
        if (lexer->lookahead != *c) {
            return false;
        }
        lexer->advance(lexer, false);
    }
    if (!iswspace(lexer->lookahead) && lexer->lookahead != '(') {
        return false;
    }
    skip(lexer);
    return lexer->lookahead == '(' || lexer->lookahead == 'n' || lexer->lookahead == 'd' || lexer->lookahead == 'i';
}

// Whitespace is a descendant combinator when a selector follows it.
bool tree_sitter_less_external_scanner_scan(void *payload, TSLexer *lexer, const bool *valid_symbols) {
    (void)payload;
    if (!valid_symbols[DESCENDANT_OP] || !iswspace(lexer->lookahead)) {
        return false;
    }

    while (iswspace(lexer->lookahead)) {
        lexer->advance(lexer, true);
    }
    lexer->mark_end(lexer);
    lexer->result_symbol = DESCENDANT_OP;

    int32_t next = lexer->lookahead;
    if (next == 'w') {
        return !is_guard(lexer);
    }
    if (next == '#' || next == '.' || next == '[' || next == ':' || next == '&' || iswalnum(next)) {
        return true;
    }
    // `a - b` and `a * b` are arithmetic, `-x` and `*.x` start a value or a selector.
    if (next == '-') {
        lexer->advance(lexer, false);
        return !iswspace(lexer->lookahead);
    }
    if (next == '*') {
        lexer->advance(lexer, false);
        return lexer->lookahead == '.' || lexer->lookahead == ':' || lexer->lookahead == '[' ||
               lexer->lookahead == '{' || lexer->lookahead == ',';
    }
    return false;
}
