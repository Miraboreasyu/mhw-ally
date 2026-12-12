EXTERN ReadDeathFadeCompletion:PROC
EXTERN ResolvePlayerDofOutput:PROC
EXTERN ResolvePlayerDofResetOutput:PROC
EXTERN ResolvePlayerEventRenderOutput:PROC
EXTERN DrawPlayerFilterUnit:PROC
EXTERN ResolveActorProjection:PROC
EXTERN ResolvePlayerSourceLatch:PROC
EXTERN ResolveGm063Intro:PROC
EXTERN AccessGatherField:PROC
EXTERN StoreBatteryAim:PROC
EXTERN StoreActorSound:PROC
EXTERN OpenActorGuiTransition:PROC
EXTERN ShowWideRangeItemPrompt:PROC
EXTERN ShowWideRangeItemResult:PROC
EXTERN RecordWideRangeItemStat:PROC
PUBLIC CompareDeathFadeCompletion
PUBLIC LoadPlayerDofOutput
PUBLIC LoadPlayerDofResetStart
PUBLIC LoadPlayerDofResetOutput
PUBLIC LoadPlayerEventRenderOutput
PUBLIC DispatchFilterDraw
PUBLIC LoadActorProjectionRax
PUBLIC LoadActorProjectionRcx
PUBLIC LoadActorProjectionRdx
PUBLIC DispatchPlayerSourceLatch
PUBLIC CompareGm063Intro
PUBLIC WriteGm063Intro
PUBLIC StoreBatteryYaw
PUBLIC StoreBatteryPitch
PUBLIC StoreSoundOperand
PUBLIC GatherRequestRbx
PUBLIC GatherFlagsRsi
PUBLIC GatherFlagsReadEcx
PUBLIC GatherFlagsReadEax
PUBLIC GatherStoreEcxRbx
PUBLIC GatherStoreEcxRsi
PUBLIC GatherStoreR13Rsi
PUBLIC GatherStoreEaxRsi
PUBLIC DispatchActorGuiTransition
PUBLIC DispatchWideRangeItemPrompt
PUBLIC DispatchWideRangeItemResult
PUBLIC DispatchWideRangeItemStat

.code

; RDI is the native queue base plus the current record stride.
DispatchActorGuiTransition PROC
    lea r8, [rdi+08F68h]
    jmp OpenActorGuiTransition
DispatchActorGuiTransition ENDP

; RSI is the recipient in the wide-range native player loop.
DispatchWideRangeItemPrompt PROC
    mov r8, rsi
    jmp ShowWideRangeItemPrompt
DispatchWideRangeItemPrompt ENDP

DispatchWideRangeItemResult PROC
    mov r9, rsi
    jmp ShowWideRangeItemResult
DispatchWideRangeItemResult ENDP

DispatchWideRangeItemStat PROC
    mov r8, rsi
    jmp RecordWideRangeItemStat
DispatchWideRangeItemStat ENDP

; cActDie phase 1 has the sFade base in RAX and the phase number in ECX.
; The native branch uses ZF and then returns the phase number from CL.
CompareDeathFadeCompletion PROC FRAME
    sub rsp, 28h
    .allocstack 28h
    .endprolog
    mov [rsp+20h], rcx
    mov rcx, rax
    call ReadDeathFadeCompletion
    mov rcx, [rsp+20h]
    add rsp, 28h
    cmp al, 0
    ret
CompareDeathFadeCompletion ENDP

; The four DOF loads are between scalar stores and frame-independent reloads.
; XMM0..3 hold the native results. The reset loads precede immediate stores.
LoadPlayerDofOutput PROC FRAME
    sub rsp, 68h
    .allocstack 68h
    .endprolog
    movaps [rsp+20h], xmm0
    movaps [rsp+30h], xmm1
    movaps [rsp+40h], xmm2
    movaps [rsp+50h], xmm3
    call ResolvePlayerDofOutput
    movaps xmm0, [rsp+20h]
    movaps xmm1, [rsp+30h]
    movaps xmm2, [rsp+40h]
    movaps xmm3, [rsp+50h]
    add rsp, 68h
    ret
LoadPlayerDofOutput ENDP

LoadPlayerDofResetStart PROC FRAME
    sub rsp, 28h
    .allocstack 28h
    .endprolog
    mov ecx, 1
    call ResolvePlayerDofResetOutput
    add rsp, 28h
    ret
LoadPlayerDofResetStart ENDP

LoadPlayerDofResetOutput PROC FRAME
    sub rsp, 28h
    .allocstack 28h
    .endprolog
    xor ecx, ecx
    call ResolvePlayerDofResetOutput
    add rsp, 28h
    ret
LoadPlayerDofResetOutput ENDP

; The original load changes RCX. RAX is the current player and XMM0
; contains a player coordinate at the first load.
LoadPlayerEventRenderOutput PROC FRAME
    sub rsp, 38h
    .allocstack 38h
    .endprolog
    movaps [rsp+20h], xmm0
    mov [rsp+30h], rax
    call ResolvePlayerEventRenderOutput
    mov rcx, rax
    mov rax, [rsp+30h]
    movaps xmm0, [rsp+20h]
    add rsp, 38h
    ret
LoadPlayerEventRenderOutput ENDP

DispatchFilterDraw PROC
    mov rcx, r8
    mov r8, [rax+60h]
    jmp DrawPlayerFilterUnit
DispatchFilterDraw ENDP

; Redirect an operand load while retaining the call site's flags and registers.
ActorProjection MACRO name, destination
name PROC FRAME
    pushfq
    .allocstack 8
    sub rsp, 0C0h
    .allocstack 0C0h
    .endprolog
    mov [rsp+20h], rax
    mov [rsp+28h], rcx
    mov [rsp+30h], rdx
    mov [rsp+38h], r8
    mov [rsp+40h], r9
    mov [rsp+48h], r10
    mov [rsp+50h], r11
    movaps [rsp+60h], xmm0
    movaps [rsp+70h], xmm1
    movaps [rsp+80h], xmm2
    movaps [rsp+90h], xmm3
    movaps [rsp+0A0h], xmm4
    movaps [rsp+0B0h], xmm5
    mov rcx, [rsp+0C8h]
    call ResolveActorProjection
    IFIDNI <destination>, <rcx>
        mov rcx, rax
        mov rax, [rsp+20h]
    ELSE
        mov rcx, [rsp+28h]
    ENDIF
    IFIDNI <destination>, <rdx>
        mov rdx, rax
        mov rax, [rsp+20h]
    ELSE
        mov rdx, [rsp+30h]
    ENDIF
    mov r8, [rsp+38h]
    mov r9, [rsp+40h]
    mov r10, [rsp+48h]
    mov r11, [rsp+50h]
    movaps xmm0, [rsp+60h]
    movaps xmm1, [rsp+70h]
    movaps xmm2, [rsp+80h]
    movaps xmm3, [rsp+90h]
    movaps xmm4, [rsp+0A0h]
    movaps xmm5, [rsp+0B0h]
    lea rsp, [rsp+0C0h]
    popfq
    ret
name ENDP
ENDM

ActorProjection LoadActorProjectionRax, rax
ActorProjection LoadActorProjectionRcx, rcx
ActorProjection LoadActorProjectionRdx, rdx

; uPlayer::onMessage retains its message in R14 at the controller lookup.
DispatchPlayerSourceLatch PROC
    mov rdx, r14
    jmp ResolvePlayerSourceLatch
DispatchPlayerSourceLatch ENDP

; RBX holds the gimmick at all three intro flag accesses.
Gm063Intro MACRO name, reading
name PROC FRAME
    pushfq
    .allocstack 8
    sub rsp, 0C0h
    .allocstack 0C0h
    .endprolog
    mov [rsp+20h], rax
    mov [rsp+28h], rcx
    mov [rsp+30h], rdx
    mov [rsp+38h], r8
    mov [rsp+40h], r9
    mov [rsp+48h], r10
    mov [rsp+50h], r11
    movaps [rsp+60h], xmm0
    movaps [rsp+70h], xmm1
    movaps [rsp+80h], xmm2
    movaps [rsp+90h], xmm3
    movaps [rsp+0A0h], xmm4
    movaps [rsp+0B0h], xmm5
    mov rcx, rbx
    mov rdx, [rsp+0C8h]
    call ResolveGm063Intro
    mov [rsp+58h], al
    mov rax, [rsp+20h]
    mov rcx, [rsp+28h]
    mov rdx, [rsp+30h]
    mov r8, [rsp+38h]
    mov r9, [rsp+40h]
    mov r10, [rsp+48h]
    mov r11, [rsp+50h]
    movaps xmm0, [rsp+60h]
    movaps xmm1, [rsp+70h]
    movaps xmm2, [rsp+80h]
    movaps xmm3, [rsp+90h]
    movaps xmm4, [rsp+0A0h]
    movaps xmm5, [rsp+0B0h]
    IF reading
        cmp byte ptr [rsp+58h], al
        lea rsp, [rsp+0C8h]
    ELSE
        lea rsp, [rsp+0C0h]
        popfq
    ENDIF
    ret
name ENDP
ENDM

Gm063Intro CompareGm063Intro, 1
Gm063Intro WriteGm063Intro, 0

; Gathering field accesses retain all live volatile registers. Reads publish
; EAX or ECX. Stores continue with the incoming flags and registers.
GatherField MACRO name, base, value, output
name PROC FRAME
    pushfq
    .allocstack 8
    sub rsp, 0C0h
    .allocstack 0C0h
    .endprolog
    mov [rsp+20h], rax
    mov [rsp+28h], rcx
    mov [rsp+30h], rdx
    mov [rsp+38h], r8
    mov [rsp+40h], r9
    mov [rsp+48h], r10
    mov [rsp+50h], r11
    movaps [rsp+60h], xmm0
    movaps [rsp+70h], xmm1
    movaps [rsp+80h], xmm2
    movaps [rsp+90h], xmm3
    movaps [rsp+0A0h], xmm4
    movaps [rsp+0B0h], xmm5
    mov r8d, value
    mov rcx, base
    mov rdx, [rsp+0C8h]
    call AccessGatherField
    IFIDNI <output>, <ecx>
        mov ecx, eax
        mov rax, [rsp+20h]
    ELSE
        mov rcx, [rsp+28h]
    ENDIF
    IFIDNI <output>, <none>
        mov rax, [rsp+20h]
    ENDIF
    mov rdx, [rsp+30h]
    mov r8, [rsp+38h]
    mov r9, [rsp+40h]
    mov r10, [rsp+48h]
    mov r11, [rsp+50h]
    movaps xmm0, [rsp+60h]
    movaps xmm1, [rsp+70h]
    movaps xmm2, [rsp+80h]
    movaps xmm3, [rsp+90h]
    movaps xmm4, [rsp+0A0h]
    movaps xmm5, [rsp+0B0h]
    lea rsp, [rsp+0C0h]
    popfq
    ret
name ENDP
ENDM

GatherField GatherRequestRbx, rbx, ecx, none
GatherField GatherFlagsRsi, rsi, ecx, none
GatherField GatherFlagsReadEcx, rcx, eax, ecx
GatherField GatherFlagsReadEax, rsi, eax, eax
GatherField GatherStoreEcxRbx, rbx, ecx, none
GatherField GatherStoreEcxRsi, rsi, ecx, none
GatherField GatherStoreR13Rsi, rsi, r13d, none
GatherField GatherStoreEaxRsi, rsi, eax, none

BatteryAim MACRO name, source, offset
name PROC FRAME
    pushfq
    .allocstack 8
    sub rsp, 0C0h
    .allocstack 0C0h
    .endprolog
    mov [rsp+20h], rax
    mov [rsp+28h], rcx
    mov [rsp+30h], rdx
    mov [rsp+38h], r8
    mov [rsp+40h], r9
    mov [rsp+48h], r10
    mov [rsp+50h], r11
    movaps [rsp+60h], xmm0
    movaps [rsp+70h], xmm1
    movaps [rsp+80h], xmm2
    movaps [rsp+90h], xmm3
    movaps [rsp+0A0h], xmm4
    movaps [rsp+0B0h], xmm5
    mov rcx, rax
    movaps xmm1, source
    mov r8d, offset
    call StoreBatteryAim
    mov rax, [rsp+20h]
    mov rcx, [rsp+28h]
    mov rdx, [rsp+30h]
    mov r8, [rsp+38h]
    mov r9, [rsp+40h]
    mov r10, [rsp+48h]
    mov r11, [rsp+50h]
    movaps xmm0, [rsp+60h]
    movaps xmm1, [rsp+70h]
    movaps xmm2, [rsp+80h]
    movaps xmm3, [rsp+90h]
    movaps xmm4, [rsp+0A0h]
    movaps xmm5, [rsp+0B0h]
    lea rsp, [rsp+0C0h]
    popfq
    ret
name ENDP
ENDM

BatteryAim StoreBatteryYaw, xmm0, 64h
BatteryAim StoreBatteryPitch, xmm1, 68h

; This call replaces the first instruction of a leaf. Its original caller
; and the injected call have already aligned the stack for the next call.
StoreSoundOperand PROC FRAME
    sub rsp, 20h
    .allocstack 20h
    .endprolog
    call StoreActorSound
    add rsp, 20h
    ret
StoreSoundOperand ENDP

END
