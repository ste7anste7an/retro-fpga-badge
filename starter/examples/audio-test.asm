; Continuous ~662 Hz Model I cassette-bit tone, load address/entry 5200h.
; Upload audio-test.cmd in the web UI and select Instant load. Reset stops it.
; Each half-cycle is 1340 Z80 T states at 1.77408 MHz.
        org 05200h
        di                      ; F3
        ld c,0                  ; 0E 00
again:  ld a,c                  ; 79
        xor 1                   ; EE 01
        ld c,a                  ; 4F
        out (0ffh),a            ; D3 FF; motor bit stays off
        ld b,100                ; 06 64
delay:  djnz delay              ; 10 FE
        jr again                ; 18 F4
