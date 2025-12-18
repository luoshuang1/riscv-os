/*
延时函数实现文件，实现基于CPU空循环的简单延时功能
*/

#include <stdint.h>

/*
 * 系统延时函数，使系统延时指定的毫秒数
 * 参数：ms - 延时毫秒数
*/
void sleep_ms(uint32_t ms) {
    // 计算需要执行的空循环次数
    // 500000是一个经验值，用于将毫秒转换为循环次数
    volatile uint32_t loop_count = ms * 500000;
    
    // 执行空循环进行延时
    while (loop_count--) {
        // 空循环体，volatile关键字防止编译器优化
    }
}