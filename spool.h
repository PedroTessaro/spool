/* spool.h - build terminal user interfaces in C with the Elm Architecture.
 *
 * Single-header library. In exactly ONE .c file, before including any other
 * header, write:
 *
 *     #define SPOOL_IMPLEMENTATION
 *     #include "spool.h"
 *
 * Every other file just includes "spool.h".
 *
 * License: MIT (see the end of this file).
 */
/* Feature-test macros must come before ANY system header. With a strict
 * -std=c99 the C library hides POSIX extras (termios, SIGWINCH, ...), so the
 * implementation asks for them explicitly. This is why spool.h must be the
 * first include in the file that defines SPOOL_IMPLEMENTATION. */
#if defined(SPOOL_IMPLEMENTATION) && !defined(_WIN32)
#  ifndef _DEFAULT_SOURCE
#    define _DEFAULT_SOURCE      /* glibc/musl: POSIX + BSD extras */
#  endif
#  ifndef _DARWIN_C_SOURCE
#    define _DARWIN_C_SOURCE     /* macOS: same idea */
#  endif
#endif

#ifndef SPOOL_H
#define SPOOL_H

#include <stddef.h>
#include <stdint.h>

#define SPOOL_VERSION_MAJOR 0
#define SPOOL_VERSION_MINOR 1
#define SPOOL_VERSION_PATCH 0

#ifdef __cplusplus
extern "C" {
#endif

/* Returns the library version as "MAJOR.MINOR.PATCH". */
const char *spool_version(void);

#ifdef __cplusplus
}
#endif

#endif /* SPOOL_H */

/* ======================================================================== */
/*                              IMPLEMENTATION                              */
/* ======================================================================== */
#ifdef SPOOL_IMPLEMENTATION
#ifndef SPOOL__IMPLEMENTED
#define SPOOL__IMPLEMENTED

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Allocation hooks: define these before including spool.h to plug in your
 * own allocator. They follow the stb convention. */
#ifndef SPOOL_MALLOC
#  define SPOOL_MALLOC(size)       malloc(size)
#  define SPOOL_REALLOC(ptr, size) realloc(ptr, size)
#  define SPOOL_FREE(ptr)          free(ptr)
#endif

#define SPOOL__STR2(x) #x
#define SPOOL__STR(x) SPOOL__STR2(x)

const char *spool_version(void) {
    return SPOOL__STR(SPOOL_VERSION_MAJOR) "." SPOOL__STR(SPOOL_VERSION_MINOR)
           "." SPOOL__STR(SPOOL_VERSION_PATCH);
}

#endif /* SPOOL__IMPLEMENTED */
#endif /* SPOOL_IMPLEMENTATION */

/*
MIT License

Copyright (c) 2026 Pedro Tessaro

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/
