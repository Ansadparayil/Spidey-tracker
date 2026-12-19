# Put your own artwork here

Anything in this folder is used instead of the built-in hero. Name the files:

| File | What it is | Size it is shrunk to |
|---|---|---|
| `pop.gif` (or `.png`, `.webp`) | plays when you tap a badge | 140 px |
| `dizzy.gif` | plays when you shake | 140 px |
| `badge.png` | the symbol on the map markers | 15 px |

A numbered set works too: `pop_00.png`, `pop_01.png` and so on.

Use a **transparent background**, or you will see a rectangle behind the artwork.
Then run `python3 tools/make_sprites.py` and upload again. To go back to the
built-in hero, delete your files and run the same command.

Speed and looping are in `assets/sprites.json`. Use artwork you made or have
permission to use, especially if you share or sell the result.
