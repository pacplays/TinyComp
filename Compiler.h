#ifndef COMPILER_H
#define COMPILER_H
 
/* On success, returns a malloc'd, NUL-terminated string of assembly
 source (caller must free()). On failure, returns NULL and prints a
 diagnostic 2 stderr.
 */
char *compile_lyra(const char *source);
 
#endif
 