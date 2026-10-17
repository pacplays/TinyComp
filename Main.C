#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tc_Header.h"
#include "assembler.h"
#include "compiler.h"
 
static char *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return NULL; }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)size + 1);
    size_t n = fread(buf, 1, (size_t)size, f);
    buf[n] = '\0';
    fclose(f);
    if (out_len) *out_len = n;
    return buf;
}
 
static int write_file(const char *path, const uint8_t *data, size_t len) {
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return 1; }
    fwrite(data, 1, len, f);
    fclose(f);
    return 0;
}
 
static void usage(const char *prog) {
    fprintf(stderr,
        "TinyComp - a stack-based virtual machine and toolchain\n\n"
        "Usage:\n"
        "  %s run <file.vbc>                 Execute a bytecode file\n"
        "  %s asm <file.vasm> [-o out.vbc]    Assemble asm text to bytecode\n"
        "  %s comp <file.lyra> [-o out.vbc][-S] Compile Lyra source to bytecode\n"
        "                                      (-S prints the generated assembly and stops)\n"
        "  %s disasm <file.vbc>               Disassemble a bytecode file\n",
        prog, prog, prog, prog);
}
 
int main(int argc, char **argv) {
    if (argc < 3) { usage(argv[0]); return 1; }
 
    const char *cmd = argv[1];
    const char *in_path = argv[2];
    const char *out_path = NULL;
    int dash_S = 0;
 
    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) { out_path = argv[++i]; }
        else if (strcmp(argv[i], "-S") == 0) { dash_S = 1; }
    }
 
    if (strcmp(cmd, "run") == 0) {
        size_t len;
        char *raw = read_file(in_path, &len);
        if (!raw) return 1;
        VM vm;
        vm_init(&vm, (uint8_t *)raw, len);
        VMer err = vm_run(&vm);
        if (err != VM_OK) {
            fprintf(stderr, "runtime error at ip=%zu: %s\n", vm.ip, vm_strer(err));
            free(raw);
            return 1;
        }
        free(raw);
        return 0;
 
    } else if (strcmp(cmd, "asm") == 0) {
        char *src = read_file(in_path, NULL);
        if (!src) return 1;
        uint8_t *code; size_t len;
        if (assemble(src, &code, &len) != 0) { free(src); return 1; }
        free(src);
        if (!out_path) out_path = "a.vbc";
        int rc = write_file(out_path, code, len);
        free(code);
        return rc;
 
    } else if (strcmp(cmd, "compile") == 0) {
        char *src = read_file(in_path, NULL);
        if (!src) return 1;
        char *asm_text = compile_lyra(src);
        free(src);
        if (!asm_text) return 1;
 
        if (dash_S) {
            fputs(asm_text, stdout);
            free(asm_text);
            return 0;
        }
 
        uint8_t *code; size_t len;
        if (assemble(asm_text, &code, &len) != 0) { free(asm_text); return 1; }
        free(asm_text);
        if (!out_path) out_path = "a.vbc";
        int rc = write_file(out_path, code, len);
        free(code);
        return rc;
 
    } else if (strcmp(cmd, "disasm") == 0) {
        size_t len;
        char *raw = read_file(in_path, &len);
        if (!raw) return 1;
        vm_dism((uint8_t *)raw, len);
        free(raw);
        return 0;
 
    } else {
        usage(argv[0]);
        return 1;
    }
}
