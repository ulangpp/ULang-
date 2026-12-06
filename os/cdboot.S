/* El Torito BIOS Stage-1/2 CD-ROM Bootloader for ULang++ OS (Multi-MB Unreal Mode Loader).
 * Loaded by BIOS at 0x07C0:0000 (0x7C00) in 16-bit Real Mode with DL = drive.
 * Reads kernel_flat in 32 KiB chunks into 0x1000:0000, copies each chunk via Unreal Mode
 * directly to 0x100000 (running kernel) and 0x3800000 (56 MiB pristine copy for installer),
 * then enters 32-bit Protected Mode and jumps to trampoline at 0x100120.
 */
.code16
.global _start

_start:
    jmp start_real
    nop

/* Patchable metadata header at offset 0x03 (patched by mkiso.py) */
boot_drive:     .byte 0
kernel_lba:     .long 25          /* Starting 2048-byte CD LBA */
kernel_sectors: .long 32          /* Number of 2048-byte sectors */
kernel_bytes:   .long 65536       /* Exact payload byte length */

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

    /* Enable A20 via Fast A20 gate (port 0x92) */
    inb $0x92, %al
    orb $0x02, %al
    andb $0xFE, %al
    outb %al, $0x92

    /* Initialize destination offset = 0 */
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

    /* Read up to 16 CD sectors (32 KiB) into 0x1000:0000 */
    mov $16, %ecx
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

    /* Enter Unreal Mode to give DS/ES 4 GiB flat limits */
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

    /* Byte count = ecx * 2048 -> dwords = ecx * 512 */
    push %ebx
    push %ecx
    mov %ecx, %eax
    shl $9, %eax            /* eax = dwords in chunk */
    mov dest_off, %edx

    /* Copy chunk to 0x100000 + dest_off */
    mov $0x10000, %esi
    mov $0x100000, %edi
    add %edx, %edi
    mov %eax, %ecx
    addr32 rep movsl

    /* Copy pristine chunk to 0x3800000 + dest_off */
    mov $0x10000, %esi
    mov $0x3800000, %edi
    add %edx, %edi
    mov %eax, %ecx
    addr32 rep movsl

    shl $2, %eax            /* bytes copied */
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
    sti
    call vbe_probe_and_init
    cli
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

    /* Copy embedded hdboot.bin (512B at 0x7C00+1024 = 0x8000) to 0x5200 */
    mov $0x8000, %esi
    mov $0x5200, %edi
    mov $512, %ecx
    cld
    rep movsb

    /* Write boot info block at 0x5000 for disk installer */
    movl $0x554C4E47, 0x5000    /* magic "ULNG" */
    movl $1, 0x5004             /* media = 1 (CD-ROM) */
    mov kernel_bytes, %eax
    mov %eax, 0x5008
    movl $0x3800000, 0x500C     /* pristine kernel payload (56 MiB) */
    movl $0x5200, 0x5010        /* hdboot MBR template */

    /* Enter ULang++ Multiboot 32->64-bit long-mode trampoline at 0x100120 */
    mov $0x100120, %eax
    jmp *%eax

.org 510
    .word 0xAA55

/* Second 512-byte Real Mode block at 0x7E00..0x7FFF (loaded by El Torito boot_load_size=4) */
.code16
vbe_probe_and_init:
    xor %ax, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    xor %eax, %eax
    mov $0x5018, %di
    mov $10, %cx
    rep stosl

    /* 1. Query Monitor EDID via VBE/DDC INT 0x10 AX=0x4F15 BL=0x01 -> 0x5400 */
    mov $0x4F15, %ax
    mov $1, %bx
    xor %cx, %cx
    xor %dx, %dx
    mov $0x5400, %di
    int $0x10
    cmp $0x004F, %ax
    jne .no_edid
    cmpl $0xFFFFFF00, 0x5400
    jne .no_edid
    cmpl $0x00FFFFFF, 0x5404
    jne .no_edid
    cmpw $0, 0x5436
    je .no_edid
    movb 0x543A, %al
    shr $4, %al
    movb %al, %ah
    movb 0x5438, %al
    movw %ax, 0x5024          /* edid_w */
    movb 0x543D, %al
    shr $4, %al
    movb %al, %ah
    movb 0x543B, %al
    movw %ax, 0x5026          /* edid_h */
    movl $1, 0x5020           /* edid_ok = 1 */
.no_edid:

    /* 2. Query VBE 2.0/3.0 Controller Info INT 0x10 AX=0x4F00 -> 0x5500 */
    movl $0x32454256, 0x5500  /* "VBE2" */
    mov $0x4F00, %ax
    mov $0x5500, %di
    int $0x10
    cmp $0x004F, %ax
    jne .vbe_done
    cmpl $0x41534556, 0x5500  /* "VESA" */
    jne .vbe_done
    movl $0x33454256, 0x5018  /* "VBE3" */
    movw 0x5504, %ax
    movw %ax, 0x501C          /* VbeVersion */
    movw 0x5512, %ax
    movw %ax, 0x501E          /* TotalMemory (64KiB blocks) */

    /* 3. Enumerate 32bpp LFB modes via AX=0x4F01 -> 0x5800 (max 48 modes x 16B) */
    movw 0x550E, %si
    movw 0x5510, %ax
    mov %ax, %fs
    xor %ebx, %ebx
    mov $0x5800, %bp
.mode_loop:
    movw %fs:(%si), %cx
    cmp $0xFFFF, %cx
    je .modes_done
    add $2, %si
    cmp $48, %bx
    jae .modes_done

    push %si
    push %bx
    push %bp
    push %cx
    mov $0x4F01, %ax
    mov $0x5700, %di
    int $0x10
    pop %cx
    pop %bp
    pop %bx
    pop %si
    cmp $0x004F, %ax
    jne .mode_loop

    movw 0x5700, %ax
    and $0x0091, %ax
    cmp $0x0091, %ax          /* Supported + Color Graphics + LFB */
    jne .mode_loop
    cmpb $6, 0x571B           /* MemoryModel == Direct Color */
    jne .mode_loop
    cmpb $32, 0x5719          /* 32bpp */
    jne .mode_loop
    cmpl $0, 0x5728           /* PhysBasePtr != 0 */
    je .mode_loop

    movw %cx, 0(%bp)
    movw 0x5712, %ax
    movw %ax, 2(%bp)          /* w */
    movw 0x5714, %ax
    movw %ax, 4(%bp)          /* h */
    movw $32, 6(%bp)          /* bpp */
    movw 0x5710, %ax
    movw %ax, 8(%bp)          /* pitch */
    movw $0, 10(%bp)
    movl 0x5728, %eax
    movl %eax, 12(%bp)        /* PhysBasePtr */
    add $16, %bp
    inc %bx
    jmp .mode_loop

.modes_done:
    movl %ebx, 0x5038         /* vbe_mode_count */
    test %ebx, %ebx
    jz .vbe_done

    /* 4. Pick best LFB mode: exact EDID match, else fallback <=1280x800 or 1024x768 */
    xor %edi, %edi            /* best record ptr */
    mov $0x5800, %bp
    mov %ebx, %ecx
.pick_loop:
    cmpl $1, 0x5020
    jne .pick_fallback
    movw 2(%bp), %ax
    cmpw 0x5024, %ax
    jne .pick_next
    movw 4(%bp), %ax
    cmpw 0x5026, %ax
    jne .pick_next
    mov %bp, %di
    jmp .pick_found
.pick_fallback:
    movw 2(%bp), %ax
    cmp $1024, %ax
    jb .pick_next
    cmp $1920, %ax
    ja .pick_next
    test %di, %di
    jz .pick_take
    cmpw $1280, %ax
    je .pick_take
    jmp .pick_next
.pick_take:
    mov %bp, %di
.pick_next:
    add $16, %bp
    dec %cx
    jnz .pick_loop
    test %di, %di
    jnz .pick_found
    mov $0x5800, %di

.pick_found:
    movw 0(%di), %bx
    or $0x4000, %bx           /* LFB bit 14 */
    mov $0x4F02, %ax
    int $0x10
    cmp $0x004F, %ax
    jne .vbe_done

    movw 0(%di), %ax
    movw %ax, 0x5028
    movw 2(%di), %ax
    movw %ax, 0x502A
    movw 4(%di), %ax
    movw %ax, 0x502C
    movw 6(%di), %ax
    movw %ax, 0x502E
    movzwl 8(%di), %eax
    movl %eax, 0x5030         /* active_pitch */
    movl 12(%di), %eax
    movl %eax, 0x5034         /* active_lfb */

.vbe_done:
    xor %ax, %ax
    mov %ax, %fs
    ret
