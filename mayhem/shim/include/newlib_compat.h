/* newlib (ESP-IDF libc) functions glibc lacks. Force-included by mayhem/build.sh. */
#pragma once
static inline int fls(int x) { return x ? 32 - __builtin_clz((unsigned)x) : 0; }
