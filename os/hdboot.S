/* MBR Hard Disk Bootloader for ULang++ OS (Multi-MB Unreal Mode Loader, <= 446 bytes).
 * Loaded by BIOS at 0x0000:0x7C00 with DL = drive (0x80).
 * Reads 512-byte sectors in 32 KiB chunks into 0x1000:0000, copies via Unreal Mode
 * directly to 0x100000 (and 0x3800000 pristine copy), enters 32-bit PM, jumps to 0x100120.
 */
.code16
.global _start

_start:
    jmp start_real
    nop

/* Patchable header at 0x03 (patched by installer.upp) */
boot_drive:     .byte 0x80
kernel_lba:     .long 1
kernel_sectors: .long 256
kernel_bytes:   .long 131072

start_real:
    cli
    cld
    xor %ax, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %ss
    mov $0x7C00, %sp
    ljmp $0x0000, $after_cs

after_cs:
    mov %dl, boot_drive

    /* Enable Fast A20 */
    inb $0x92, %al
    orb $0x02, %al
    andb $0xFE, %al
    outb %al, $0x92

    xorl %eax, %eax
    movl %eax, dest_off

    movl kernel_lba, %eax
    movl %eax, dap_lba_lo
    xorl %eax, %eax
    movl %eax, dap_lba_hi
    movw $0x1000, dap_seg
    movw $0x0000, dap_off

    movl kernel_sectors, %ebx

read_loop:
    test %ebx, %ebx
    jz read_done

    /* 64 sectors = 32 KiB per BIOS read */
    mov $64, %ecx
    cmp %ecx, %ebx
    jae chunk_ok
    mov %ebx, %ecx
chunk_ok:
    movw %cx, dap_cnt
    push %ebx
    push %ecx

    mov $dap, %si
    mov boot_drive, %dl
    mov $0x42, %ah
    sti
    int $0x13
    cli
    jc read_error

    /* Unreal Mode: give DS/ES 4 GiB limits */
    lgdt gdtr32
    mov %cr0, %eax
    or $0x01, %eax
    mov %eax, %cr0
    jmp pm_enter
pm_enter:
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %cr0, %eax
    and $0xFE, %al
    mov %eax, %cr0
    jmp unreal_ok
unreal_ok:
    xor %ax, %ax
    mov %ax, %ds
    mov %ax, %es

    pop %ecx
    pop %ebx

    /* dwords = ecx * 128 (512 / 4) */
    push %ebx
    push %ecx
    mov %ecx, %eax
    shl $7, %eax
    mov dest_off, %edx

    mov $0x10000, %esi
    mov $0x100000, %edi
    add %edx, %edi
    mov %eax, %ecx
    addr32 rep movsl

    mov $0x10000, %esi
    mov $0x3800000, %edi
    add %edx, %edi
    mov %eax, %ecx
    addr32 rep movsl

    shl $2, %eax
    add %eax, dest_off

    pop %ecx
    pop %ebx

    sub %ecx, %ebx
    add %ecx, dap_lba_lo
    jmp read_loop

read_error:
    hlt
    jmp read_error

read_done:
    lgdt gdtr32
    mov %cr0, %eax
    or $0x01, %eax
    mov %eax, %cr0
    ljmp $0x08, $pm32

dest_off:
    .long 0

.align 4
dap:
    .byte 16
    .byte 0
dap_cnt:
    .word 0
dap_off:
    .word 0
dap_seg:
    .word 0x1000
dap_lba_lo:
    .long 0
dap_lba_hi:
    .long 0

.align 8
gdt32:
    .quad 0x0000000000000000
    .quad 0x00CF9A000000FFFF
    .quad 0x00CF92000000FFFF
gdtr32:
    .word 23
    .long gdt32

.code32
pm32:
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    mov %ax, %ss
    mov $0x90000, %esp

    /* Write boot info block at 0x5000 */
    movl $0x554C4E47, 0x5000    /* magic "ULNG" */
    movl $2, 0x5004             /* media = 2 (HDD) */
    mov kernel_bytes, %eax
    mov %eax, 0x5008
    movl $0x3800000, 0x500C     /* pristine kernel copy */
    movl $0x7C00, 0x5010        /* hdboot MBR copy */
    movl $0, 0x5018             /* no BIOS VBE block from MBR */

    mov $0x100120, %eax
    jmp *%eax

.org 446
    .space 64, 0
.org 510
    .word 0xAA55
