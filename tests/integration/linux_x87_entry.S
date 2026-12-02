.code32
.section .text
.global _start,RunFlow,ResumeFlow
_start:
 mov (%esp),%eax
 lea 4(%esp),%edx
 push %edx
 push %eax
 call Main
 mov %eax,%ebx
 mov $1,%eax
 int $0x80
RunFlow:
 push %ebp
 push %ebx
 push %esi
 push %edi
 mov 20(%esp),%eax
 mov 24(%esp),%edx
 mov %esp,0xC00000
 mov $0xC01000,%esp
 mov $0xC02000,%esi
 mov %esi,%edi
 fninit
 cmp $2,%edx
 jne 1f
 add $0xB4,%edi
 flds 0xC00004
1:
 call *%eax
 # Fixture exits explicitly branch to ResumeFlow.
 ud2
ResumeFlow:
 mov 0xC00000,%esp
 pop %edi
 pop %esi
 pop %ebx
 pop %ebp
 ret
.section .note.GNU-stack,"",@progbits
