#include "tree_sitter/parser.h"

#include <string.h>
#include <wctype.h>

enum TokenType {
    DESCENDANT_OP,
    AT_SIGIL,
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

// Words after `@` that the grammar has rules for.
static const char *const AT_WORDS[] = {"charset", "import", "keyframes", "media", "namespace", "page", "plugin",
                                       "supports"};

#define MAX_AT_WORD 16

static bool is_name_char(int32_t c) { return iswalnum(c) || c == '-' || c == '_' || c == '\\' || c >= 0x80; }

// The `@` before a name that is not one of `AT_WORDS`.
static bool scan_at_sigil(TSLexer *lexer) {
    lexer->advance(lexer, false);
    lexer->mark_end(lexer);
    if (!is_name_char(lexer->lookahead)) {
        return false;
    }
    char word[MAX_AT_WORD + 1];
    unsigned length = 0;
    while (is_name_char(lexer->lookahead)) {
        if (length == MAX_AT_WORD || lexer->lookahead >= 0x80) {
            break;
        }
        word[length++] = (char)lexer->lookahead;
        lexer->advance(lexer, false);
    }
    word[length] = '\0';
    // `@-webkit-keyframes` and friends have their own token.
    if (word[0] == '-') {
        while (is_name_char(lexer->lookahead)) {
            if (length == MAX_AT_WORD) {
                memmove(word, word + 1, --length);
            }
            word[length++] = (char)lexer->lookahead;
            lexer->advance(lexer, false);
        }
        word[length] = '\0';
        if (length >= 9 && strcmp(word + length - 9, "keyframes") == 0) {
            return false;
        }
    }
    if (!is_name_char(lexer->lookahead)) {
        for (unsigned i = 0; i < sizeof(AT_WORDS) / sizeof(AT_WORDS[0]); i++) {
            if (strcmp(word, AT_WORDS[i]) == 0) {
                return false;
            }
        }
    }
    lexer->result_symbol = AT_SIGIL;
    return true;
}

// Whitespace is a descendant combinator when a selector follows it.
bool tree_sitter_less_external_scanner_scan(void *payload, TSLexer *lexer, const bool *valid_symbols) {
    (void)payload;
    bool spaced = iswspace(lexer->lookahead);
    while (iswspace(lexer->lookahead)) {
        lexer->advance(lexer, true);
    }
    if (valid_symbols[AT_SIGIL] && lexer->lookahead == '@') {
        return scan_at_sigil(lexer);
    }
    if (!valid_symbols[DESCENDANT_OP] || !spaced) {
        return false;
    }
    lexer->mark_end(lexer);
    lexer->result_symbol = DESCENDANT_OP;

    int32_t next = lexer->lookahead;
    if (next == 'w') {
        return !is_guard(lexer);
    }
    if (next == '#' || next == '.' || next == '[' || next == '&' || next == '\\' || next >= 0x80 || iswalnum(next)) {
        return true;
    }
    // `a :hover` descends, `color : white` is a declaration.
    if (next == ':') {
        lexer->advance(lexer, false);
        return !iswspace(lexer->lookahead);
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
