# COPY2TK2000 — file and disk manager for the TK2000

*[Português](README.md)*

A program for the **64 KB Microdigital TK2000** running [TKProdos](https://github.com/TabajaraLabs/TKPRODOS) (ProDOS 8 ported to the TK2000). Its functions follow those of Copy II Plus, but the **code is our own**, written for the TK2000.

**The program comes in two languages.** Files ending in `_en` are in English; the others are in Portuguese. The English files stay at **v1.04**; the Portuguese version is at v1.05, which fixes one thing: in v1.04, RETURN lets you change a byte while *viewing* a file in hexadecimal, and G saves it after you confirm. When viewing, just do not press those keys. The source here already has the fix.

> ## ⚠️ EXPERIMENTAL
> v1.04 has been tested **only in a simulator** (with the real TK2000 ROM). It still has to be tested on a real TK2000; printing has not been tested with a real printer, nor formatting with a real floppy drive. Use copies of your disks.

![Main menu](telas/1_menu_en.png)

## What it does

- **Files and folders:** catalog, view (text or hexadecimal), copy, delete, rename, lock and create folder.
- **Hex editor** for files and disk blocks.
- **Disk and directory:** sort, select the boot program, undelete a file, verify and format.
- **Printing** through the TK2000 parallel port: catalog, text, hexadecimal, blocks and a copy of the screen (CTRL-P).
- **On the menu:** date, time, memory and printer status.
- **Keys:** everything works with just the arrows and RETURN. Letters are only needed to type names.

## How to use it

Boot from `COPY2TK2000_v1.04_en.dsk` (DOS 3.3 order) or `COPY2TK2000_v1.04_en.po` (ProDOS order): they are the same disk. The program is already selected; press RETURN. The full manual is in [COPY2TK2000_manual_v1.04_en.md](COPY2TK2000_manual_v1.04_en.md) and in PDF.

To put it on another TKProdos disk, use the file `COPY2TK2000_v1.04_en.SYS` (type SYS, address `$2000`):

```bash
python3 fontes/poe_arquivo_v1.01.py COPY2TK2000_v1.04_en.SYS MYDISK.po COPY2TK2000 FF 2000
```

## Building

You need [cc65](https://cc65.github.io) and Python 3.

```bash
bash fontes/compila_en.sh COPY2TK2000_en.SYS COPY2TK2000_v1.05.po NEW_en.po   # program, source disk, new disk (.po and .dsk)
python3 testes/confere_po.py NEW_en.po                                        # checks the disk's tree and block map
```

| File | Contents |
|---|---|
| `fontes/c2.c` | The program (C, cc65), shared by both languages; comments in Portuguese |
| `fontes/tk.s` | Startup, screen, keyboard, printer and ProDOS calls (6502) |
| `fontes/c2.cfg` | Memory map |
| `fontes/c2_textos_en.txt` | The English texts, one per line (Portuguese, TAB, English) |
| `fontes/compila_en.sh`, `traduz_v1.01.py` | Put the English texts into a temporary copy of the source and build it |
| `fontes/abertura_en_v1.01.py` | Translates the TKProdos boot screen and Bitsy Bye on the disk |
| `fontes/comprime_v1.01.py` | Compresses the texts at build time (the program expands them on screen) |

## Next functions

Copying and comparing whole disks, a disk map, and exchanging files with TKDOS 3.3.

## License and credits

Code and documents: Tabajara Labs, **CC BY-NC 4.0** (see [LICENCA_en.md](LICENCA_en.md)). The disk images contain adapted versions of ProDOS 8 and BASIC.SYSTEM, which belong to their owners and are not covered by that license. Copy II Plus is by Central Point Software; none of its code was used here.
