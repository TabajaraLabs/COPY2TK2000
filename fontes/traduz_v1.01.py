#!/usr/bin/env python3
"""Troca os textos do programa (portugues) pelos da tabela (ingles), sem mexer no codigo. Serve para C e para ca65.
Uso: traduz_v1.01.py ORIGEM TABELA DESTINO
Tabela: uma linha por texto, "portugues<TAB>ingles"; so "texto" = fica igual; # = comentario. Para se faltar algum texto."""
import re, sys
org, tab, dst = sys.argv[1:4]; T = {}
for l in open(tab, encoding='utf-8'):
    l = l.rstrip('\n')
    if l and l[0] != '#': a = l.split('\t'); T[a[0]] = a[1] if len(a) > 1 else a[0]
usados = set(); faltam = []
def troca(s):
    if not re.search('[A-Za-z]', re.sub(r'\\x..', '', s)): return s
    if s not in T: faltam.append(s); return s
    usados.add(s); return T[s]
f = open(org, encoding='utf-8').read()
if org.endswith('.s'):
    f = re.sub(r'(?m)^(s_\w+:\s*\.byte ")([^"]*)(")', lambda m: m[1] + troca(m[2]) + m[3], f)
else:
    pula = r'/\*.*?\*/|//[^\n]*|#include[^\n]*|\'(?:\\.|[^\'\\])+\''
    f = re.sub(r'(?s)(' + pula + r')|"((?:\\.|[^"\\])*)"', lambda m: m[0] if m[1] else '"' + troca(m[2]) + '"', f)
if faltam: raise SystemExit('sem traducao: ' + repr(sorted(set(faltam))))
sobra = set(T) - usados
if sobra: print('na tabela, mas nao no programa:', sorted(sobra))
open(dst, 'w', encoding='utf-8').write(f); print(len(usados), 'textos')
