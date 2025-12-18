#ifndef STRING_H
#define STRING_H

#include "types.h"

/* ========== 字符串操作函数接口 ========== */

//计算字符串长度
size_t strlen(const char *s);

//复制字符串
char *strcpy(char *dst, const char *src);

//内存设置函数
void *memset(void *s, int c, size_t n);

//内存复制函数
void *memcpy(void *dest, const void *src, size_t n);

//内存移动函数（处理重叠）
void *memmove(void *dst, const void *src, size_t n);

//字符串比较函数
int strncmp(const char *p, const char *q, uint n);

//安全字符串复制函数
int safestrcpy(char *s, const char *t, int n);

#endif