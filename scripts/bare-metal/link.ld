ENTRY(_start)

PHDRS
{
    text PT_LOAD FLAGS(5);
    data PT_LOAD FLAGS(6);
}

SECTIONS
{
    . = 0x40080000;

    .text : {
        *(.text.boot)
        *(.text*)
    } :text

    .rodata : {
        *(.rodata*)
    } :text

    . = ALIGN(4096);

    .data : {
        *(.data*)
    } :data

    .bss : {
        . = ALIGN(16);
        bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(16);
        bss_end = .;
    } :data

    /DISCARD/ : {
        *(.eh_frame*)
        *(.note*)
    }

    . = ALIGN(16);
    . = . + 0x10000;
    stack_top = .;
}
