#ifndef __CONSOLE_H__
#define __CONSOLE_H__
#include "common.h"
void console_init(void);
void console_putc(int c);
static inline void console_write(const char *s){ if(!s) return; while(*s) console_putc((unsigned char)*s++); }
#endif
