section .text
global main
extern printf

main:
  mov rax, 0
  mov rdi, 1
  mov rcx, rcx
  xor rdx, rdx
  call printf
  ret

loop:
  jne loop
