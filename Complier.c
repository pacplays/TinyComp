#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <setjmp.h>
#include <stdarg.h>
#include "compiler.h"

/* ============================================================
 * Lyra (similar to C lowkey simple like python)
 *
 *   var x = 1 + 2 * 3;
 *   x = x + 1;
 *   print x;
 *   if (x > 5) { print 1; } else { print 0; }
 *   while (x < 10) { x = x + 1; print x; }
 *
/* ----------------Lexer ---------------------------- */

typedef enum {
    T_NUM, T_IDENT,
    T_PLUS, T_MINUS, T_STAR, T_SLASH,
    T_ASSIGN, T_EQ, T_LT, T_GT,
    T_LPAREN, T_RPAREN, T_LBRACE, T_RBRACE, T_SEMI,
    T_KW_VAR, T_KW_IF, T_KW_ELSE, T_KW_WHILE, T_KW_PRINT,
    T_EOF
} TokType;

typedef struct {
    TokType type;
    char text[64];
    int line;
} Token;

typedef struct {
    Token *toks;
    size_t n, cap;
} TokBuf;

static void tb_push(TokBuf *tb, TokType type, const char *text, int line) {
    if (tb->n == tb->cap) {
        tb->cap = tb->cap ? tb->cap * 2 : 64;
        tb->toks = realloc(tb->toks, tb->cap * sizeof(Token));
    }
    Token *t = &tb->toks[tb->n++];
    t->type = type;
    strncpy(t->text, text, sizeof(t->text) - 1);
    t->text[sizeof(t->text) - 1] = '\0';
    t->line = line;
}

static jmp_buf err_jmp;

static void fail(int line, const char *msg) {
    fprintf(stderr, "lyra: line %d: %s\n", line, msg);
    longjmp(err_jmp, 1);
}

static TokBuf lex(const char *src) {
    TokBuf tb; memset(&tb, 0, sizeof(tb));
    const char *p = src;
    int line = 1;

    while (*p) {
        if (*p == '\n') { line++; p++; continue; }
        if (isspace((unsigned char)*p)) { p++; continue; }
        if (p[0] == '/' && p[1] == '/') {
            while (*p && *p != '\n') p++;
            continue;
        }
        if (isdigit((unsigned char)*p)) {
            const char *start = p;
            while (isdigit((unsigned char)*p)) p++;
            char buf[64];
            size_t len = (size_t)(p - start);
            if (len >= sizeof(buf)) len = sizeof(buf) - 1;
            memcpy(buf, start, len); buf[len] = '\0';
            tb_push(&tb, T_NUM, buf, line);
            continue;
        }
        if (isalpha((unsigned char)*p) || *p == '_') {
            const char *start = p;
            while (isalnum((unsigned char)*p) || *p == '_') p++;
            char buf[64];
            size_t len = (size_t)(p - start);
            if (len >= sizeof(buf)) len = sizeof(buf) - 1;
            memcpy(buf, start, len); buf[len] = '\0';
            TokType t = T_IDENT;
            if      (strcmp(buf, "var") == 0)   t = T_KW_VAR;
            else if (strcmp(buf, "if") == 0)    t = T_KW_IF;
            else if (strcmp(buf, "else") == 0)  t = T_KW_ELSE;
            else if (strcmp(buf, "while") == 0) t = T_KW_WHILE;
            else if (strcmp(buf, "print") == 0) t = T_KW_PRINT;
            tb_push(&tb, t, buf, line);
            continue;
        }
        switch (*p) {
            case '+': tb_push(&tb, T_PLUS, "+", line); p++; continue;
            case '-': tb_push(&tb, T_MINUS, "-", line); p++; continue;
            case '*': tb_push(&tb, T_STAR, "*", line); p++; continue;
            case '/': tb_push(&tb, T_SLASH, "/", line); p++; continue;
            case '(': tb_push(&tb, T_LPAREN, "(", line); p++; continue;
            case ')': tb_push(&tb, T_RPAREN, ")", line); p++; continue;
            case '{': tb_push(&tb, T_LBRACE, "{", line); p++; continue;
            case '}': tb_push(&tb, T_RBRACE, "}", line); p++; continue;
            case ';': tb_push(&tb, T_SEMI, ";", line); p++; continue;
            case '=':
                if (p[1] == '=') { tb_push(&tb, T_EQ, "==", line); p += 2; }
                else { tb_push(&tb, T_ASSIGN, "=", line); p += 1; }
                continue;
            case '<': tb_push(&tb, T_LT, "<", line); p++; continue;
            case '>': tb_push(&tb, T_GT, ">", line); p++; continue;
            default: {
                char msg[64];
                snprintf(msg, sizeof(msg), "unexpected character '%c'", *p);
                fail(line, msg);
            }
        }
    }
    tb_push(&tb, T_EOF, "<eof>", line);
    return tb;
}

/* ---------------------------- Parser / Codegen ---------------------------- */

typedef struct {
    char *data;
    size_t len, cap;
} StrBuf;

static void sb_init(StrBuf *sb) { memset(sb, 0, sizeof(*sb)); }

static void sb_appendf(StrBuf *sb, const char *fmt, ...) {
    char tmp[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n < 0) return;
    size_t need = sb->len + (size_t)n + 1;
    if (need > sb->cap) {
        while (sb->cap < need) sb->cap = sb->cap ? sb->cap * 2 : 256;
        sb->data = realloc(sb->data, sb->cap);
    }
    memcpy(sb->data + sb->len, tmp, (size_t)n);
    sb->len += (size_t)n;
    sb->data[sb->len] = '\0';
}

typedef struct {
    Token *toks;
    size_t pos;
    StrBuf out;
    int label_counter;
} Parser;

static Token *cur(Parser *ps) { return &ps->toks[ps->pos]; }
static Token *advance(Parser *ps) { Token *t = &ps->toks[ps->pos]; if (t->type != T_EOF) ps->pos++; return t; }
static int check(Parser *ps, TokType t) { return cur(ps)->type == t; }

static Token *expect(Parser *ps, TokType t, const char *what) {
    if (cur(ps)->type != t) {
        char msg[96];
        snprintf(msg, sizeof(msg), "expected %s but got '%s'", what, cur(ps)->text);
        fail(cur(ps)->line, msg);
    }
    return advance(ps);
}

static int new_label(Parser *ps) { return ps->label_counter++; }

static void parse_expr(Parser *ps);

static void parse_primary(Parser *ps) {
    Token *t = cur(ps);
    if (t->type == T_NUM) {
        advance(ps);
        sb_appendf(&ps->out, "    push %s\n", t->text);
    } else if (t->type == T_IDENT) {
        advance(ps);
        sb_appendf(&ps->out, "    load %s\n", t->text);
    } else if (t->type == T_LPAREN) {
        advance(ps);
        parse_expr(ps);
        expect(ps, T_RPAREN, "')'");
    } else {
        fail(t->line, "expected a number, identifier, or '('");
    }
}

static void parse_unary(Parser *ps) {
    if (check(ps, T_MINUS)) {
        advance(ps);
        sb_appendf(&ps->out, "    push 0\n");
        parse_unary(ps);
        sb_appendf(&ps->out, "    sub\n");
    } else {
        parse_primary(ps);
    }
}

static void parse_factor(Parser *ps) {
    parse_unary(ps);
    while (check(ps, T_STAR) || check(ps, T_SLASH)) {
        TokType op = advance(ps)->type;
        parse_unary(ps);
        sb_appendf(&ps->out, "    %s\n", op == T_STAR ? "mul" : "div");
    }
}

static void parse_term(Parser *ps) {
    parse_factor(ps);
    while (check(ps, T_PLUS) || check(ps, T_MINUS)) {
        TokType op = advance(ps)->type;
        parse_factor(ps);
        sb_appendf(&ps->out, "    %s\n", op == T_PLUS ? "add" : "sub");
    }
}

static void parse_comparison(Parser *ps) {
    parse_term(ps);
    if (check(ps, T_EQ) || check(ps, T_LT) || check(ps, T_GT)) {
        TokType op = advance(ps)->type;
        parse_term(ps);
        sb_appendf(&ps->out, "    %s\n", op == T_EQ ? "eq" : op == T_LT ? "lt" : "gt");
    }
}

static void parse_expr(Parser *ps) { parse_comparison(ps); }

static void parse_stmt(Parser *ps);

static void parse_block(Parser *ps) {
    expect(ps, T_LBRACE, "'{'");
    while (!check(ps, T_RBRACE) && !check(ps, T_EOF)) parse_stmt(ps);
    expect(ps, T_RBRACE, "'}'");
}

static void parse_stmt(Parser *ps) {
    if (check(ps, T_KW_VAR)) {
        advance(ps);
        Token *name = expect(ps, T_IDENT, "identifier");
        expect(ps, T_ASSIGN, "'='");
        parse_expr(ps);
        expect(ps, T_SEMI, "';'");
        sb_appendf(&ps->out, "    st %s\n", name->text);

    } else if (check(ps, T_KW_PRINT)) {
        advance(ps);
        parse_expr(ps);
        expect(ps, T_SEMI, "';'");
        sb_appendf(&ps->out, "    pr\n");

    } else if (check(ps, T_KW_IF)) {
        advance(ps);
        expect(ps, T_LPAREN, "'('");
        parse_expr(ps);
        expect(ps, T_RPAREN, "')'");
        int lbl = new_label(ps);
        sb_appendf(&ps->out, "    jz else_%d\n", lbl);
        parse_block(ps);
        sb_appendf(&ps->out, "    jmp endif_%d\n", lbl);
        sb_appendf(&ps->out, "else_%d:\n", lbl);
        if (check(ps, T_KW_ELSE)) {
            advance(ps);
            parse_block(ps);
        }
        sb_appendf(&ps->out, "endif_%d:\n", lbl);

    } else if (check(ps, T_KW_WHILE)) {
        advance(ps);
        expect(ps, T_LPAREN, "'('");
        int lbl = new_label(ps);
        sb_appendf(&ps->out, "loop_%d:\n", lbl);
        parse_expr(ps);
        expect(ps, T_RPAREN, "')'");
        sb_appendf(&ps->out, "    jz endloop_%d\n", lbl);
        parse_block(ps);
        sb_appendf(&ps->out, "    jmp loop_%d\n", lbl);
        sb_appendf(&ps->out, "endloop_%d:\n", lbl);

    } else if (check(ps, T_IDENT)) {
        Token *name = advance(ps);
        expect(ps, T_ASSIGN, "'='");
        parse_expr(ps);
        expect(ps, T_SEMI, "';'");
        sb_appendf(&ps->out, "    st %s\n", name->text);

    } else {
        fail(cur(ps)->line, "expected a statement");
    }
}

char *compile_lyra(const char *source) {
    TokBuf tb = lex(source);

    Parser ps;
    ps.toks = tb.toks;
    ps.pos = 0;
    ps.label_counter = 0;
    sb_init(&ps.out);

    if (setjmp(err_jmp) != 0) {
        free(tb.toks);
        free(ps.out.data);
        return NULL;
    }

    while (!check(&ps, T_EOF)) parse_stmt(&ps);
    sb_appendf(&ps.out, "    halt\n");

    free(tb.toks);
    return ps.out.data;
}