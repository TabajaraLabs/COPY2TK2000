; COPY2TK2000 - partida e acesso a ROM do TK2000 e ao ProDOS
        .setcpu "6502"
        .export __STARTUP__: absolute = 1
        .export _home, _poe, _tecla0, _bipe, _mli, _sai, _conta, _txt, _campo, _num, _hex
        .export _trilha, _motor, _passo
        .export _pbyte, _para, _tira, _pflag, _perro
        .import _main, zerobss, popa, popax, pare, pard, __MAIN_START__, __MAIN_LAST__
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
        lda #$FF
        sta lim
        lda #<$2000             ; pilha do C: $1E80-$1FFF
        sta c_sp
        lda #>$2000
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
        bpl pz
        jmp _pbyte
pz:     cmp #$60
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
; void txt(char *s): texto comprimido (byte com bit 7 = par, ver comprime_v1.01.py)
_txt:   sta ptr1
        stx ptr1+1
tx0:    ldy #0
        lda (ptr1),y
        cmp #1                  ; 1, coluna+1, linha+1: posiciona antes
        bne tx1
        iny
        lda (ptr1),y
        sta $24
        dec $24
        iny
        lda (ptr1),y
        sta $25
        dec $25
        iny
tx1:    lda (ptr1),y
        beq tx9
        sty tmp4
        jsr ex
        ldy tmp4
        iny
        bne tx1
tx9:    rts
ex:     bpl ex1
        tax
        pha
        lda pare-128,x
        jsr ex
        pla
        tax
        lda pard-128,x
        jmp ex
ex1:    ldx $24
        cpx lim
        bcs tx9
        jmp _poe
; void campo(char *s, u8 n): texto em n colunas exatas (corta ou completa com espacos)
_campo: clc
        adc $24
        sta lim
        jsr popax
        sta ptr1
        stx ptr1+1
        jsr tx0
cp1:    lda $24
        cmp lim
        bcs cp2
        lda #' '
        jsr _poe
        jmp cp1
cp2:    lda #$FF
        sta lim
        rts
; void hex(u8 v)
_hex:   pha
        lsr a
        lsr a
        lsr a
        lsr a
        jsr hx
        pla
        and #15
hx:     cmp #10
        bcc :+
        adc #6
:       adc #'0'
        jmp _poe
; void num(u16 v, u8 larg): decimal, alinhado a direita em larg colunas (ate 6)
_num:   sta nl
        jsr popax
        sta nv
        stx nv+1
        lda #0
        sta nz
        ldy #4
        lda nl
        cmp #6
        bcc nu1
        sty ni
        lda #' '
        jsr _poe
        ldy ni
nu1:    sty ni
        ldx #'0'
nu2:    lda nv
        cmp dezl,y
        lda nv+1
        sbc dezh,y
        bcc nu3
        sta nv+1
        lda nv
        sbc dezl,y              ; C = 1; o byte alto ja descontou o emprestimo
        sta nv
        inx
        bne nu2
nu3:    txa
        cmp #'0'
        bne nu4
        cpy #0
        beq nu4
        bit nz
        bmi nu5
        cpy nl                  ; zero a esquerda: espaco, se couber na largura
        bcs nu6
        lda #' '
        bne nu5
nu4:    ldx #$80
        stx nz
nu5:    jsr _poe
nu6:    ldy ni
        dey
        bpl nu1
        rts
dezl:   .byte <1, <10, <100, <1000, <10000
dezh:   .byte >1, >10, >100, >1000, >10000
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
; Disk II do TK2000 ($C090). Formatador proprio, 16 setores por trilha.
; void motor(u8 n): 0 = desliga; 1 ou 2 = liga o drive
_motor: tax
        beq mt0
        bit $C099
        cpx #2
        beq mt2
        bit $C09A
        jmp mt3
mt2:    bit $C09B
mt3:    ldx #6                  ; ~1 s para pegar velocidade
mt4:    lda #$FF
        jsr $FCA8
        dex
        bne mt4
        rts
mt0:    bit $C098
        rts
; void passo(u8 fase): liga a fase 0-3, espera ~20 ms e desliga
_passo: asl a
        tax
        lda $C091,x
        lda #$58
        jsr $FCA8
        lda $C090,x
        rts
; u8 trilha(u8 t): grava a trilha t vazia (volume 254). Devolve 0 ou $2B (protegido)
; Cada nibble sai a cada 32 ciclos; sincronismo a cada 40 (menos na emenda). n12 gasta 20 ciclos com o JSR; cada degrau acima, mais 2.
_trilha:
        tay
        lsr a
        ora #$AA
        sta ta
        tya
        ora #$AA
        sta tbb
        tya
        eor #254
        sta tmp1
        ldx #15
f0:     txa                     ; numero do setor e soma, no codigo 4-e-4
        lsr a
        ora #$AA
        sta sa,x
        txa
        ora #$AA
        sta sb,x
        txa
        eor tmp1
        pha
        lsr a
        ora #$AA
        sta ca,x
        pla
        ora #$AA
        sta cb,x
        dex
        bpl f0
        bit $C09D
        lda $C09E
        bpl f1
        bit $C09C
        lda #$2B
        ldx #0
        rts
f1:     php
        sei
        ldx #0
        ldy #200                ; o comeco e longo: a emenda da volta cai aqui
        lda #$FF
        sta $C09F
        cmp $C09C
g1:     pha
        pla
g1b:    jsr n4
        dey
        bne g1
        nop
        nop
        lda #$D5
        jsr n2
        lda #$AA
        jsr n2
        lda #$96
        jsr n2
        lda #$FF                ; volume 254 = $FF $FE
        jsr n2
        lda #$FE
        jsr n2
        lda ta
        jsr n4
        lda tbb
        jsr n4
        lda sa,x
        jsr n4
        lda sb,x
        jsr n4
        lda ca,x
        jsr n4
        lda cb,x
        jsr n4
        lda #$DE
        jsr n2
        lda #$AA
        jsr n2
        lda #$EB
        jsr n2
        lda #$FF
        ldy #5
        bne g2b
g2:     pha
        pla
g2b:    jsr n4
        dey
        bne g2
        nop
        nop
        lda #$D5
        jsr n2
        lda #$AA
        jsr n2
        lda #$AD
        jsr n2
        lda #$96                ; 342 nibbles zero + a soma = 343 vezes $96: 1 + 85 + 1 + 256
        jsr n2
        ldy #85
        bit $00
d1:     pha
        pla
        jsr n12
        dey
        bne d1
        jsr n4
        bit $00
        nop
d2:     pha
        pla
        jsr n12
        dey
        bne d2
        lda #$DE
        jsr n6
        lda #$AA
        jsr n2
        lda #$EB
        jsr n2
        lda #$FF
        ldy #14
        inx
        cpx #16
        beq f9
        jmp g1b
f9:     jsr n12
        jsr n2
        bit $C09E
        bit $C09C
        plp
        lda #0
        tax
        rts
n2:     nop
n4:     nop
n6:     nop
        nop
        nop
n12:    sta $C09D
        cmp $C09C
        rts
        .assert >g1 = >(g1b+6), lderror, "g1 cruza pagina"
        .assert >g2 = >(g2b+6), lderror, "g2 cruza pagina"
        .assert >d1 = >(d1+8), lderror, "d1 cruza pagina"
        .assert >d2 = >(d2+8), lderror, "d2 cruza pagina"
        .assert >sa = >(cb+15), lderror, "tabelas cruzam pagina"
        .segment "BSS"
sa:     .res 16
sb:     .res 16
ca:     .res 16
cb:     .res 16
ta:     .res 1
tbb:    .res 1
ult:    .res 1
lim:    .res 1
nl:     .res 1
nv:     .res 2
nz:     .res 1
ni:     .res 1
_pflag: .res 1
_perro: .res 1
pdado:  .res 1
pvez:   .res 1
tl:     .res 1
th:     .res 1
tx:     .res 1
tb:     .res 1
oito:   .res 8
