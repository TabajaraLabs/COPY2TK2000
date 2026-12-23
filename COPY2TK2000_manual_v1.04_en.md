# COPY2TK2000 – manual (v1.04, English version)

File manager for the TK2000 running TKProDOS, made by Tabajara Labs. Its functions follow those of Copy II Plus, but the program is **our own code**, written for the TK2000. It takes 27 KB, in a single file (the original takes 28 KB).

**Status:** files, hex editor, printing and disk functions are done and were tested on a **simulated** TK2000, with the disks checked byte by byte. In the English version, startup, the menus, the catalog and file copying were run again in the simulator; the code is the same. It still has to be tested on a real TK2000; printing has not been tested with a real printer, nor formatting with a real floppy drive.

## Starting it

The `COPY2TK2000_v1.04_en` disk (.po and .dsk) boots into Bitsy Bye with COPY2TK2000 already selected: press RETURN. From BASIC: `-COPY2TK2000`.

![Main menu](telas/1_menu_en.png)

The menu also shows the ProDOS date and time (this needs a clock; dates are month/day/year), the memory (`RAM 64K` or `RAM 64K+EXPANSION`) and whether the printer is ready. These are read again every time the menu appears.

## Keys

| Key | What it does |
|---|---|
| Up / down | Moves in the list (repeats if held down) |
| RETURN | Opens, marks, selects or accepts |
| Right | Opens the folder |
| Left | Goes back: parent folder, list of disks, menu |
| Letter | Jumps to the next name starting with it (not in lists where you mark items) |
| A | In lists where you mark items: marks or unmarks everything |
| G | In lists where you mark items: go |
| CTRL-P | At any time: prints a copy of the screen |

You can do everything with just the arrows and RETURN. To go without the G key, move up to the first line (`>> ...`) and press RETURN. Letters are only needed to type names.

A list with marked items and the "go" line at the top:

![Marking files to copy](telas/2_marcar_en.png)

## What each function does

- **Catalog and view files.** Name, type, blocks and date. A `*` before the name means locked. RETURN on a file shows its contents: text for TXT files, hexadecimal for the others. The right arrow switches between the two.
- **Copy files and folders.** Mark the items, go, and select the target disk and folder. Folders are copied with everything inside. Type, address, dates and lock are kept. If a file with that name already exists, you choose: replace, always replace, skip, give another name or stop.
- **Delete.** Asks for confirmation, with "NO" already selected. Folders go with everything inside. A locked file is not deleted.
- **Rename file or disk.** In the list of disks, RETURN renames the disk and the right arrow opens it.
- **Lock or unlock.** A locked file cannot be deleted, renamed or written to.
- **Create folder.** Choose where, accept on the first line and type the name.

## Hex editor

There are two menu entries:

- **Edit file (hex):** select the disk, then the file.
- **Edit disk blocks:** select the disk. You see the "raw" disk, block by block (512 bytes each), including the directory and the map.

![The editor with a file open](telas/3_editor_en.png)

The position is on the left (in hexadecimal), the bytes in the middle (8 per line) and the same positions as letters on the right. The line below shows the byte under the cursor in hexadecimal, in decimal and as a letter. Each screen holds 128 bytes; a block has 4 screens.

| Where | Key | What it does |
|---|---|---|
| In the grid | Arrows | Move over the bytes; past the end, they turn the screen and the block |
| In the grid | RETURN | Changes the byte under the cursor |
| In the grid | 0 to 9, A to F | Starts typing the value |
| In the grid | G | Saves |
| Changing the byte | Up / down | Turn the selected digit (0 to F) |
| Changing the byte | Left / right | Move to the other digit |
| Changing the byte | RETURN | Accepts |
| Changing the byte | Left on the 1st digit | Cancels |
| On `>> OPTIONS` | Left / right | Previous / next block |
| On `>> OPTIONS` | RETURN | Save, go to a block, undo, print, exit |
| On `>> OPTIONS` | Down | Back to the grid |

To reach `>> OPTIONS`, move up past the first line of the first screen of the block.

**Nothing is saved by itself.** A changed byte stays only in memory (`CHANGED` appears) until you choose SAVE and confirm; the answer already selected is NO. When you change blocks or exit with unsaved changes, the program asks whether to save, discard or keep editing.

**Be careful when editing blocks:** one wrong byte in the directory or in the map can ruin the whole disk. Practice on a copy. With a locked file the editor only shows it (`READ ONLY`), but block editing ignores the lock, because it works below the file level. The editor does not make a file longer or shorter.

## Printing

![Print menu](telas/4_imprimir_en.png)

It uses the **TK2000's own parallel port**. The TK2000 ROM has no printing routine, so the program has its own.

| Option | What comes out on paper |
|---|---|
| Catalog of one folder | Name, type, blocks and date |
| Catalog with subfolders | The same, going down into each folder |
| File as text | The text, wrapped at 80 columns |
| File in hexadecimal | 16 bytes per line, with the letters alongside |
| Disk blocks in hex | From block X to block Y |
| Test: print this screen | The screen in graphics mode |
| Line end | CR + LF, or CR only |

- **Line end:** if the lines print over each other, use CR + LF. If there is a blank line between them, use CR only.
- **Copy of the screen:** needs an **Epson**-compatible printer (graphics mode `ESC K`). The other options work with any text printer.
- **To stop:** hold the left arrow.
- **Printer off:** after about 15 seconds the program tells you and goes back. READY / NOT READY comes from the port's "busy" signal; with no cable, it may not be reliable.
- In the hex editor, `>> OPTIONS` also prints the block or the screen.

## Disk and directory (new in v1.04)

![Disk menu](telas/5_disco_en.png)

- **Sort the directory.** By name, type, date (newest first) or size (largest first). The order is saved on the disk. In the main folder, the boot program stays first.
- **Select the boot program.** ProDOS runs the first `.SYSTEM` file in the main folder. Here you choose which one it is; the first in the list is the current one.
- **Undelete a file.** Select the folder and the file. ProDOS does not keep the length of a deleted name, so there may be extra letters at the end (`COPYIIPLUS.8.44`): delete them with the left arrow and press RETURN. The program checks **all** the blocks before writing; if another file has already used any of them, it refuses. The sooner you undelete, the better.
- **Verify the disk.** Reads all blocks and lists the bad ones. It writes nothing.
- **Format.** Floppy disk in the drive: writes the 35 tracks, creates the ProDOS disk and verifies it. Hard disk (slot 7): only rebuilds the directory and the map, and it must already be a ProDOS disk. The new disk gets the boot loader; to make it boot, copy `PRODOS` and a `.SYSTEM` program to it.

**Do not turn off the TK2000 while it is sorting, undeleting or formatting.**

## Precautions the program takes

- It checks that the file fits **before** deleting the old one in the target.
- If a copy fails halfway, it deletes the incomplete piece.
- It does not copy a file over itself, nor a folder into itself.
- On an error, it shows the reason and asks whether to continue.

## Limits

- Two disks on line with the same name: ProDOS only sees one. Rename one of them.
- Sorting: folders with up to 168 entries (13 blocks).
- Up to 200 items shown per folder. Copying or deleting a whole folder does not have this limit.
- Copying needs both disks on line at the same time. Swapping floppies in a single drive is not supported yet.
- File names: up to 15 characters, only letters, numbers and periods, starting with a letter. Full path: up to 64.

## Next steps

| Function (as in Copy II Plus) | Status |
|---|---|
| Catalog, copy, delete, rename, lock, create folder | Done |
| View and edit files and blocks in hexadecimal | Done |
| Print | Done |
| Sort, boot program, undelete, verify, format | Done |
| Copy a whole disk, compare, disk map | Planned |
| TKDOS 3.3: catalog and file copies to and from ProDOS | Planned |
| Measure the drive speed | Planned |
| Text editor | Planned |
