/*
 * 延时函数头文件
 * 功能：定义系统延时函数的接口
*/

#ifndef SLEEP_H
#define SLEEP_H

#include "types.h"

/* ========== 延时函数接口 ========== */

//系统延时函数（重命名为 sleep_ms 避免与进程同步的 sleep 函数冲突）
void sleep_ms(uint32_t ms);

#endif