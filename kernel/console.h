/*
 * 控制台子系统头文件
*/

#ifndef CONSOLE_H
#define CONSOLE_H

#include "types.h"

/* ========== ANSI控制序列定义 ========== */
#define ANSI_COLOR_RESET   "\033[0m"     // 重置所有颜色和格式
#define ANSI_CLEAR_SCREEN  "\033[2J\033[H"  // 清屏并移动光标到左上角

/* ========== 文本颜色代码定义 ========== */
#define FG_BLACK   30  // 黑色前景
#define FG_RED     31  // 红色前景
#define FG_GREEN   32  // 绿色前景
#define FG_YELLOW  33  // 黄色前景
#define FG_BLUE    34  // 蓝色前景
#define FG_MAGENTA 35  // 洋红色前景
#define FG_CYAN    36  // 青色前景
#define FG_WHITE   37  // 白色前景

/* ========== 背景颜色代码定义 ========== */
#define BG_BLACK   40  // 黑色背景
#define BG_RED     41  // 红色背景
#define BG_GREEN   42  // 绿色背景
#define BG_YELLOW  43  // 黄色背景
#define BG_BLUE    44  // 蓝色背景
#define BG_MAGENTA 45  // 洋红色背景
#define BG_CYAN    46  // 青色背景
#define BG_WHITE   47  // 白色背景

/* ========== 控制台操作接口函数 ========== */

//初始化控制台系统
void console_init(void);

//向控制台输出单个字符
void console_putc(char c);

//向控制台输出字符串
void console_puts(const char *s);

//清屏操作
void console_clear(void);

//设置文本和背景颜色
void console_set_color(uint8_t fg_color, uint8_t bg_color);

#endif