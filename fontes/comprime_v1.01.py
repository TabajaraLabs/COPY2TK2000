#!/usr/bin/env python3
"""Comprime os textos do programa: le o .s gerado pelo cc65, troca pares de letras frequentes por um byte $80-$FF e grava as tabelas.
Uso: comprime_v1.01.py ENTRADA.s SAIDA.s TABELA.s    Quem desfaz e _txt/_campo, em tk.s. A 1a letra nunca e comprimida, nem a posicao (1, coluna+1, linha+1) no comeco."""
import re,sys
from collections import Counter
L=open(sys.argv[1]).read().split('\n'); S={}; alias={}; out=[]; i=0; onde={}
while i<len(L):
    m=re.match(r'^(S[0-9A-F]{4}):$',L[i]); a=re.match(r'^(S[0-9A-F]{4})\t:=\t(S[0-9A-F]{4})\+(\d+)$',L[i])
    if a: alias[a[1]]=(a[2],int(a[3])); i+=1; continue
    if m:
        b=[]; i+=1
        while L[i].startswith('\t.byte'): b+=[int(x[1:],16) for x in L[i].split('\t')[2].split(',')]; i+=1
        S[m[1]]=b; onde[m[1]]=len(out); out.append(None); continue
    out.append(L[i]); i+=1
def acha(n):
    k=0
    while n in alias: n,d=alias[n]; k+=d
    return S[n][k:]
T={n:acha(n) for n in list(S)+list(alias)}; antes=sum(map(len,S.values()))
nomes={}
for n,b in T.items(): nomes.setdefault(bytes(b),[]).append(n)
# textos que o programa usa como dados (memcpy, strcpy) ficam como estao
fora=[b for b in nomes if b in(b'0123456789ABCDEF\0',b'.SYSTEM\0',b'DISCO.NOVO\0',b'S0,D1  ?\0')]; W={b:list(b[:-1]) for b in nomes if b not in fora}; par=[]
assert all(c<128 for w in W.values() for c in w)
while len(par)<128:
    c=Counter()
    for w in W.values():
        j=3 if w[:1]==[1] else 1
        while j<len(w)-1:
            c[(w[j],w[j+1])]+=1; j+=2 if j+2<len(w) and w[j]==w[j+1]==w[j+2] else 1
    if not c: break
    p,q=c.most_common(1)[0]
    if q<4: break
    t=128+len(par); par.append(p)
    for w in W.values():
        j=3 if w[:1]==[1] else 1
        while j<len(w)-1:
            if (w[j],w[j+1])==p: w[j:j+2]=[t]
            j+=1
R=['\t.segment\t"RODATA"']
for b,ns in nomes.items(): R+=[n+':' for n in ns]+['\t.byte\t'+','.join('$%02X'%x for x in (list(b) if b in fora else W[b]+[0]))]
open(sys.argv[2],'w').write('\n'.join(x for x in out if x is not None)+'\n'+'\n'.join(R)+'\n')
f=lambda k:','.join('$%02X'%p[k] for p in par) or '0'
open(sys.argv[3],'w').write('\t.export pare, pard\n\t.segment "RODATA"\npare:\t.byte %s\npard:\t.byte %s\n'%(f(0),f(1)))
print('textos: %d -> %d bytes (com %d de tabela)'%(antes,sum(len(w)+1 for w in W.values())+sum(map(len,fora))+2*len(par),2*len(par)))
