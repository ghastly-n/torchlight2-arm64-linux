.text
/* save everything a TLV access may not change */
.globl tl_tlv_thunk
tl_tlv_thunk:
 stp x29,x30,[sp,#-16]!
 mov x29,sp
 sub sp,sp,#656
 stp x1,x2,[sp]
 stp x3,x4,[sp,#16]
 stp x5,x6,[sp,#32]
 stp x7,x8,[sp,#48]
 stp x9,x10,[sp,#64]
 stp x11,x12,[sp,#80]
 stp x13,x14,[sp,#96]
 stp x15,x16,[sp,#112]
 str x17,[sp,#128]
 stp q0,q1,[sp,#144]
 stp q2,q3,[sp,#176]
 stp q4,q5,[sp,#208]
 stp q6,q7,[sp,#240]
 stp q16,q17,[sp,#272]
 stp q18,q19,[sp,#304]
 stp q20,q21,[sp,#336]
 stp q22,q23,[sp,#368]
 stp q24,q25,[sp,#400]
 stp q26,q27,[sp,#432]
 stp q28,q29,[sp,#464]
 stp q30,q31,[sp,#496]
 bl tl_tlv_get
 ldp q0,q1,[sp,#144]
 ldp q2,q3,[sp,#176]
 ldp q4,q5,[sp,#208]
 ldp q6,q7,[sp,#240]
 ldp q16,q17,[sp,#272]
 ldp q18,q19,[sp,#304]
 ldp q20,q21,[sp,#336]
 ldp q22,q23,[sp,#368]
 ldp q24,q25,[sp,#400]
 ldp q26,q27,[sp,#432]
 ldp q28,q29,[sp,#464]
 ldp q30,q31,[sp,#496]
 ldp x1,x2,[sp]
 ldp x3,x4,[sp,#16]
 ldp x5,x6,[sp,#32]
 ldp x7,x8,[sp,#48]
 ldp x9,x10,[sp,#64]
 ldp x11,x12,[sp,#80]
 ldp x13,x14,[sp,#96]
 ldp x15,x16,[sp,#112]
 ldr x17,[sp,#128]
 mov sp,x29
 ldp x29,x30,[sp],#16
 ret
.globl tl_missing_entry
tl_missing_entry:
 stp x29,x30,[sp,#-16]!
 mov x29,sp
 mov x0,x16
 ldr x1,[x29,#8]
 bl tl_missing_call
 movi v0.2d,#0
 movi v1.2d,#0
 movi v2.2d,#0
 movi v3.2d,#0
 mov x0,#0
 mov x1,#0
 ldp x29,x30,[sp],#16
 ret
/* Apple passes variable arguments on the stack: hand their address over as one more argument */
.macro VA name,reg
.globl v_\name
v_\name:
 mov \reg,sp
 b i_\name
.endm
VA printf x1
VA fprintf x2
VA sprintf x2
VA snprintf x3
VA sprintf_chk x4
VA sscanf x2
VA fscanf x2
VA fwprintf x2
VA swprintf x3
VA snprintf_l x4
VA asprintf_l x3
VA open x2
VA openat x3
VA fcntl x2
VA ioctl x2
VA curl_easy_setopt x2
VA curl_easy_getinfo x2
VA NSLog x1
VA SDL_Log x1
VA SDL_LogError x2
VA SDL_SetError x1
VA SDL_snprintf x3
VA SDL_sscanf x2
/* setjmp/longjmp with Apple's 192-byte buffer: x19-x30, sp, d8-d15 */
.globl d_setjmp
d_setjmp:
 stp x19,x20,[x0]
 stp x21,x22,[x0,#16]
 stp x23,x24,[x0,#32]
 stp x25,x26,[x0,#48]
 stp x27,x28,[x0,#64]
 stp x29,x30,[x0,#80]
 mov x2,sp
 str x2,[x0,#96]
 stp d8,d9,[x0,#112]
 stp d10,d11,[x0,#128]
 stp d12,d13,[x0,#144]
 stp d14,d15,[x0,#160]
 mov w0,#0
 ret
.globl d_longjmp
d_longjmp:
 ldp x19,x20,[x0]
 ldp x21,x22,[x0,#16]
 ldp x23,x24,[x0,#32]
 ldp x25,x26,[x0,#48]
 ldp x27,x28,[x0,#64]
 ldp x29,x30,[x0,#80]
 ldr x2,[x0,#96]
 mov sp,x2
 ldp d8,d9,[x0,#112]
 ldp d10,d11,[x0,#128]
 ldp d12,d13,[x0,#144]
 ldp d14,d15,[x0,#160]
 cmp w1,#0
 csinc w0,w1,wzr,ne
 ret
/* checks the stack is mapped, changes nothing: the kernel grows it for us */
.globl d_chkstk
d_chkstk:
 ret
/* objc_msgSend: integer result in x0, floating result in d0; x8 is kept for struct results */
.globl d_msgSend
d_msgSend:
 stp x29,x30,[sp,#-48]!
 mov x29,sp
 str xzr,[sp,#16]
 stp x2,x3,[sp,#32]
 add x6,sp,#16
 add x7,sp,#48
 bl tl_msg
 ldr d0,[sp,#16]
 movi v1.2d,#0
 movi v2.2d,#0
 movi v3.2d,#0
 ldp x29,x30,[sp],#48
 ret
.section .note.GNU-stack,"",%progbits
