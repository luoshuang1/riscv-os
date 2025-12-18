#ifndef __KALLOC_H__
#define __KALLOC_H__
#include "common.h"
#include "riscv.h"
void   kalloc_init(void);
void*  kalloc(void);
void   kfree(void* p);
#endif
