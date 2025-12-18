#include "string.h"

/*
 * 计算字符串长度函数
 * 计算以'\0'结尾的字符串的长度
 * 参数：s - 要计算长度的字符串指针
 * 返回值：字符串的长度（不包括'\0'字符）
 */
size_t strlen(const char *s) {
    const char *current_pos = s;  // 当前位置指针
    
    // 遍历字符串直到遇到结束符
    while (*current_pos != '\0') {
        current_pos++;
    }
    
    // 返回字符串长度（当前位置 - 起始位置）
    return current_pos - s;
}

/*
 * 复制字符串函数，将源字符串完整复制到目标缓冲区
 * 参数：dst - 目标字符串缓冲区
 *       src - 源字符串指针
 * 返回值：目标字符串的指针
 */
char *strcpy(char *dst, const char *src) {
    char *dest_ptr = dst;  // 目标位置指针
    
    // 逐个字符复制，直到遇到源字符串的结束符
    while (*src != '\0') {
        *dest_ptr++ = *src++;
    }
    
    // 确保目标字符串以'\0'结尾
    *dest_ptr = '\0';
    
    return dst;  // 返回目标字符串指针
}

/*
 * 内存设置函数，将指定内存区域设置为指定值
 * 参数：s - 目标内存区域指针
 *       c - 要设置的值（转换为unsigned char）
 *       n - 要设置的字节数
 * 返回值：目标内存区域的指针
 */
void *memset(void *s, int c, size_t n) {
    unsigned char *p = (unsigned char *)s;
    unsigned char value = (unsigned char)c;
    
    // 逐个字节设置
    for (size_t i = 0; i < n; i++) {
        p[i] = value;
    }
    
    return s;
}

/*
 * 内存复制函数，将源内存区域复制到目标内存区域
 * 参数：dest - 目标内存区域指针
 *       src - 源内存区域指针
 *       n - 要复制的字节数
 * 返回值：目标内存区域的指针
 */
void *memcpy(void *dest, const void *src, size_t n) {
    unsigned char *d = (unsigned char *)dest;
    const unsigned char *s = (const unsigned char *)src;
    
    // 逐个字节复制
    for (size_t i = 0; i < n; i++) {
        d[i] = s[i];
    }
    
    return dest;
}

/*
 * 内存移动函数，将源内存区域移动到目标内存区域
 * 与 memcpy 不同，memmove 可以安全地处理重叠的内存区域
 * 参数：dst - 目标内存区域指针
 *       src - 源内存区域指针
 *       n - 要移动的字节数
 * 返回值：目标内存区域的指针
 */
void *memmove(void *dst, const void *src, size_t n) {
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    
    if (d < s) {
        // 从前往后复制
        for (size_t i = 0; i < n; i++) {
            d[i] = s[i];
        }
    } else if (d > s) {
        // 从后往前复制（处理重叠）
        for (size_t i = n; i > 0; i--) {
            d[i-1] = s[i-1];
        }
    }
    return dst;
}

/*
 * 字符串比较函数，比较两个字符串的前n个字符
 * 参数：p - 第一个字符串指针
 *       q - 第二个字符串指针
 *       n - 要比较的字符数
 * 返回值：如果相等返回0，否则返回差值
 */
int strncmp(const char *p, const char *q, uint n) {
    while (n > 0 && *p && *p == *q) {
        n--, p++, q++;
    }
    if (n == 0)
        return 0;
    return (uchar)*p - (uchar)*q;
}

/*
 * 安全字符串复制函数，带长度限制
 * 参数：s - 目标字符串缓冲区
 *       t - 源字符串指针
 *       n - 缓冲区大小
 * 返回值：复制的字符数（不包括null终止符），失败返回-1
 */
int safestrcpy(char *s, const char *t, int n) {
    char *os;
    os = s;
    if (n <= 0)
        return -1;
    while (--n > 0 && (*s++ = *t++) != 0)
        ;
    *s = 0;
    return (int)(s - os);
}