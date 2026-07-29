section .text
global main

main:
    ; mov r64, imm64
    mov rax, 0x1122334455667788
    mov r8,  0x8877665544332211
    mov r15, 0x1234

    ; mov r64, r64
    mov rax, rbx
    mov rcx, rdx
    mov r8, r9
    mov r15, r10
    mov r10, r15

    ; xor r64, r64
    xor rax, rax
    xor r8, r9
    xor r15, r15

    ; push/pop
    push rax
    pop rax

    push r8
    pop r8

    ; single byte instructions
    nop
    syscall

    ; relative instructions
    call function
    jmp after_function

function:
    ret

after_function:
    je equal_label
    jne not_equal_label

equal_label:
    ret

not_equal_label:
    ret

loop:
    jne loop

main_end:
    ret
