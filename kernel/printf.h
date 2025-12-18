#ifndef PRINTF_H
#define PRINTF_H

#include "types.h"

/* ========== 格式化输出函数接口 ========== */

//格式化输出到控制台
int printf(const char *fmt, ...);

//格式化输出到字符串缓冲区
int sprintf(char *buf, const char *fmt, ...);

//系统紧急错误处理函数
void panic(const char *s);

#endif