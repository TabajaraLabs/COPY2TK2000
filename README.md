# COPY2TK2000 — gerenciador de arquivos e discos do TK2000

*[English](README_en.md)*

Programa para o **Microdigital TK2000 de 64 KB** com o [TKProdos](https://github.com/TabajaraLabs/TKPRODOS) (o ProDOS 8 portado para o TK2000). As funções seguem as do Copy II Plus, mas o **código é próprio**, escrito para o TK2000 e todo em português. Há também uma versão em inglês, que ficou na v1.04: os arquivos com `_en` no nome.

> ## ⚠️ EXPERIMENTAL
> A v1.05 foi testada **somente em simulador** (com a ROM real do TK2000). Falta o teste no TK2000 real, e a impressão ainda não foi testada com impressora de verdade, nem a formatação com unidade de disquete de verdade. Use cópias dos seus discos.

![Menu principal](telas/1_menu.png)

## O que faz

- **Arquivos e pastas:** catálogo, ver (texto ou hexadecimal), copiar, apagar, renomear, travar e criar pasta.
- **Editor hexadecimal** de arquivos e de blocos do disco.
- **Disco e diretório:** ordenar, escolher o programa de boot, recuperar arquivo apagado, verificar e formatar.
- **Impressão** pela porta paralela do TK2000: catálogo, texto, hexadecimal, blocos e cópia da tela (CTRL-P).
- **No menu:** data, hora, memória e estado da impressora.
- **Teclas:** tudo funciona só com as setas e RETURN. Letras só para digitar nomes.

## Como usar

Dê boot com `COPY2TK2000_v1.05.dsk` (ordem DOS 3.3) ou `COPY2TK2000_v1.05.po` (ordem ProDOS): são o mesmo disco. O programa já aparece selecionado; aperte RETURN. O manual completo está em [COPY2TK2000_manual_v1.05.md](COPY2TK2000_manual_v1.05.md) e em PDF.

Para pôr em outro disco com TKProdos, use o arquivo `COPY2TK2000_v1.05.SYS` (tipo SYS, endereço `$2000`):

```bash
python3 fontes/poe_arquivo_v1.01.py COPY2TK2000_v1.05.SYS MEUDISCO.po COPY2TK2000 FF 2000
```

## Novidade da v1.05

Ver um arquivo em hexadecimal agora é só leitura. Na v1.04, RETURN deixava alterar o byte ali, e a tecla G gravava depois de confirmar. As versões anteriores ficam em `arquivo/`.

## Compilar

Precisa do [cc65](https://cc65.github.io) e do Python 3.

```bash
bash fontes/compila.sh COPY2TK2000.SYS
python3 fontes/monta_disco_v1.02.py COPY2TK2000_v1.05.po COPY2TK2000.SYS NOVO.po     # origem, programa, destino
python3 fontes/po_para_dsk_v1.01.py NOVO.po NOVO.dsk
python3 testes/confere_po.py NOVO.po                                                 # confere a árvore e o mapa do disco
```

| Arquivo | Conteúdo |
|---|---|
| `fontes/c2.c` | O programa (C, cc65) |
| `fontes/tk.s` | Partida, tela, teclado, impressora e chamadas ao ProDOS (6502) |
| `fontes/c2.cfg` | Mapa de memória |
| `fontes/compila_en.sh`, `c2_textos_en.txt`, `traduz_v1.01.py`, `abertura_en_v1.01.py`, `READ.ME_en.txt` | Versão em inglês: trocam os textos numa cópia temporária do fonte e compilam |
| `fontes/comprime_v1.01.py` | Comprime os textos na compilação (o programa os abre ao mostrar) |

## Próximas funções

Copiar e comparar discos inteiros, mapa do disco e troca de arquivos com o TKDOS 3.3.

## Licença e créditos

Código e documentos: Tabajara Labs, **CC BY-NC 4.0** (veja [LICENCA.md](LICENCA.md)). As imagens de disco contêm o ProDOS 8 e o BASIC.SYSTEM adaptados, que pertencem aos seus titulares e não estão cobertos por essa licença. Copy II Plus é da Central Point Software; nada do código dele foi usado aqui.
