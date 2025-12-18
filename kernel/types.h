/*
 * 系统类型定义头文件
*/

#ifndef _TYPES_H_
#define _TYPES_H_

/* ========== 基本无符号类型定义 ========== */
typedef unsigned char   uchar;   // 无符号字符类型
typedef unsigned short  ushort;  // 无符号短整型
typedef unsigned int    uint;    // 无符号整型
typedef unsigned long   ulong;   // 无符号长整型

/* ========== 明确位宽的整数类型（C99标准风格） ========== */
typedef unsigned char   uint8_t;    // 8位无符号整数
typedef signed char     int8_t;     // 8位有符号整数
typedef unsigned short  uint16_t;   // 16位无符号整数
typedef signed short    int16_t;    // 16位有符号整数
typedef unsigned int    uint32_t;   // 32位无符号整数
typedef signed int      int32_t;    // 32位有符号整数
typedef unsigned long   uint64_t;   // 64位无符号整数
typedef signed long     int64_t;    // 64位有符号整数

/* ========== 兼容性类型定义 ========== */
typedef uint8_t  uint8;   // 8位无符号整数（兼容旧代码）
typedef uint16_t uint16;  // 16位无符号整数（兼容旧代码）
typedef uint32_t uint32;  // 32位无符号整数（兼容旧代码）
typedef uint64_t uint64;  // 64位无符号整数（兼容旧代码）

/* ========== 指针和地址相关类型 ========== */
typedef uint64_t uintptr_t;  // 足够存放指针值的无符号整数类型
typedef uint64_t pde_t;      // 页目录项类型（假设64位系统）

/* ========== 大小和长度相关类型 ========== */
typedef uint32_t size_t;     // 大小类型，用于表示对象大小
typedef int32_t ssize_t;     // 有符号大小类型，用于表示可能为负的大小

#endif // _TYPES_H_