OUTPUT_ARCH("riscv")
ENTRY(_entry)           /* Entry point: _entry */

/* Memory layout for Lab 1 */
SECTIONS {
    . = 0x80200000;         /* Program load address */
    
    .text : {
        *(.text .text.*)        /* Code section */
    }
    PROVIDE(etext = .);
    
    .rodata : {
        *(.rodata .rodata.*)         /* Read-only data section */
    }
    
    .data : {
        *(.data .data.*)      /* Initialized data section */
    }
    
    .bss : {
        __bss_start = .;           /* Uninitialized data section */
        *(.bss .bss.*)
        __bss_end = .;
    }
    
    .stack : {
        . = ALIGN(4096);              /* Stack section */
        _stack_start = .;
        . += 16K;        /* 16KB stack space */
        _stack_end = .;
    }
    
    _end = .;
}