
#ifndef VM_H
#define VM_H
 
#include <stdint.h>
#include <stddef.h>

typedef enum
{
    OP_halt = 0, /* halt operator */
    OP_PUSH,     /* push imm32 */
    OP_POP,
    OP_DUP,
    OP_ADD, /* OP_ADD a,b ;pop a pop b,a+b get pushed*/
    OP_SUB,
    OP_MUL,
    OP_DIV,
    OP_EQ, /*if a==b,push 1 else 0*/
    OP_GT, /*greater than b?*/
    OP_LT, /*less than b?*/
    OP_LOAD /* push mem[<slot32]*/,
    OP_STORE, /* pushes mem[<slot32>]*/
    OP_JMP,   /* ip=<addr32>*/
    OP_JZ,    /*v = pop; if v==0 ip=<addr32>*/
    OP_PR, /*pop and print as a dec int newline*/
    OP_COUNT

} OpCode;

#define STACK_MAX 256
#define MEM_MAX 256

typedef struct {
    uint8_t *code; /* bytecode(8b) buffer-p n ot owned  */

    size_t code_len;
    int32_t stack[STACK_MAX];

    int sp;/*i for next free stack slot*/


    int32_t mem[MEM_MAX];

    size_t ip; /* inst pointer;byte offset*/

    int halted;
} VM;

typedef enum
{
    VM_OK = 0,
    VM_ER_SO,     /*stack overflow*/
    VM_ER_SU,     /*underflow*/
    VM_ER_DIVZ,   /* n/0 */
    VM_ER_OPCODE, /* bad */
    VM_ER_JMP,    /* bad */
    VM_ER_MEM,    /* bad */
    VM_ER_TRUNC
} VMer;
extern const char *opcode_names[OP_COUNT];

int opcode_has_operand(OpCode op);
void vm_init(VM *vm, uint8_t *code, size_t len);
VMer vm_run(VM *vm);
const char *vm_strer(VMer e);
void vm_dism(const uint8_t *code, size_t len);
#endif 

