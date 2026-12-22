#!/usr/bin/env python3
"""Converte .po (ordem ProDOS) em .dsk (ordem DOS 3.3). Uso: po_para_dsk_v1.01.py ORIGEM.po DESTINO.dsk"""
import sys
po=open(sys.argv[1],'rb').read(); o=bytearray(len(po)); M=[(0,14),(13,12),(11,10),(9,8),(7,6),(5,4),(3,2),(1,15)]
assert len(po)==143360
for b in range(280):
    for h in range(2):
        a=(b//8)*4096+M[b%8][h]*256; o[a:a+256]=po[b*512+h*256:b*512+h*256+256]
open(sys.argv[2],'wb').write(o)
