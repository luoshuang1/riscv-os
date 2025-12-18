// 这个头文件通常认为其他.h文件都应该include
#ifndef __COMMON_H__
#define __COMMON_H__

// 包含类型定义
#include "types.h"

// 类型定义

typedef char                   int8;
typedef short                  int16;
typedef int                    int32;
typedef long long              int64;
typedef unsigned char          uint8; 
typedef unsigned short         uint16;
typedef unsigned int           uint32;
// uint64 定义在 types.h 中，通过包含 types.h 获取

typedef unsigned long long         reg; 
typedef enum {false = 0, true = 1} bool;

#ifndef NULL
#define NULL ((void*)0)
#endif

// NCPU 定义在 proc.h 中，避免重复定义
// #define NCPU 2  // 已移除，使用 proc.h 中的定义

#endif