#include <stdio.h>
#include <string.h>
#include "tc_Header.h"

const char *opcode_names[OP_COUNT] = {
    "halt","push","pop","dup","add","sub","mul","div","eq","gt","lt","load","st","jmp","jz","pr"

};

int opcode_has_operand(OpCode op){

    switch(op){
        case OP_PUSH:
        case OP_LOAD:
        case OP_STORE:
        case OP_JMP:
        case OP_JZ:
            return 1;
        default:
            return 0;
    }
}

void vm_init(VM *vm, uint8_t *code,size_t len){
    memset(vm, 0, sizeof(*vm));
    vm->code = code;
    vm->code_len = len;
    vm->sp = 0;
    vm->ip = 0;
    vm->halted = 0;
}

const char *vm_strer(VMer e){
    switch(e){
        case VM_OK:
            return "ok";
        case VM_ER_SO:
            return "ER 0A:stack overflow.";
        case VM_ER_SU:
            return "ER 0B:stack underflow.";
        case VM_ER_DIVZ:
            return "ER 0C:division by zero";
        case VM_ER_OPCODE:
            return "ER 0D:unknown opcode";
        case VM_ER_JMP:
            return "ER 0E:jump target out of range.";
        case VM_ER_MEM:
            return "ER 0F:mem slot out of range.";
        case VM_ER_TRUNC:
            return "ER 10:truncated instruction;missing operand";
        }
        return "ERFF:unknown error encountered";
}


static int32_t read_i32(const uint8_t *code,size_t at){
    uint32_t u = (uint32_t)code[at]
    | ((uint32_t)code[at + 1] << 8)
    | ((uint32_t)code[at + 2] << 16)
    | ((uint32_t)code[at + 3] << 24);
    return (int32_t)u;
}


/* stack fixed below*/
static inline int push(VM *vm,int32_t num){
    if(vm->sp>=STACK_MAX)return 0;
    vm->stack[vm->sp++] = num;
    return 1;
}

static inline int pop(VM *vm,int32_t *out){
    if(vm->sp<=0)return 0;
    *out = vm->stack[--vm->sp];
    return 1;
} 

VMer vm_run(VM *vm){
    while(!vm->halted){
        if(vm->ip >= vm->code_len) return VM_ER_TRUNC;

        uint8_t raw_op = vm->code[vm->ip];
        if(raw_op >= OP_COUNT) return VM_ER_OPCODE;
        OpCode op = (OpCode)raw_op;

        size_t operand_at = vm->ip + 1;
        int32_t operand = 0;
        size_t next_ip = vm->ip + 1;

        if(opcode_has_operand(op)){
            if(operand_at + 4 > vm->code_len) return VM_ER_TRUNC;
            operand = read_i32(vm->code, operand_at);
            next_ip += 4;
        }

        int32_t a, b;

        switch(op){
            case OP_halt:
                vm->halted = 1;
                break;

            case OP_PUSH:
                if(!push(vm, operand)) return VM_ER_SO;
                break;

            case OP_POP:
                if(!pop(vm, &a)) return VM_ER_SU;
                break;

            case OP_DUP:
                if(vm->sp <= 0) return VM_ER_SU;
                if(!push(vm, vm->stack[vm->sp - 1])) return VM_ER_SO;
                break;

            case OP_ADD:
                if(!pop(vm,&b) || !pop(vm,&a)) return VM_ER_SU;
                if(!push(vm, a + b)) return VM_ER_SO;
                break;

            case OP_SUB:
                if(!pop(vm,&b) || !pop(vm,&a)) return VM_ER_SU;
                if(!push(vm, a - b)) return VM_ER_SO;
                break;

            case OP_MUL:
                if(!pop(vm,&b) || !pop(vm,&a)) return VM_ER_SU;
                if(!push(vm, a * b)) return VM_ER_SO;
                break;

            case OP_DIV:
                if(!pop(vm,&b) || !pop(vm,&a)) return VM_ER_SU;
                if(b == 0) return VM_ER_DIVZ;
                if(!push(vm, a / b)) return VM_ER_SO;
                break;

            case OP_EQ:
                if(!pop(vm,&b) || !pop(vm,&a)) return VM_ER_SU;
                if(!push(vm, a == b)) return VM_ER_SO;
                break;

            case OP_GT:
                if(!pop(vm,&b) || !pop(vm,&a)) return VM_ER_SU;
                if(!push(vm, a > b)) return VM_ER_SO;
                break;

            case OP_LT:
                if(!pop(vm,&b) || !pop(vm,&a)) return VM_ER_SU;
                if(!push(vm, a < b)) return VM_ER_SO;
                break;

            case OP_LOAD:
                if(operand < 0 || operand >= MEM_MAX) return VM_ER_MEM;
                if(!push(vm, vm->mem[operand])) return VM_ER_SO;
                break;

            case OP_STORE:
                if(operand < 0 || operand >= MEM_MAX) return VM_ER_MEM;
                if(!pop(vm,&a)) return VM_ER_SU;
                vm->mem[operand] = a;
                break;

            case OP_JMP:
                if(operand < 0 || (size_t)operand > vm->code_len) return VM_ER_JMP;
                next_ip = (size_t)operand;
                break;

            case OP_JZ:
                if(!pop(vm,&a)) return VM_ER_SU;
                if(a == 0){
                    if(operand < 0 || (size_t)operand > vm->code_len) return VM_ER_JMP;
                    next_ip = (size_t)operand;
                }
                break;

            case OP_PR:
                if(!pop(vm,&a)) return VM_ER_SU;
                printf("%d\n", a);
                break;

            default:
                return VM_ER_OPCODE;
        }

        vm->ip = next_ip;
    }
    return VM_OK;
}

void vm_dism(const uint8_t *code, size_t len){
    size_t ip = 0;
    while(ip < len){
        uint8_t raw_op = code[ip];
        if(raw_op >= OP_COUNT){
            printf("%6zu: <bad opcode 0x%02x>\n", ip, raw_op);
            ip++;
            continue;
        }
        OpCode op = (OpCode)raw_op;
        if(opcode_has_operand(op)){
            if(ip + 5 > len){
                printf("%6zu: %-5s <truncated>\n", ip, opcode_names[op]);
                break;
            }
            int32_t operand = read_i32(code, ip + 1);
            printf("%6zu: %-5s %d\n", ip, opcode_names[op], operand);
            ip += 5;
        } else {
            printf("%6zu: %-5s\n", ip, opcode_names[op]);
            ip += 1;
        }
    }}

