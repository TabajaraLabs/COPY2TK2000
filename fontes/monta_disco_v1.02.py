#!/usr/bin/env python3
"""Monta o disco do COPY2TK2000 a partir de um TKProDOS .po: tira os utilitarios que nao rodam no TK2000 e poe o programa.
Uso: monta_disco_v1.02.py ORIGEM.po COPY2TK2000.SYS DESTINO.po [NOME_DO_DISCO]"""
import sys,struct,subprocess,os,tempfile
FICA={b'PRODOS',b'BASIC.SYSTEM',b'QUIT.SYSTEM'}
v=bytearray(open(sys.argv[1],'rb').read()); mapa=struct.unpack_from('<H',v,0x427)[0]*512
def solta(b): v[mapa+(b>>3)]|=0x80>>(b&7)
n=2; qt=0
while n:
    for i in range(13):
        q=n*512+4+i*39; st=v[q]>>4
        if not v[q]&0xF0 or st>13: continue
        if bytes(v[q+1:q+1+(v[q]&15)]) in FICA: qt+=1; continue
        k=v[q+17]|v[q+18]<<8; assert st in(1,2)
        if st==2: [solta(v[k*512+j]|v[k*512+256+j]<<8) for j in range(256) if v[k*512+j]|v[k*512+256+j]]
        solta(k); v[q:q+39]=bytes(39)
    n=v[n*512+2]|v[n*512+3]<<8
v[0x425:0x427]=struct.pack('<H',qt); nome=(sys.argv[4] if len(sys.argv)>4 else 'COPY2TK').encode()
v[0x404]=0xF0|len(nome); v[0x405:0x414]=nome.ljust(15,b'\0')
open(sys.argv[3],'wb').write(v)
subprocess.check_call([sys.executable,os.path.join(os.path.dirname(os.path.abspath(__file__)),'poe_arquivo_v1.01.py'),sys.argv[2],sys.argv[3],'COPY2TK2000','FF','2000'])
aqui=os.path.dirname(os.path.abspath(__file__)); t=tempfile.mkstemp(suffix='.txt')[1]
open(t,'wb').write(open(os.path.join(aqui,'LEIA.ME.txt'),'rb').read().replace(b'\n',b'\r'))
subprocess.check_call([sys.executable,os.path.join(aqui,'poe_arquivo_v1.01.py'),t,sys.argv[3],'LEIA.ME','04'])
