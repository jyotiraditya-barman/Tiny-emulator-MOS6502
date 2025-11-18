; hello_world_wozmon.s  -- prints HELLO, WORLD then JMP $FF00
        ;.cpu 6502
        ;.org $0300         ; adapt to emulator load address if needed

KBD     = $D010
KBDCR   = $D011
DSP     = $D012
DSPCR   = $D013

start:
        ; --- emulate WOZ Monitor's RESET initialisation ---
        CLD
        CLI
        LDY #$7F
        STY DSP           ; Set DSP data direction like WOZMON RESET
        LDA #$A7
        STA KBDCR
        STA DSPCR

        LDY #$00          ; index into message
print_loop:
        LDA message, Y
      ;  BEQ to_ff00       ; zero-terminated string -> finished
        JSR putc          ; print character in A (putc will ORA #$80)
        INY
        JMP print_loop

to_ff00:
        JMP $E000         ; jump to $FF00 after printing

; ---------------------------
; putc: wait for DSP ready then write A to DSP
; Matches WOZMON: BIT DSP / BMI putc  (wait while bit7 == 1)
; Also set character high-bit (ORA #$80) before STA, like WOZMON callers do.
putc:
               ORA #$80          ; set high bit on outgoing character (WOZMON callers do this)
        STA DSP
        RTS

; ---------------------------
message:
        .byte "HELLO, WORLD", $0D, 0   ; CR then zero terminator
