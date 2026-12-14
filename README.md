# Diamond, Pearl and Platinum Companion

A Nintendo 3DS homebrew app (devkitPro, libctru, citro2d) that works alongside Pokemon Diamond, Pearl and Platinum. It looks and behaves like the HeartGold and SoulSilver Companion.

- Pokedex for all 493 Pokemon: stats, types, abilities, level-up, egg, TM and HM moves, breeding, evolutions, pictures, and a WHERE page for how to get each one. Toggle between the National and Sinnoh dex with X.
- Move Dex and Ability Dex, including what each ability does outside battle.
- Reads your save (cartridge in the slot, or `import.sav` on the SD card): story progress, trainer, party, boxes, bag, EV and IV, records, mailbox, Hall of Fame and Pokedex. Caught and seen marks come from your save.
- Map data for Sinnoh: trainers and their teams, items, hidden items, doors and people, with map pictures and an item finder.
- Walkthrough with 11 chapters and 57 steps; many steps tick themselves from a Platinum save.
- Companion tools: progress dashboard, TMs and HMs, natures, berries, contests and poffins, daily and weekly events, gifts and events, move tutors.
- Pokemon cries and a music explorer, a theme per game, button sounds, and Pokedex marks export and import as CSV.

Platinum is fully supported. Diamond and Pearl share most of the data, but their save layout has not been checked against a real Diamond or Pearl save.

## Build

Install devkitPro with the 3DS toolchain (and tex3ds, bannertool, makerom for a CIA), then:

    make          # DPPtCompanion.3dsx
    make cia      # installable CIA (see CIA-HOWTO.txt)

## Game assets are not in this repository

The picture, sound and data files in `romfs/` come from the games and from the public pret decompilations (pokeplatinum, pokediamond), so they are not published here. You need to supply your own legally obtained ROMs and generate them. The scripts that built them are in `tools/` and are written for the author's own folder layout, so expect to edit the paths at the top of each one.

| File in `romfs/` | Built by |
| --- | --- |
| `pokedex.bin`, `dexflv.bin`, `dexobt.bin` | `build_dex.py`, `build_flv.py`, `build_obt_dppt.py` |
| `dexspr.bin` (pictures) | `mk_spr2.py`, `mk_spr3.py` (needs the Diamond ROM and the pokeplatinum PNGs) |
| `mapdata.bin`, `mapimg.bin`, `tmap.bin` | `gen_map_pt2.py`, `mp_*8.py`, `mktmap.py` |
| `moves.bin` | `gen_moves_dppt.py` |
| `cries.bin`, `music.bin` | `mkcry_pt.py`, `mkpack_pt.py` |

Cries and music also need the 3DS DSP firmware dump (`sdmc:/3ds/dspfirm.cdc`).

Pokemon is a trademark of Nintendo, Creature Inc. and GAME FREAK inc. This project is unofficial and not affiliated with them.

Author: HGSScompanion. See `CHANGELOG.txt` for the version history.
