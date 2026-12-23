#!/usr/bin/env python3
"""Poe em ingles as telas de abertura e do Bitsy Bye do TKProDOS dentro de uma imagem .po (cada texto troca por outro do mesmo tamanho).
Uso: abertura_en_v1.01.py IMAGEM.po"""
import sys
T = [('       PRODOS PARA TK2000 - V1.29', '       PRODOS FOR TK2000 - V1.29'), ('DEZ/2026 - TABAJARA LABS', 'DEC/2026 - TABAJARA LABS'),
     ('             CARREGANDO...', '             LOADING...'), ('        (IGNORE EVENTUAIS PONTOS', '        (IGNORE ANY STRAY DOTS'),
     ('           DE RUIDO NA TELA)', '           ON THE SCREEN)'), (' SETAS: ESCOLHER   RETURN: ABRIR', ' ARROWS: SELECT   RETURN: OPEN'),
     (' ESQUERDA: VOLTAR  DIREITA: OUTRO DISCO', ' LEFT: BACK  RIGHT: NEXT DISK'), ('CARREGANDO...', 'LOADING...'),
     ('NAO CONSEGUI ABRIR. ERRO $', 'COULD NOT OPEN IT. ERROR $'), ('ERRO NO DISCO'[::-1], 'DISK ERROR   '[::-1])]
v = open(sys.argv[1], 'rb').read(); n0 = len(v)
for a, b in T:
    b = b.ljust(len(a)); assert len(a) == len(b), a
    q = 0
    for alto in (0, 128):
        x, y = (bytes(ord(c) | alto for c in s) for s in (a, b)); q += v.count(x); v = v.replace(x, y)
    print(q, a.strip()); assert q, a
assert len(v) == n0; open(sys.argv[1], 'wb').write(v)
