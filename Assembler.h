/*no i dont want any other language sir visual*/

#ifndef ASSEMBLER_H
#define ASSEMBLER_H
#include <stdint.h>
#include <stddef.h>
int assemble(const char *source, uint8_t **out_code, size_t *out_len);
 
#endif
