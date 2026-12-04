
#define _POSIX_C_SOURCE 200809L

#ifdef _MSC_VER
#define strtok_r strtok_s
#define strdup _strdup
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "Assembler.h"
#include "tc_Header.h"
#define MAX_NAME 64
typedef struct { char name[MAX_NAME]; size_t addr; } Label;
typedef struct { char name[MAX_NAME]; int slot; } Var;
typedef struct {
    Label *labels; size_t nlabels, cap_labels;
    Var   *vars;   size_t nvars,   cap_vars;
} SymTab;
static int text_casecmp(const char *a, const char *b) {
    while (*a && *b) {
        unsigned char ca = (unsigned char)tolower((unsigned char)*a++);
        unsigned char cb = (unsigned char)tolower((unsigned char)*b++);
        if (ca != cb) return (int)ca - (int)cb;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}
static void symtab_init(SymTab *s) {
    memset(s, 0, sizeof(*s));
}
static void symtab_free(SymTab *s) {
    free(s->labels);
    free(s->vars);
}
static Label *find_label(SymTab *s, const char *name) {
    for (size_t i = 0; i < s->nlabels; i++)
        if (strcmp(s->labels[i].name, name) == 0) return &s->labels[i];
    return NULL;
}
static void add_label(SymTab *s, const char *name, size_t addr) {
    if (s->nlabels == s->cap_labels) {
        s->cap_labels = s->cap_labels ? s->cap_labels * 2 : 8;
        s->labels = realloc(s->labels, s->cap_labels * sizeof(Label));
    }
    strncpy(s->labels[s->nlabels].name, name, MAX_NAME - 1);
    s->labels[s->nlabels].name[MAX_NAME - 1] = '\0';
    s->labels[s->nlabels].addr = addr;
    s->nlabels++;
}
static Var *find_var(SymTab *s, const char *name) {
    for (size_t i = 0; i < s->nvars; i++)
        if (strcmp(s->vars[i].name, name) == 0) return &s->vars[i];
    return NULL;
}
static int var_slot(SymTab *s, const char *name) {
    Var *v = find_var(s, name);
    if (v) return v->slot;
    if (s->nvars == s->cap_vars) {
        s->cap_vars = s->cap_vars ? s->cap_vars * 2 : 8;
        s->vars = realloc(s->vars, s->cap_vars * sizeof(Var));
    }
    strncpy(s->vars[s->nvars].name, name, MAX_NAME - 1);
    s->vars[s->nvars].name[MAX_NAME - 1] = '\0';
    s->vars[s->nvars].slot = (int)s->nvars;
    return (int)(s->nvars++);
}
/*matches a mnemonic against the short forms in opcode_names[]*/
static int opcode_from_name(const char *name, OpCode *out) {
    for (int i = 0; i < OP_COUNT; i++) {
        if (text_casecmp(name, opcode_names[i]) == 0) {
            *out = (OpCode)i;
            return 1;
        }
    }
    return 0;
}
static int is_int_literal(const char *s) {
    if (!*s) return 0;
    const char *p = s;
    if (*p == '-' || *p == '+') p++;
    if (!*p) return 0;
    while (*p) { if (!isdigit((unsigned char)*p)) return 0; p++; }
    return 1;
}
/* Strips a ';' or '#' comment*/
static char *strip(char *line) {
    for (char *p = line; *p; p++) {
        if (*p == ';' || *p == '#') { *p = '\0'; break; }
    }
    while (*line && isspace((unsigned char)*line)) line++;
    size_t n = strlen(line);
    while (n > 0 && isspace((unsigned char)line[n - 1])) line[--n] = '\0';
    return line;
}
/* growable byte buffer*/
typedef struct { uint8_t *data; size_t len, cap; } ByteBuf;

static void bb_push_byte(ByteBuf *b, uint8_t v) {
    if (b->len == b->cap) {
        b->cap = b->cap ? b->cap * 2 : 64;
        b->data = realloc(b->data, b->cap);
    }
    b->data[b->len++] = v;
}
static void bb_push_i32(ByteBuf *b, int32_t v) {
    uint32_t u = (uint32_t)v;
    bb_push_byte(b, (uint8_t)(u & 0xFF));
    bb_push_byte(b, (uint8_t)((u >> 8) & 0xFF));
    bb_push_byte(b, (uint8_t)((u >> 16) & 0xFF));
    bb_push_byte(b, (uint8_t)((u >> 24) & 0xFF));
}
/* kinda tokenizer Returns 0, 1 or 2 depending on how many tokens were found. */
static int split_tokens(char *line, char **tok1, char **tok2) {
    char *p = line;
    while (*p && isspace((unsigned char)*p)) p++;
    if (!*p) return 0;
    *tok1 = p;
    while (*p && !isspace((unsigned char)*p)) p++;
    if (*p) {
        *p = '\0';
        p++;
        while (*p && isspace((unsigned char)*p)) p++;
    }
    if (!*p) return 1;
    *tok2 = p;
    return 2;
}
int assemble(const char *source, uint8_t **out_code, size_t *out_len) {
    SymTab sym;
    symtab_init(&sym);
    char *src_copy = strdup(source);
    /*1: compute addresses of labels & variable slots*/
    {
        char *buf = strdup(source);
        size_t addr = 0;
        int lineno = 0;
        char *saveptr = NULL;
        char *line = strtok_r(buf, "\n", &saveptr);
        while (line) {
            lineno++;
            char *s = strip(line);
            if (*s) {
                size_t slen = strlen(s);
                if (s[slen - 1] == ':') {
                    s[slen - 1] = '\0';
                    if (find_label(&sym, s)) {
                        fprintf(stderr, "line %d: duplicate label '%s'\n", lineno, s);
                        free(buf); free(src_copy); symtab_free(&sym);
                        return 1;
                    }
                    add_label(&sym, s, addr);
                } else {
                    char *tok1 = NULL, *tok2 = NULL;
                    int ntok = split_tokens(s, &tok1, &tok2);
                    if (ntok == 0) { line = strtok_r(NULL, "\n", &saveptr); continue; }
                    OpCode op;
                    if (!opcode_from_name(tok1, &op)) {
                        fprintf(stderr, "line %d: unknown instruction '%s'\n", lineno, tok1);
                        free(buf); free(src_copy); symtab_free(&sym);
                        return 1;
                    }
                    if (opcode_has_operand(op) && ntok != 2) {
                        fprintf(stderr, "line %d: '%s' requires an operand\n", lineno, tok1);
                        free(buf); free(src_copy); symtab_free(&sym);
                        return 1;
                    }
                    if (!opcode_has_operand(op) && ntok != 1) {
                        fprintf(stderr, "line %d: '%s' takes no operand\n", lineno, tok1);
                        free(buf); free(src_copy); symtab_free(&sym);
                        return 1;
                    }
                  /*loader*/
                    if ((op == OP_LOAD || op == OP_STORE) && !is_int_literal(tok2)) {
                        var_slot(&sym, tok2);
                    }
                    addr += opcode_has_operand(op) ? 5 : 1;
                }
            }
            line = strtok_r(NULL, "\n", &saveptr);
        }
        free(buf);
    }
/*2:bytecode emission*/
    ByteBuf bb; memset(&bb, 0, sizeof(bb));
    {
        int lineno = 0;
        char *saveptr = NULL;
        char *line = strtok_r(src_copy, "\n", &saveptr);
        while (line) {
            lineno++;
            char *s = strip(line);
            if (*s) {
                size_t slen = strlen(s);
                if (s[slen - 1] == ':') {
                    /* keep empty for label*/
                } else {
                    char *tok1 = NULL, *tok2 = NULL;
                    int ntok = split_tokens(s, &tok1, &tok2);
                    if (ntok == 0) { line = strtok_r(NULL, "\n", &saveptr); continue; }
                    OpCode op = OP_halt;
                    opcode_from_name(tok1, &op); /* already validated in pass 1 */
                    bb_push_byte(&bb, (uint8_t)op);
                    if (opcode_has_operand(op)) {
                        int32_t value;
                        if (op == OP_JMP || op == OP_JZ) {
                            if (is_int_literal(tok2)) {
                                value = (int32_t)strtol(tok2, NULL, 10);
                            } else {
                                Label *l = find_label(&sym, tok2);
                                if (!l) {
                                    fprintf(stderr, "line %d: undefined label '%s'\n", lineno, tok2);
                                    free(bb.data); free(src_copy); symtab_free(&sym);
                                    return 1;
                                }
                                value = (int32_t)l->addr;
                            }
                        } else if (op == OP_LOAD || op == OP_STORE) {
                            if (is_int_literal(tok2)) {
                                value = (int32_t)strtol(tok2, NULL, 10);
                            } else {
                                Var *v = find_var(&sym, tok2);

                                if (!v) {
                                    fprintf(stderr, "line %d: undefined variable '%s'\n", lineno, tok2);
                                    free(src_copy);
                                    free(bb.data);
                                    symtab_free(&sym);
                                    return 1;

                                }
                                value = (int32_t)v->slot;
                            }
                        } else { /* OP_PUSH */
                            if (!is_int_literal(tok2)) {
                                fprintf(stderr, "line %d: push requires an integer literal, got '%s'\n", lineno, tok2);
                                free(bb.data); free(src_copy); symtab_free(&sym);
                                return 1;
                            }
                            value = (int32_t)strtol(tok2, NULL, 10);
                        }
                        bb_push_i32(&bb, value);
                    }
                }
            }
            line = strtok_r(NULL, "\n", &saveptr);
        }
    }
    free(src_copy);
    symtab_free(&sym);
    *out_code = bb.data;
    *out_len = bb.len;
    return 0;
}
