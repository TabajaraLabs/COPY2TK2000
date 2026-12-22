#!/usr/bin/env python3
"""Poe um arquivo na raiz de uma imagem ProDOS .po (substitui se ja existir). Uso: poe_arquivo_v1.01.py ARQUIVO IMAGEM.po NOME TIPO_HEX [AUX_HEX]"""
import sys,struct,time
f=open(sys.argv[1],'rb').read(); v=bytearray(open(sys.argv[2],'rb').read()); nome=sys.argv[3].upper().encode(); tipo=int(sys.argv[4],16); aux=int(sys.argv[5],16) if len(sys.argv)>5 else 0
mapa=struct.unpack_from('<H',v,0x427)[0]*512; tot=struct.unpack_from('<H',v,0x429)[0]
livre=lambda b: v[mapa+(b>>3)]&(0x80>>(b&7))
def pega():
    b=next(b for b in range(tot) if livre(b)); v[mapa+(b>>3)]&=~(0x80>>(b&7))&255; v[b*512:b*512+512]=bytes(512); return b
def solta(b): v[mapa+(b>>3)]|=0x80>>(b&7)
n=2; vago=None
while n:
    for i in range(13):
        q=n*512+4+i*39; st=v[q]>>4
        if not v[q]&0xF0: vago=vago or q; continue
        if st<14 and bytes(v[q+1:q+1+(v[q]&15)])==nome:
            k=struct.unpack_from('<H',v,q+17)[0]
            if st==2: [solta(v[k*512+j]|v[k*512+256+j]<<8) for j in range(256) if v[k*512+j]|v[k*512+256+j]]
            assert st in(1,2); solta(k); v[q]=0; vago=q; v[0x425:0x427]=struct.pack('<H',struct.unpack_from('<H',v,0x425)[0]-1)
    n=struct.unpack_from('<H',v,n*512+2)[0]
assert vago and 0<len(f)<=131072
bl=[pega() for _ in range((len(f)+511)//512)]
for i,b in enumerate(bl): p=f[i*512:i*512+512]; v[b*512:b*512+len(p)]=p
k=bl[0]
if len(bl)>1:
    k=pega()
    for i,b in enumerate(bl): v[k*512+i]=b&255; v[k*512+256+i]=b>>8
t=time.localtime(); d=(t.tm_year%100)<<9|t.tm_mon<<5|t.tm_mday; h=t.tm_hour<<8|t.tm_min
v[vago:vago+39]=bytes([(1 if len(bl)==1 else 2)<<4|len(nome)])+nome.ljust(15,b'\0')+bytes([tipo])+struct.pack('<HH',k,len(bl)+(len(bl)>1))+len(f).to_bytes(3,'little')+struct.pack('<HHBBBHHHH',d,h,0,0,0xE3,aux,d,h,2)
v[0x425:0x427]=struct.pack('<H',struct.unpack_from('<H',v,0x425)[0]+1)
open(sys.argv[2],'wb').write(v); print('ok',nome.decode(),len(f),'bytes',len(bl)+(len(bl)>1),'blocos')
