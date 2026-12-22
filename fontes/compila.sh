#!/bin/bash
# COPY2TK2000: compila com o cc65 (https://cc65.github.io). Uso: compila.sh SAIDA.SYS
[ -f "$HOME/mnt/Ferramentas/env.sh" ] && . "$HOME/mnt/Ferramentas/env.sh"
B=$HOME/work/c2; mkdir -p $B; S=$(realpath -m "$1"); cd "$(dirname "$0")"
cc65 -t none -Ors -Cl -o $B/c2o.s c2.c && python3 comprime_v1.01.py $B/c2o.s $B/c2.s $B/par.s && ca65 $B/par.s -o $B/par.o && ca65 $B/c2.s -o $B/c2.o && ca65 -t none -l $B/tk.lst tk.s -o $B/tk.o && ld65 -C c2.cfg -m $B/c2.map -Ln $B/c2.lbl -o "$S" $B/tk.o $B/c2.o $B/par.o none.lib && ls -l "$S" | awk '{print $5,"bytes"}' && awk '/^DATA  /{printf "programa ate $%s (limite $AC3F)\n",$3;exit}' $B/c2.map
