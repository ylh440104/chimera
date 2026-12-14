.text
.align 2
#if defined(__ANDROID__) && defined(__aarch64__)
.globl chm_darwin_setjmp
.hidden chm_darwin_setjmp
.type chm_darwin_setjmp, %function
chm_darwin_setjmp:
    hint #34
    mov w1, #1
    b .Lsave_guest_state
.size chm_darwin_setjmp, .-chm_darwin_setjmp

.globl chm_darwin_fast_setjmp
.hidden chm_darwin_fast_setjmp
.type chm_darwin_fast_setjmp, %function
chm_darwin_fast_setjmp:
    hint #34
    mov w1, wzr
.Lsave_guest_state:
    stp x19, x20, [x0]
    stp x21, x22, [x0, #16]
    stp x23, x24, [x0, #32]
    stp x25, x26, [x0, #48]
    stp x27, x28, [x0, #64]
    stp x29, x30, [x0, #80]
    mov x9, sp
    str x9, [x0, #96]
    stp d8, d9, [x0, #104]
    stp d10, d11, [x0, #120]
    stp d12, d13, [x0, #136]
    stp d14, d15, [x0, #152]
    str w1, [x0, #176]
    cbz w1, .Lguest_saved
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    bl chm_darwin_save_mask
    ldp x29, x30, [sp], #16
.Lguest_saved:
    mov w0, wzr
    ret
.size chm_darwin_fast_setjmp, .-chm_darwin_fast_setjmp

.globl chm_darwin_longjmp
.hidden chm_darwin_longjmp
.type chm_darwin_longjmp, %function
chm_darwin_longjmp:
    hint #34
    ldr w9, [x0, #176]
    cbz w9, .Lrestore_guest_state
    stp x0, x1, [sp, #-16]!
    bl chm_darwin_restore_mask
    ldp x0, x1, [sp], #16
.Lrestore_guest_state:
    ldp x19, x20, [x0]
    ldp x21, x22, [x0, #16]
    ldp x23, x24, [x0, #32]
    ldp x25, x26, [x0, #48]
    ldp x27, x28, [x0, #64]
    ldp x29, x30, [x0, #80]
    ldr x9, [x0, #96]
    ldp d8, d9, [x0, #104]
    ldp d10, d11, [x0, #120]
    ldp d12, d13, [x0, #136]
    ldp d14, d15, [x0, #152]
    cmp w1, #0
    csinc w0, w1, wzr, ne
    mov sp, x9
    ret
.size chm_darwin_longjmp, .-chm_darwin_longjmp
#endif
.text
.align 2
.globl chm_objc_msgSend_trampoline
.globl chm_objc_msgSendSuper2_trampoline

.macro SAVE_ALL
    stp x29, x30, [sp, #-256]!
    mov x29, sp
    stp x0, x1, [sp, #16]
    stp x2, x3, [sp, #32]
    stp x4, x5, [sp, #48]
    stp x6, x7, [sp, #64]
    str x8, [sp, #80]
    stp q0, q1, [sp, #96]
    stp q2, q3, [sp, #128]
    stp q4, q5, [sp, #160]
    stp q6, q7, [sp, #192]
.endm

.macro RESTORE_ALL
    ldp q6, q7, [sp, #192]
    ldp q4, q5, [sp, #160]
    ldp q2, q3, [sp, #128]
    ldp q0, q1, [sp, #96]
    ldr x8, [sp, #80]
    ldp x6, x7, [sp, #64]
    ldp x4, x5, [sp, #48]
    ldp x2, x3, [sp, #32]
    ldp x0, x1, [sp, #16]
.endm

chm_objc_msgSend_trampoline:
    cbz x0, .Lnil
    SAVE_ALL
    bl chm_objc_resolve_imp
    mov x16, x0
    RESTORE_ALL
    b .Ldispatch

chm_objc_msgSendSuper2_trampoline:
    cbz x0, .Lnil
    ldr x9, [x0]
    cbz x9, .Lnil
    SAVE_ALL
    bl chm_objc_resolve_super2_imp
    mov x16, x0
    RESTORE_ALL
    ldr x0, [x0]
.Ldispatch:
    ldp x29, x30, [sp], #256
    cbz x16, .Lnil
    br x16

.Lnil:
    mov x0, xzr
    mov x1, xzr
    movi v0.16b, #0
    movi v1.16b, #0
    movi v2.16b, #0
    movi v3.16b, #0
    ret

.macro DARWIN_ENTRY name, next_arg, body
    .globl \name
    .hidden \name
    .type \name, %function
\name:
    mov \next_arg, sp
    b \body
    .size \name, .-\name
.endm

DARWIN_ENTRY chm_predicate_entry, x3, chm_predicate_list
DARWIN_ENTRY chm_ns_format_entry, x3, chm_ns_format_list
DARWIN_ENTRY chm_ns_append_format_entry, x3, chm_ns_append_format_list
DARWIN_ENTRY chm_ns_set_entry, x3, chm_ns_set_list
DARWIN_ENTRY chm_printf_entry, x1, chm_printf_list
DARWIN_ENTRY chm_fprintf_entry, x2, chm_fprintf_list
DARWIN_ENTRY chm_open_entry, x2, chm_open_list
DARWIN_ENTRY chm_sscanf_entry, x2, chm_sscanf_list
DARWIN_ENTRY chm_sprintf_chk_entry, x4, chm_sprintf_chk_list
DARWIN_ENTRY chm_snprintf_entry, x3, chm_snprintf_list

.globl chm_cg_image_create_entry
.hidden chm_cg_image_create_entry
.type chm_cg_image_create_entry, %function
chm_cg_image_create_entry:
    mov x9, sp
    sub sp, sp, #32
    stp x29, x30, [sp, #16]
    add x29, sp, #16
    str x9, [sp]
    bl chm_cg_image_create_stack
    ldp x29, x30, [sp, #16]
    add sp, sp, #32
    ret
.size chm_cg_image_create_entry, .-chm_cg_image_create_entry

.section .note.GNU-stack,"",%progbits