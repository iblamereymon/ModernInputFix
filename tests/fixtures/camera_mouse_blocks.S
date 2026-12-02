# Independently assembled x86 interoperability fixtures. These fragments encode
# the observed local mouse arithmetic, not complete game functions or game code.
# Fixed addresses are facts for GTA SA 1.0 US. This data is NEVER executed.
.intel_syntax noprefix
.code32
.section .rodata
.macro result
 fxch st(1)
 .byte 0x8b,0xce # MSVC encoding: mov ecx,esi
 fadd DWORD PTR [esi+0xbc]
 fstp DWORD PTR [esi+0xbc]
 fadd DWORD PTR [esi+0xac]
 fstp DWORD PTR [esi+0xac]
.endm
.macro scoped34 mx,my,sy,sf,dest
 fld DWORD PTR [esp+\mx]
 fmul DWORD PTR ds:0x859024
 fld DWORD PTR [esp+\my]
 fmul DWORD PTR ds:0x858b90
 fstp DWORD PTR [esp+\sy]
 fld DWORD PTR [esi+0xb4]
 fmul DWORD PTR ds:0x85a5c4
 fst DWORD PTR [esp+\sf]
 fmul DWORD PTR ds:0xb6ec1c
 fmulp st(1),st(0)
 fld DWORD PTR [esp+\sf]
 fmul DWORD PTR ds:0xb6ec18
 fmul DWORD PTR [esp+\sy]
 jmp \dest
.endm
first:
 .fill 0x50efd2-0x50eb70,1,0x90
firstjoin: result
 .org first+0x50f012-0x50eb70,0x90
 scoped34 0x18,0x1c,0x68,0x10,firstjoin
 .org first+4096,0x90
follow:
 .fill 0x50faf6-0x50f970,1,0x90
 fld DWORD PTR [esp+0x1c]
 fmul DWORD PTR ds:0x8631b0
 fld DWORD PTR [esp+0x20]
 fmul DWORD PTR ds:0x858b90
 fld DWORD PTR [edi+0xb4]
 fmul DWORD PTR ds:0x85a5c4
 fld DWORD PTR ds:0xb6ec1c
 fmul st(0),st(1)
 fmul st(0),st(3)
 fstp DWORD PTR [esp+0x14]
 fmul st(0),st(1)
 fmul DWORD PTR ds:0xb6ec18
 fstp DWORD PTR [esp+0x10]
 fstp st(0)
 jmp follow+0x50fbb2-0x50f970
 .org follow+4096,0x90
m16:
 .fill 0x510ba6-0x5105c0,1,0x90
 fld DWORD PTR [esp+0x2c]
 push ebp
 fmul DWORD PTR ds:0x859024
 fstp DWORD PTR [esp+0x64]
 fld DWORD PTR [esp+0x34]
 fmul DWORD PTR ds:0x858b3c
 fstp DWORD PTR [esp+0x24]
 .byte 0xe8
 .long 0x53fb70-(0x5105c0+(. - m16)+4)
 add esp,4
 cmp WORD PTR [eax+0x10e],bp
 jne m16disabled
 push ebp
 .byte 0xe8
 .long 0x53fb70-(0x5105c0+(. - m16)+4)
 mov cl,BYTE PTR [eax+0x117]
 add esp,4
 test cl,cl
 jne m16disabled
 fld DWORD PTR ds:0xb7cb5c
 fcomp DWORD PTR ds:0x858b50
 fnstsw ax
 test ah,0x41
 jp m16enabled
m16disabled:
 fld DWORD PTR ds:0x858b50
 mov DWORD PTR [esp+0x20],0
 jmp m16flow
m16enabled:
 fld DWORD PTR [esp+0x60]
m16flow:
 .org m16+0x510c0e-0x5105c0,0x90
 fld DWORD PTR [edi]
 fmul DWORD PTR ds:0x85a5c4
 fst DWORD PTR [esp+0x60]
 fmul DWORD PTR ds:0xb6ec1c
 fmulp st(1),st(0)
 fld DWORD PTR [esp+0x60]
 fmul DWORD PTR ds:0xb6ec18
 mov DWORD PTR [esi+0xb0],ebp
 mov DWORD PTR [esi+0xc0],ebp
 fmul DWORD PTR [esp+0x20]
 jmp m16join
 .org m16+0x510d62-0x5105c0,0x90
m16join: result
 .org m16+4096,0x90
rocket:
 .fill 0x511d94-0x511b50,1,0x90
rocketjoin: result
 .org rocket+0x511dd4-0x511b50,0x90
 scoped34 0x1c,0x20,0x10,0x14,rocketjoin
 .org rocket+4096,0x90
aim:
 .fill 0x52225d-0x521500,1,0x90
 fld DWORD PTR [esi+0xb4]
 fmul DWORD PTR ds:0x85a5c4
 mov edx,DWORD PTR ds:0xb73428
 mov ecx,DWORD PTR ds:0xb73424
 mov DWORD PTR [esp+0x34],edx
 fld DWORD PTR [esp+0x34]
 fmul DWORD PTR ds:0x858b90
 mov DWORD PTR [esp+0x30],ecx
 add esp,4
 fmul st(0),st(1)
 fmul DWORD PTR ds:0xb6ec18
 fld DWORD PTR [esp+0x2c]
 fmul DWORD PTR ds:0x8631b0
 fmul st(0),st(2)
 fmul DWORD PTR ds:0xb6ec1c
 mov DWORD PTR [esi+0xc0],ebx
 mov DWORD PTR [esi+0xb0],ebx
 fadd DWORD PTR [esi+0xbc]
 fstp DWORD PTR [esi+0xbc]
 fadd DWORD PTR [esi+0xac]
 fstp DWORD PTR [esi+0xac]
 fstp st(0)
 jmp aim+0x5225e3-0x521500
 .org aim+4096,0x90
.section .note.GNU-stack,"",@progbits
