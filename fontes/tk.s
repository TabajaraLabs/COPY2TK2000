; COPY2TK2000 - partida e acesso a ROM do TK2000 e ao ProDOS
        .setcpu "6502"
        .export __STARTUP__: absolute = 1
        .export _home, _poe, _tecla0, _bipe, _mli, _sai, _conta
        .export _pbyte, _para, _tira, _pflag, _perro
        .import _main, zerobss, popa, __MAIN_START__, __MAIN_LAST__
        .include "zeropage.inc"
INV = $32
        .segment "STUB"
        jmp ini
        .byte $EE, $EE, 0
ini:    cld
pag  = (__MAIN_LAST__ - __MAIN_START__ + 255) / 256
        lda #$80                ; copia de tras para frente: $2080.. -> $4000..
        sta ptr1
        lda #0
        sta ptr2
        lda #>($2000 + (pag-1)*256)
        sta ptr1+1
        lda #>($4000 + (pag-1)*256)
        sta ptr2+1
        ldx #<pag
        ldy #0
c1:     dey
        lda (ptr1),y
        sta (ptr2),y
        cpy #0
        bne c1
        dec ptr1+1
        dec ptr2+1
        dex
        bne c1
        jmp parte
        .segment "STARTUP"
parte:  ldx #$FF
        txs
        lda $C054               ; pagina 1 de video
        lda #0
        sta $A078               ; marcas da pagina 2 do TKProDOS
        jsr $FE84
        jsr $FB3B
        jsr $FE93
        jsr $FE89
        lda #0
        sta INV
        sta ult
        ldx #$17                ; mapa de memoria do ProDOS: so o sistema protegido
m1:     sta $BF58,x
        dex
        bpl m1
        lda #$CF
        sta $BF58
        inc $BF6F
        jsr zerobss
        lda #<$9FC0             ; pilha do C: $9DC0-$9FBF
        sta c_sp
        lda #>$9FC0
        sta c_sp+1
        jsr _main
_sai:   lda #0
        sta INV
        jsr $FC58
        jsr $BF00
        .byte $65
        .word pquit
        brk
pquit:  .byte 4, 0
        .word 0
        .byte 0
        .word 0
; Tela: a ROM do TK2000 leva 1 segundo no HOME ($FC58) e 1231 ciclos por letra. Aqui desenhamos direto na pagina 1 ($2000) com a fonte da ROM.
_home:  lda #0
        sta INV
        sta $24
        sta $25
        tax
h1:     .repeat 32, i
        sta $2000 + i*256,x
        .endrepeat
        inx
        beq h2
        jmp h1
h2:     rts
; void poe(char c): um caractere em (CH,CV); minuscula vira maiuscula, controle vira ponto
_poe:   and #$7F
        cmp #$20
        bcs :+
        lda #'.'
:       bit _pflag              ; $80 = a saida vai para a impressora
        bmi _pbyte
        cmp #$60
        bcc :+
        and #$5F
:       ldy $24
        cpy #40
        bcs p9
        and #$3F                ; fonte: $F200 + codigo * 8 (@ A B ... e depois espaco ! ")
        sta ptr3
        lda #0
        asl ptr3
        asl ptr3
        rol a
        asl ptr3
        rol a
        adc #$F2
        sta ptr3+1
        ldx $25
        tya
        clc
        adc linl,x
        sta ptr4
        lda linh,x
        sta ptr4+1
        ldy #0
        ldx #0
p1:     lda (ptr3),y
        eor INV
        sta (ptr4,x)
        lda ptr4+1
        adc #4                  ; C = 0 desde o ADC acima
        sta ptr4+1
        iny
        cpy #8
        bcc p1
        inc $24
p9:     rts
linl:   .repeat 24, i
        .byte <((i & 7) * $80 + (i / 8) * $28)
        .endrepeat
linh:   .repeat 24, i
        .byte >($2000 + (i & 7) * $80 + (i / 8) * $28)
        .endrepeat
_bipe:  jmp $FBDD
; Impressora paralela do TK2000: dado em $C000, strobe em $C058 (ativo) / $C059, ocupada = bit 6 de $C010.
; A ROM do TK2000 nao tem essa rotina; o protocolo e o da ROM do MPF-II ($C270-$C28C), que tem o mesmo hardware.
; void pbyte(char c): manda 8 bits. Se ja houve erro, nao faz nada. perro: 1 = nao responde (uns 15 s), 2 = parada pela tecla
_pbyte: ldx _perro
        bne p8
        sta pdado
        lda #14
        sta pvez
        ldx #0
        ldy #0
pb1:    sta $C059
        bit $C010               ; V = bit 6
        bvc pb2
        iny
        bne pb1
        inx
        bne pb1
        jsr _para               ; a cada segundo de espera olha se o usuario desistiu
        lda _perro
        bne p8
        ldx #0
        ldy #0
        dec pvez
        bne pb1
        lda #1
        sta _perro
p8:     rts
pb2:    lda pdado
        sta $C000
        sta $C058
        ldx #4
pb3:    dex
        bne pb3
        sta $C059
        rts
; void para(void): seta para a esquerda presa = parar
_para:  lda _perro
        bne p8
        jsr $F043
        bcc p8
        cmp #$88
        bne p8
        lda #2
        sta _perro
        rts
; void tira(u8 linha): 280 colunas de 8 pontos da linha de texto (modo grafico Epson: ponto de cima = bit 7)
_tira:  tax
        lda linl,x
        sta tl
        lda linh,x
        sta th
        lda #0
        sta tx
t1:     lda tl
        sta ptr1
        lda th
        sta ptr1+1
        ldy tx
        ldx #0
t2:     lda (ptr1),y
        sta oito,x
        clc
        lda ptr1+1
        adc #4
        sta ptr1+1
        inx
        cpx #8
        bcc t2
        lda #7
        sta tb
t3:     ldx #0
t4:     lsr oito,x
        rol a
        inx
        cpx #8
        bcc t4
        jsr _pbyte
        dec tb
        bne t3
        inc tx
        lda tx
        cmp #40
        bcc t1
        rts
; unsigned conta(void): quantos bits 1 (blocos livres) ha nos 512 bytes de $1000
_conta: lda #0
        sta ptr1
        sta ptr1+1
        tay
n1:     lda $1000,y
        jsr soma
        lda $1100,y
        jsr soma
        iny
        bne n1
        lda ptr1
        ldx ptr1+1
        rts
soma:   beq s9
        cmp #$FF
        beq s8
        pha
        lsr a
        lsr a
        lsr a
        lsr a
        tax
        lda bits,x
        sta tmp1
        pla
        and #$0F
        tax
        lda bits,x
        clc
        adc tmp1
        bne s7
s8:     lda #8
        clc
s7:     adc ptr1
        sta ptr1
        bcc s9
        inc ptr1+1
s9:     rts
bits:   .byte 0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4
; unsigned char tecla(void): espera soltar a anterior (as setas para cima e para baixo repetem)
_tecla0:ldx #0
k1:     jsr $F043
        bcc k2
        lda ult
        and #$FE
        cmp #$F0
        bne k1
        inx
        bne k1
        beq k3
k2:     jsr $F01B
k3:     jsr $FD0C
        sta ult
        ldx #0
        rts
; unsigned char mli(unsigned char comando, void *parametros): devolve o codigo de erro
_mli:   sta mp
        stx mp+1
        jsr popa
        sta mc
        jsr $BF00
mc:     .byte 0
mp:     .word 0
        ldx #0
        bcs :+
        txa
:       rts
        .segment "BSS"
ult:    .res 1
_pflag: .res 1
_perro: .res 1
pdado:  .res 1
pvez:   .res 1
tl:     .res 1
th:     .res 1
tx:     .res 1
tb:     .res 1
oito:   .res 8
