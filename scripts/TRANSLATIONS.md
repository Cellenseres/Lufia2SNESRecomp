# Game text and translations

On the first start choose an unchanged US, German, Spanish, Dutch or Japanese ROM in the launcher. The game writes its data to `gamedata/` and no longer needs the ROM. One ROM of any language is enough.

- The ROM brings its own language. English needs the US ROM.
- To add a language, choose its ROM in the launcher and start the game once.
- If you have several ROMs, the pictures of the US version are used.

Each further language is one file, `gamedata/text-<name>.dat`. Choose it in the launcher under **Game text**, or set it in `config.ini`:

```ini
[Lufia2Features]
Language = de
```

## Japanese

The Japanese game has its own program, so a build only runs it if the Japanese ROM was there when it was compiled. Put it next to `lufia2.sfc` as `lufia2-jp.sfc`, or pass `-DLUFIA2_JAPANESE_ROM=<path>`. Players of the finished build need no Python and no further ROM.

- Japanese saves are in `saves/japan`. They do not work in the other languages.
- In widescreen the menus keep their original layout.

## Your own translation

The tool needs Python 3 and runs in the folder that contains `gamedata`.

```bash
python3 text_tool.py export my-text.txt
python3 text_tool.py build my-text.txt my-language
```

Edit the exported file between the two steps.

- Lines starting with `==` name an entry. Keep them. Entries you delete stay unchanged.
- Codes in `{..}` control windows, names and pauses. Keep them and change the words around them.
- A line break in a text is a line break in the game. The game does not wrap lines by itself.
- Texts may be longer than the original. The tool names every text that is too long for its place.
- `export --language de` starts from the German file, including its letters ä, ö, ü and ß. Use this without a US ROM. The Spanish and Dutch files bring their own accents. The US font has no such letters.
- Pick a name other than `de`, `es`, `nl` or `ja`. Choosing the ROM again replaces those files.

The tool cannot edit the Japanese text.

Exported files contain text from your ROM. Do not share them.
