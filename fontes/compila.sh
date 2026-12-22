#!/bin/bash
# COPY2TK2000: compila com o cc65 (https://cc65.github.io). Uso: compila.sh SAIDA.SYS
[ -f "$HOME/mnt/Ferramentas/env.sh" ] && . "$HOME/mnt/Ferramentas/env.sh"
B=$HOME/work/c2; mkdir -p $B; S=$(realpath -m "$1"); cd "$(dirname "$0")"
cc65 -t none -Oirs -Cl -o $B/c2.s c2.c && ca65 $B/c2.s -o $B/c2.o && ca65 -t none tk.s -o $B/tk.o && ld65 -C c2.cfg -m $B/c2.map -Ln $B/c2.lbl -o "$S" $B/tk.o $B/c2.o none.lib && ls -l "$S" | awk '{print $5,"bytes"}' && grep "^BSS\|^RODATA\|^CODE" $B/c2.map | head -3
