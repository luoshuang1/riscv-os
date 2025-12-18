#ifndef __TEST_INTERRUPT_H__
#define __TEST_INTERRUPT_H__

// 异常测试结果结构
typedef struct {
    int exception_occurred;
    uint64 scause;
    uint64 sepc;
    uint64 stval;
    char* exception_name;
} exception_test_result_t;

// 初始化测试模块
void test_interrupt_init(void);

// 获取中断计数
int test_get_interrupt_count(void);

// 增加中断计数（由中断处理函数调用）
void test_increment_interrupt_count(void);

// 重置中断计数
void test_reset_interrupt_count(void);

// 设置/获取测试激活状态
void test_set_active(int active);
int test_is_active(void);

// 异常测试相关
void test_set_exception_test_mode(int enabled);
int test_is_exception_test_mode(void);
void test_set_exception_result(exception_test_result_t* result);
int test_get_exception_result(exception_test_result_t* result);

// 测试函数
void test_timer_interrupt(void);
void test_exception_handling(void);
void test_interrupt_overhead(void);
void test_debug_interrupt_registers(void);

// 检查是否请求退出
int test_is_exit_requested(void);

// 运行所有测试
// 返回: 0=正常完成, 1=用户请求退出
int test_run_all(void);

#endif

