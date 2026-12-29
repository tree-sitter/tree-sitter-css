#include "tree_sitter/parser.h"

#include <wctype.h>

enum TokenType {
    DESCENDANT_OP,
    PSEUDO_CLASS_SELECTOR_COLON,
    ERROR_RECOVERY,
};

static inline void advance(TSLexer *lexer) { lexer->advance(lexer, false); }

static inline void skip(TSLexer *lexer) { lexer->advance(lexer, true); }

void *tree_sitter_css_external_scanner_create() { return NULL; }

void tree_sitter_css_external_scanner_destroy(void *payload) {}

unsigned tree_sitter_css_external_scanner_serialize(void *payload, char *buffer) { return 0; }

void tree_sitter_css_external_scanner_deserialize(void *payload, const char *buffer, unsigned length) {}

// A colon can introduce a nested selector or a declaration. Ignore braces in
// strings and comments when looking ahead for the start of a nested block.
static bool scan_for_block_start(TSLexer *lexer) {
    int32_t quote = 0;
    bool in_comment = false;

    while (!lexer->eof(lexer)) {
        int32_t ch = lexer->lookahead;
        if (!quote && !in_comment) {
            if (ch == '{') {
                return true;
            }
            if (ch == ';' || ch == '}') {
                return false;
            }
        }
        advance(lexer);

        if (quote) {
            if (ch == quote || ch == '\n' || ch == '\r' || ch == '\f') {
                quote = 0;
            } else if (ch == '\\' && !lexer->eof(lexer)) {
                if (lexer->lookahead == '\r') {
                    advance(lexer);
                    if (lexer->lookahead != '\n') {
                        continue;
                    }
                }
                advance(lexer);
            }
        } else if (in_comment) {
            if (ch == '*' && lexer->lookahead == '/') {
                advance(lexer);
                in_comment = false;
            }
        } else if (ch == '\'' || ch == '"') {
            quote = ch;
        } else if (ch == '/' && lexer->lookahead == '*') {
            advance(lexer);
            in_comment = true;
        }
    }

    return false;
}

bool tree_sitter_css_external_scanner_scan(void *payload, TSLexer *lexer, const bool *valid_symbols) {
    if (valid_symbols[ERROR_RECOVERY]) {
        return false;
    }

    if (iswspace(lexer->lookahead) && valid_symbols[DESCENDANT_OP]) {
        lexer->result_symbol = DESCENDANT_OP;

        skip(lexer);
        while (iswspace(lexer->lookahead)) {
            skip(lexer);
        }
        lexer->mark_end(lexer);

        if (lexer->lookahead == '#' || lexer->lookahead == '.' || lexer->lookahead == '[' || lexer->lookahead == '-' ||
            lexer->lookahead == '*' || iswalnum(lexer->lookahead)) {
            return true;
        }

        if (lexer->lookahead == ':') {
            advance(lexer);
            if (iswspace(lexer->lookahead)) {
                return false;
            }
            return scan_for_block_start(lexer);
        }
    }

    if (valid_symbols[PSEUDO_CLASS_SELECTOR_COLON]) {
        while (iswspace(lexer->lookahead)) {
            skip(lexer);
        }
        if (lexer->lookahead == ':') {
            advance(lexer);
            if (lexer->lookahead == ':') {
                return false;
            }
            lexer->mark_end(lexer);
            lexer->result_symbol = PSEUDO_CLASS_SELECTOR_COLON;

            // Preserve a pseudo-class token at EOF for error recovery.
            return scan_for_block_start(lexer) || lexer->eof(lexer);
        }
    }

    return false;
}
