#include "tree_sitter/parser.h"

#include <string.h>
#include <wctype.h>

enum TokenType {
    DESCENDANT_OP,
    AT_SIGIL,
    DIGIT_PROPERTY,
    DIGIT_DOT,
    PERMISSIVE_VALUE,
    SELECTORS_START,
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
                // `@media: screen;` defines a variable. `@page :first` is the at-rule.
                skip(lexer);
                if (lexer->lookahead != ':' || strcmp(word, "page") == 0) {
                    return false;
                }
            }
        }
    }
    lexer->result_symbol = AT_SIGIL;
    return true;
}

static bool is_digit(int32_t c) { return c >= '0' && c <= '9'; }

// A map key that starts with a digit: `2xs:` or `0:`, followed by a space.
static bool scan_digit_property(TSLexer *lexer) {
    if (lexer->lookahead == '-') {
        lexer->advance(lexer, false);
        if (!is_digit(lexer->lookahead)) {
            return false;
        }
    }
    while (is_name_char(lexer->lookahead)) {
        lexer->advance(lexer, false);
    }
    lexer->mark_end(lexer);
    while (iswspace(lexer->lookahead)) {
        lexer->advance(lexer, false);
    }
    if (lexer->lookahead != ':') {
        return false;
    }
    lexer->advance(lexer, false);
    lexer->result_symbol = DIGIT_PROPERTY;
    return iswspace(lexer->lookahead) || lexer->lookahead == '-';
}

// The `.` of a mixin named like `.3D(`, which the grammar would read as a number.
static bool scan_digit_dot(TSLexer *lexer) {
    lexer->advance(lexer, false);
    lexer->mark_end(lexer);
    if (!is_digit(lexer->lookahead)) {
        return false;
    }
    bool has_letter = false;
    while (is_name_char(lexer->lookahead)) {
        has_letter = has_letter || !is_digit(lexer->lookahead);
        lexer->advance(lexer, false);
    }
    lexer->result_symbol = DIGIT_DOT;
    return has_letter && lexer->lookahead == '(';
}

// What reading ahead to the `;` or `}` that ends a value has found.
typedef struct {
    bool foreign;          // an arrow `=>`, or a `*` standing for an argument as in `read (*, *)`
    bool not_selector;     // something a selector list cannot hold
    bool selector_start;   // an item starting like `.a`, `#a`, `[`, `&`, `:` or `*`
    bool joined;           // a `,`, `>`, `~` or `+` between items
    bool only_selector;    // syntax no value has: `&`, a leading `:` or `*`, `[a=b]`, `]:hover`, `.a:hover`
    bool child_or_sibling; // a `>` or `~` between items
} ValueShape;

static bool is_hex_digit(int32_t c) { return is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

// Reading ahead gives up after this many colons: each `name:` starts a new read, so an unclosed string or comment
// would otherwise be read to the end of the file once per colon.
#define MAX_COLONS 256

// Reads a block comment whose `/` has been consumed and whose `*` is next.
static void skip_block_comment(TSLexer *lexer, uint32_t *colons) {
    lexer->advance(lexer, false);
    int32_t last = 0;
    while (!lexer->eof(lexer) && !(last == '*' && lexer->lookahead == '/')) {
        last = lexer->lookahead;
        *colons += last == ':';
        lexer->advance(lexer, false);
        if (*colons > MAX_COLONS) {
            return;
        }
    }
    if (!lexer->eof(lexer)) {
        lexer->advance(lexer, false);
    }
}

// Reads the name after a `#` and tells whether it is an id and not a color.
static bool read_id(TSLexer *lexer) {
    bool hex = true;
    while (is_name_char(lexer->lookahead)) {
        hex = hex && is_hex_digit(lexer->lookahead);
        lexer->advance(lexer, false);
    }
    return !hex;
}

// Reads a value. The end of the token stays where the caller marked it until the value proves to be foreign, and
// follows the last character from then on.
static ValueShape read_value(TSLexer *lexer) {
    ValueShape shape = {0};
    uint32_t depth = 0;
    int32_t quote = 0;
    int32_t previous = 0;
    bool item_start = true;
    bool first = true;
    bool after_colon = false;
    bool in_brackets = false;
    bool class_item = false;
    uint32_t colons = 0;
    while (!lexer->eof(lexer) && (shape.foreign || colons <= MAX_COLONS)) {
        int32_t c = lexer->lookahead;
        if (!quote && depth == 0 && (c == ';' || c == '}')) {
            break;
        }
        lexer->advance(lexer, false);
        colons += c == ':';
        if (!quote && c == '/' && lexer->lookahead == '*') {
            skip_block_comment(lexer, &colons);
            if (shape.foreign) {
                lexer->mark_end(lexer);
            }
            continue;
        }
        bool top = depth == 0 && !quote;
        if (c == '\\' && !lexer->eof(lexer)) {
            lexer->advance(lexer, false);
        } else if (quote) {
            // Inline JavaScript in backticks runs over lines.
            if (c == quote || (c == '\n' && quote != '`')) {
                quote = 0;
            }
        } else if (c == '"' || c == '\'' || c == '`') {
            quote = c;
            shape.not_selector = shape.not_selector || depth == 0;
        } else if (c == '(' || c == '[' || c == '{') {
            if (c == '[') {
                in_brackets = true;
            }
            if (top && c == '[') {
                shape.selector_start = shape.selector_start || item_start;
            } else if (top && c == '(') {
                // Only the arguments of a pseudo class, as in `.a:not(.b)`.
                shape.not_selector = shape.not_selector || !after_colon;
            } else if (top && c == '{' && previous != '@' && previous != '$') {
                // The block of a rule, not a value: stop before reading all of it.
                if (!shape.foreign) {
                    shape.not_selector = true;
                    break;
                }
            }
            depth++;
        } else if ((c == ')' || c == ']' || c == '}') && depth > 0) {
            depth--;
            in_brackets = in_brackets && c != ']';
        } else if ((previous == '=' && c == '>') || (previous == '(' && c == '*' && lexer->lookahead == ',')) {
            shape.foreign = true;
        } else if (depth > 0) {
            // Inside brackets only an attribute operator matters.
            shape.only_selector = shape.only_selector || (c == '=' && in_brackets);
        } else if (c == '.' && is_name_char(lexer->lookahead) && !is_digit(lexer->lookahead)) {
            shape.selector_start = shape.selector_start || item_start;
            class_item = class_item || item_start;
            // `.a .b` is a descendant selector.
            shape.joined = shape.joined || (item_start && !first);
        } else if (c == '#' && lexer->lookahead != '{') {
            bool id = read_id(lexer);
            shape.selector_start = shape.selector_start || (item_start && id);
            shape.not_selector = shape.not_selector || !id;
            class_item = class_item || (item_start && id);
            c = 'a';
        } else if (c == '&') {
            shape.only_selector = true;
            shape.selector_start = true;
        } else if (c == ':') {
            after_colon = true;
            shape.only_selector = shape.only_selector || first || previous == ']' || class_item;
            shape.selector_start = shape.selector_start || item_start;
        } else if (c == '*' && item_start && (first || previous == ',')) {
            shape.only_selector = true;
            shape.selector_start = true;
        } else if (c == ',' || c == '>' || c == '~' || c == '+') {
            shape.joined = true;
            shape.child_or_sibling = shape.child_or_sibling || c == '>' || c == '~';
        } else if (c == '@') {
            shape.not_selector = shape.not_selector || lexer->lookahead != '{';
        } else if (item_start && (is_digit(c) || c == '-' || c == '!' || c == '%' || c == '=' || c == '<')) {
            shape.not_selector = true;
        }
        if (!iswspace(c)) {
            previous = c;
            first = false;
            if (shape.foreign) {
                lexer->mark_end(lexer);
            }
        }
        item_start = iswspace(c) || c == ',' || c == '>' || c == '~' || c == '+';
        class_item = class_item && !item_start;
    }
    return shape;
}

static bool is_selector_list(ValueShape shape) {
    if (shape.not_selector || shape.foreign) {
        return false;
    }
    return shape.only_selector || (shape.joined && shape.selector_start) || shape.child_or_sibling;
}

// A value that Less passes through untouched, running to the `;` or `}` closing the declaration, or the empty token
// that opens a selector list held by a variable.
static bool scan_value(TSLexer *lexer, const bool *valid_symbols) {
    lexer->mark_end(lexer);
    ValueShape shape = read_value(lexer);
    if (shape.foreign && valid_symbols[PERMISSIVE_VALUE]) {
        lexer->result_symbol = PERMISSIVE_VALUE;
        return true;
    }
    if (valid_symbols[SELECTORS_START] && is_selector_list(shape)) {
        lexer->result_symbol = SELECTORS_START;
        return true;
    }
    return false;
}

// How far to look for the end of what follows a spaced `:`.
#define MAX_DECLARATION 256

// Tells whether a `;` or `}` comes before the `{` that a selector would need. `:extend(...)` stays a selector.
static bool ends_as_declaration(TSLexer *lexer) {
    const char *extend = "extend(";
    unsigned matched = 0;
    int32_t previous = ':';
    for (unsigned i = 0; i < MAX_DECLARATION && !lexer->eof(lexer); i++) {
        int32_t c = lexer->lookahead;
        if (extend[matched] != '\0' && i == matched && c == extend[matched] && extend[++matched] == '\0') {
            return false;
        }
        // A `;`, `{` or `}` inside a string or a comment ends nothing.
        if (c == '"' || c == '\'') {
            lexer->advance(lexer, false);
            for (; i < MAX_DECLARATION && !lexer->eof(lexer) && lexer->lookahead != '\n'; i++) {
                int32_t quoted = lexer->lookahead;
                lexer->advance(lexer, false);
                if (quoted == c) {
                    break;
                }
                if (quoted == '\\') {
                    lexer->advance(lexer, false);
                }
            }
            previous = c;
            continue;
        }
        if (c == '/') {
            lexer->advance(lexer, false);
            if (lexer->lookahead == '*') {
                lexer->advance(lexer, false);
                for (int32_t last = 0; i < MAX_DECLARATION && !lexer->eof(lexer); i++) {
                    int32_t inside = lexer->lookahead;
                    lexer->advance(lexer, false);
                    if (last == '*' && inside == '/') {
                        break;
                    }
                    last = inside;
                }
            } else if (lexer->lookahead == '/' && iswspace(previous)) {
                // After a space only: `url(//host)` is not a comment.
                for (; i < MAX_DECLARATION && !lexer->eof(lexer) && lexer->lookahead != '\n'; i++) {
                    lexer->advance(lexer, false);
                }
            }
            previous = c;
            continue;
        }
        if (c == ';') {
            return true;
        }
        if (c == '}' && previous != '{') {
            return true;
        }
        if (c == '{' && previous != '@' && previous != '$') {
            return false;
        }
        // An interpolation, skipped whole so that its `}` is not the end.
        if (c == '{') {
            while (!lexer->eof(lexer) && lexer->lookahead != '}' && i < MAX_DECLARATION) {
                lexer->advance(lexer, false);
                i++;
            }
        }
        previous = c;
        lexer->advance(lexer, false);
    }
    return false;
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
    // Error recovery marks every token valid: a value running to the next `;` would swallow good code.
    bool recovering = valid_symbols[DESCENDANT_OP] && valid_symbols[PERMISSIVE_VALUE];
    if (valid_symbols[DIGIT_PROPERTY] && 
        (is_digit(lexer->lookahead) || (lexer->lookahead == '-' && !valid_symbols[DESCENDANT_OP]))) {
        return scan_digit_property(lexer);
    }
    if (valid_symbols[DIGIT_DOT] && !valid_symbols[SELECTORS_START] && lexer->lookahead == '.' &&
        !(spaced && valid_symbols[DESCENDANT_OP])) {
        return scan_digit_dot(lexer);
    }
    // `@` is left to the sigil above and `{` opens a detached ruleset.
    if (valid_symbols[PERMISSIVE_VALUE] && !recovering && lexer->lookahead != '{') {
        return scan_value(lexer, valid_symbols);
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
    // `a :hover` descends, `color : white` and `color :white;` are declarations.
    if (next == ':') {
        lexer->advance(lexer, false);
        return !iswspace(lexer->lookahead) && !ends_as_declaration(lexer);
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
