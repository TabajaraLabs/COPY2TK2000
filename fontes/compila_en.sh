#!/bin/bash
# COPY2TK2000 em ingles: copia os fontes para uma pasta temporaria, troca os textos (c2_textos_en.txt) e compila. O fonte e um so.
# Uso: compila_en.sh SAIDA.SYS [ORIGEM.po DESTINO.po]    com os dois ultimos, monta tambem o disco em ingles (.po e .dsk)
set -e
S=$(realpath -m "$1"); O=${2:+$(realpath -m "$2")}; P=${3:+$(realpath -m "$3")}; A=$(cd "$(dirname "$0")" && pwd); T=$(mktemp -d)
cp "$A"/* "$T" 2>/dev/null || true; cd "$T"
python3 traduz_v1.01.py "$A/c2.c" c2_textos_en.txt c2.c
python3 - <<'PY'
def troca(f, a, b):                      # data no formato dos EUA (mes/dia/ano) e o nome sugerido ao formatar, que nao pode ser comprimido
    s = open(f).read(); assert s.count(a) == 1, (f, a); open(f, 'w').write(s.replace(a, b))
troca('c2.c', "dois(d & 31); poe('/'); dois(d >> 5 & 15);", "dois(d >> 5 & 15); poe('/'); dois(d & 31);")
troca('comprime_v1.01.py', r"b'DISCO.NOVO\0'", r"b'NEW.DISK\0'")
troca('monta_disco_v1.02.py', "'LEIA.ME','04'", "'READ.ME','04'")
PY
cp READ.ME_en.txt LEIA.ME.txt
bash compila.sh "$S"
if [ -n "$P" ]; then
  python3 monta_disco_v1.02.py "$O" "$S" "$P"
  python3 abertura_en_v1.01.py "$P"
  python3 po_para_dsk_v1.01.py "$P" "${P%.po}.dsk"
fi
rm -rf "$T"
