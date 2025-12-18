#ifndef __SPRINTF_MINI_H__
#define __SPRINTF_MINI_H__
#include <stdarg.h>
#include <stddef.h>
int vsnprintf(char* buf, size_t n, const char* fmt, va_list ap);
int snprintf (char* buf, size_t n, const char* fmt, ...);
int sprintf  (char* buf, const char* fmt, ...);
#endif
