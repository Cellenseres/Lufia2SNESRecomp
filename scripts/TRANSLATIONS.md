# Game text and translations

On the first start the game reads your US ROM and writes six files to `gamedata/`: `text.dat`, `font.dat`, `graphics.dat`, `music.dat`, `maps.dat` and `tables.dat`. Later starts use these files and no longer need the ROM.

A language is one extra file, `gamedata/text-<name>.dat`. Choose it in the launcher under **Game text**, or set it in `config.ini`:

```ini
[Lufia2Features]
Language = de
```

The tool needs Python 3 and runs in the folder that contains `gamedata`.

## German, Spanish and Dutch

```bash
python3 text_tool.py rom lufia2-de.smc
```

This reads the text, font, labels and window sizes from a German, Spanish or Dutch ROM and writes `text-de.dat`, `text-es.dat` or `text-nl.dat` to `gamedata`. The tool recognizes the language by itself. Run it again after an update of the game.

## Your own translation

```bash
python3 text_tool.py export my-text.txt
python3 text_tool.py build my-text.txt my-language
```

Edit the exported file between the two steps.

- Lines starting with `==` name an entry. Keep them. Entries you delete stay unchanged.
- Codes in `{..}` control windows, names and pauses. Keep them and change the words around them.
- A line break in a text is a line break in the game. The game does not wrap lines by itself.
- Texts may be longer than the original. The tool names every text that is too long for its place.
- `export --language de` starts from the German file, including its letters ä, ö, ü and ß. The Spanish and Dutch files bring their own accents. The US font has no such letters.

Exported files contain text from your ROM. Do not share them.
