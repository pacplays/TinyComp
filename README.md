# TinyComp
TinyVM is a custom 32-bit stack-based virtual machine, double-pass assembler, and high-level language compiler (Lyra) written from scratch in ANSI/ISO C.

The project demonstrates low-level software design, lexical analysis, recursive descent parsing, bytecode emission, and virtual machine architecture with dynamic symbol resolution.

architectural sequence:

[ Lyra Source (.lyra) ] 
          │
          -  (Compiler: Lexer + Parser)
[ TinyVM Assembly (.vasm) ] 
          │
          -  (Two-Pass Assembler)
[ TinyVM Bytecode (.vbc) ] 
          │
          -  (Stack-Based Virtual Machine)
[ Console Execution Output ]


Key Low Level Operations^:

OpCode:             Mnemonics:          Operand Format:         Purpose:
0x00                halt                                        Terminates current run
0x01                push                imm32                   Pushes a 32-bit immediate signed integer onto the evaluation stack  
0x02                pop                                         Discards the top stack value.   
0x03                dup                                         Duplicates the value at the top of the stack.
0x04                add                                         Pops b, pops a, pushes (a + b)
0x05                sub                                         Pops b, pops a, pushes (a - b)
0x06                mul                                         Pops b, pops a, pushes (a * b)
0x07                div                                         Pops b, pops a, pushes (a / b)
0x08                eq                                          Pops b, pops a, pushes 1 if (a==b);else 0
0x09                gt                                          Pops b, pops a, pushes 1 if (a>b);else 0
0x0A                lt                                          Pops b, pops a, pushes 1 if (a<b);else 0
0x0B                load                slot32                  pushes value from mem[slot32] to stack                        
0x0C                st                  slot32                  Pops top of stack and stores into mem[slot32]
0x0D                jmp                 addr32                  Sets ip = addr32
0x0E                jz                  addr32                  Pops top of stack; sets ip = addr32 if value is 0
0x0F                pr                                          Pops top of stack and prints to *stdout* with a newline.
