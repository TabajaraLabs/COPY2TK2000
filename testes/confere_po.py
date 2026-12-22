"""Lista e confere uma imagem ProDOS: arvore, CRC dos arquivos, mapa de blocos (perdidos, duplicados, livres em uso), contagens."""
import sys,zlib,struct
v=open(sys.argv[1],'rb').read(); B=lambda n:v[n*512:n*512+512]; mapa=v[0x427]|v[0x428]<<8; tot=v[0x429]|v[0x42A]<<8
uso={0:'boot',1:'boot'}; prob=[]
def usa(b,q):
    if b>=tot: prob.append('bloco %d fora: %s'%(b,q)); return
    if b in uso: prob.append('bloco %d em dois: %s e %s'%(b,uso[b],q))
    uso[b]=q
for i in range((tot+4095)//4096): usa(mapa+i,'mapa')
def d(bl,cam):
    n=bl; prim=1; c=0; cont=None
    while n:
        usa(n,cam+'/'); x=B(n)
        for i in range(13):
            e=x[4+i*39:43+i*39]
            if prim: cont=e[33]|e[34]<<8; prim=0; continue
            st=e[0]>>4
            if not st: continue
            c+=1; nome=cam+'/'+e[1:1+(e[0]&15)].decode('latin1'); k=e[17]|e[18]<<8; eof=e[21]|e[22]<<8|e[23]<<16; nb=e[19]|e[20]<<8; a=len(uso)
            if st==13:
                h=B(k); pai=(h[0x27]|h[0x28]<<8,h[0x29])
                if pai!=(n,i+1): prob.append('%s: aponta para %s, esta em %s'%(nome,pai,(n,i+1)))
                print('%-40s DIR %3d blocos'%(nome,nb)); d(k,nome); continue
            usa(k,nome); L=[k]
            if st==2: x2=B(k); L=[x2[j]|x2[j+256]<<8 for j in range(256)]; [usa(b,nome) for b in L if b]
            if st==3:
                L=[]; m=B(k)
                for j in range(128):
                    b=m[j]|m[j+256]<<8
                    if b: usa(b,nome); x2=B(b); s=[x2[z]|x2[z+256]<<8 for z in range(256)]; [usa(z,nome) for z in s if z]; L+=s
                    else: L+=[0]*256
            f=b''.join(B(b) if b else bytes(512) for b in L[:(eof+511)//512])[:eof]
            if len(uso)-a!=nb: prob.append('%s: %d blocos na entrada, %d usados'%(nome,nb,len(uso)-a))
            print('%-40s %02X %7d bytes %4d bl crc %08X aux %04X acesso %02X mod %04X:%04X'%(nome,e[16],eof,nb,zlib.crc32(f),e[31]|e[32]<<8,e[30],e[33]|e[34]<<8,e[35]|e[36]<<8))
        n=x[2]|x[3]<<8
    if c!=cont: prob.append('%s: contagem %s, achei %d'%(cam,cont,c))
d(2,'/'+v[0x405:0x405+(v[0x404]&15)].decode())
liv=[b for b in range(tot) if v[mapa*512+(b>>3)]&(0x80>>(b&7))]
for b in liv:
    if b in uso: prob.append('bloco %d livre no mapa mas usado por %s'%(b,uso[b]))
per=[b for b in range(tot) if b not in uso and b not in set(liv)]
if per: prob.append('perdidos: %s'%per[:10])
print('livres',len(liv),'de',tot,'|', 'PROBLEMAS: '+'; '.join(prob[:8]) if prob else 'DISCO CONSISTENTE')
