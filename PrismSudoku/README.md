# Prism Sudoku

See the [main README](../README.md) for release downloads, gameplay GIFs and instructions for Chromatic, Analogue Pocket and Game Boy Color emulators. See the [license](../LICENSE) for sharing and remixing terms.

Prism Sudoku is a native puzzle game for ModRetro Chromatic, Analogue Pocket and Game Boy Color emulators. Play with colors, color names, numbers or grayscale symbols. Each of the nine pieces must appear once in every row, column and outlined 3×3 box.

## Play

The current cartridge image is [Prism Sudoku v3](build/Prism-Sudoku-v3.gbc). On a Chromatic, load the ROM using a compatible Game Boy Color flash cartridge that supports MBC5 and battery-backed save RAM. Follow the cartridge maker’s loading instructions, then insert the cartridge and power on. [Chromatic hardware guide](https://support.modretro.com/en_us/welcome-to-chromatic-know-your-chromatic-SJS5feAZg)

For Analogue Pocket, copy the [Pocket build](build/Prism-Sudoku-v3.pocket) into `GB Studio/` at the root of the microSD card and open **Tools → GB Studio → Play Creations**. For a Game Boy Color emulator, open the `.gbc` file directly.

Press **Start** and choose one of four profiles. Pick an empty slot to create a player, or highlight an existing player and press **Select** to edit. Choose a name of up to six letters and one of eight icons. In the editor, **Left / Right** picks a letter or the icon, **Up / Down** changes it, **A** saves and **B** cancels. The first slot starts as PLAYER. When v2 opens an existing v1 battery save, its clears, unfinished puzzles and bookmark carry over to PLAYER.

**Game Setup** opens with **Solo Play** highlighted. Press **A** to open the puzzle library, or use **Up / Down** to highlight a setting. In **Original**, set **Tiles** to **Colors** for a plain, number-free puzzle and picker. Set **Game** to **Classic** or **Time Attack** with **Left / Right**, then press **Start** to highlight Solo Play and **A** to confirm. Both tile styles work in both games. Each player keeps their own settings and scores. The top-right corner shows the build's version, set by `PRISM_VERSION` in `prism_screens.h`; bump it with each release.

**Difficulty** defaults to **Sane**, which blocks illegal moves. **Insane** allows them and gives you **3:00** in Starter, **4:00** in Dawn, **6:00** in Tide, **8:00** in Ember or **10:00** in Nova for each new or restarted Sudoku in Classic and Time Attack. The library shows the clock under the puzzle status. Press **Select**, then **A**, to submit your grid. If the countdown expires on a correct grid, you win. If it expires with a blank or mistake, or you submit a bad grid, Block Run, Minesweeper, Prism Ski, Free Cell and Mahjong each have a one-in-five chance. Each unfinished or incorrect 3×3 box costs one line in Block Run, three safe squares in Minesweeper, 50 meters in Prism Ski, three cards home in Free Cell or two pairs in Mahjong. Each earlier challenge win adds one line, two safe squares, 25 meters, two cards or one pair respectively. The minefield target caps at 36 safe squares, the ski course at 600 meters, Free Cell at its 32 cards and Mahjong at its 18 pairs. Free Cell and Mahjong run against their own clocks. The first win returns you to the grid with **2:00**. Later retries are 15 seconds shorter, down to **0:45**. In Game Setup, **Select** shows the active profile’s most challenges won in one attempt and its lifetime total. **Left / Right** on that page picks a minigame and **A** starts a practice round sized for three unfinished boxes. Practice never changes records or scores. [Difficulty rules and controls](../README.md#sane-and-insane)

**Display** chooses how the pieces look. Highlight it and choose a setting with **Left / Right**. **Original** uses the glass tiles. For **Deuteranopia**, **Protanopia** and **Tritanopia**, the **Tiles** row lets you choose **Words** (three-letter color names) or **Numbers** (1–9). Each piece carries the same label on the board and in the picker. **Grayscale** always uses nine distinct symbols. Switching back restores the label choice you used before.

For two players, press **Right** on the top row of **Game Setup** to highlight **Link 2P** and press **A** to confirm. Choose **Host** on one copy and **Guest** on the other. While **Host** is highlighted, **Left / Right** picks the race: any book from its first puzzle, shipped or remixed. The original race, Dawn 001 as shipped, is the default and sends exactly the same handshake as before. Other races are offered in the handshake and only start once the guest echoes them, so an older copy can join only the original race. Solve the most puzzles in five minutes. Each correctly completed box sends a bomb to the other grid. [Link Time Attack rules and controls](../README.md#link-time-attack)

In the library, use **Left / Right** to browse levels and **Up / Down** to switch books. All 160 levels are available immediately. A new profile opens on **Starter** S01, the book above Dawn. **Right** from S32 continues into Dawn 001, and **Left** from S01 wraps to Nova 128. **A** opens the puzzle, **Select** opens the guide and **B** returns to setup.

Press **Up** from Starter or **Down** from Nova for the **Daily** page. Each of days 001 to 999 remixes one shipped puzzle: the pieces are relabelled, rows are swapped within a band, bands are swapped and the grid may be transposed. Every remix still has exactly one solution. Days cycle through Dawn, Tide, Ember and Nova. **Left / Right** changes the day, **Start** jumps to the day after your last daily clear and **A** starts a timed run, with the Insane clock of that day's book in Insane. Clearing the next day in order extends your streak, and skipping a day starts a new one. Each profile keeps its last day, current and longest streak and a best daily time for Sane and for Insane. After a daily clear, **A** opens the next day.

| On the board | Action |
| --- | --- |
| D-pad | Move the cursor. Hold to repeat. |
| A | Open the color rail for an editable cell. |
| Up / Left or Down / Right | Select the previous or next piece while the rail is open. |
| A with the rail open | Place the piece. In Sane, an X flags a duplicate. Choose another piece or press B. |
| Select | Ask to submit your Insane grid while the rail is closed. **A** confirms. |
| B | Cancel the picker, or erase your entry when the picker is closed. |
| Start | Pause, return to the library or open the guide. Sane Classic adds **Check**, which moves the cursor to the first wrong piece, and **Next step**, which moves it to a cell that a single or hidden single fills. Sane and Insane Classic add **Fill notes**, which replaces every note with the candidates the board allows. |

The starting clues stay fixed. A pearl in the corner marks pieces you add. After a win, **A** advances and **B** returns to the library.

**Classic** saves Sane placements and erasures for the active profile, for every puzzle you've started. Saves from earlier versions are converted to the current layout the first time each profile opens, with nothing lost. You can switch tile styles mid-puzzle. An Insane attempt starts from the clues and keeps your entries through all five win-back games. In either difficulty, the first clear of each puzzle earns 50 points in Starter, 100 in Dawn, 200 in Tide, 300 in Ember or 400 in Nova.

**Time Attack** starts from the original clues each time. The clock beside the grid shows elapsed time in Sane and time remaining in Insane. Picking tiles uses time in both modes. **Start** pauses the clock. Returning to level select ends that run, so it asks for a second press of **A**. Finishing saves the fastest time for that puzzle and tile style. Insane keeps one best per puzzle, timed across its challenges too. A run earns the book’s point value plus a speed bonus of 60,000 divided by (60 + elapsed seconds), rounded down. The profile keeps its highest single-run score, shown in Game Setup. Your Classic puzzle stays available to resume.

## The five books

| Book | Levels | Solving techniques |
| --- | --- | --- |
| Starter | S01–S32 | Naked singles, with 56 clues at S01 down to 49 at S32. Stored after Nova in slots 128–159, so saves keep their puzzle numbers. |
| Dawn | 001–032 | Naked singles. 001–016 give 46 or 47 clues, then 017–032 step down to 37 to meet Tide. |
| Tide | 033–064 | Hidden singles |
| Ember | 065–096 | Locked candidates |
| Nova | 097–128 | Naked pairs or triples, or wing patterns |

Each puzzle has exactly one solution and a verified logical solve. A locally legal choice can still lead to a dead end. Use B to erase entries as needed.

## Build and verify

Open [`project.gbsproj`](project.gbsproj) in GB Studio 4.3.2, or use the official CLI from this directory.

```sh
gb-studio-cli make:rom project.gbsproj build/Prism-Sudoku-v3.gbc
gb-studio-cli make:pocket project.gbsproj build/Prism-Sudoku-v3.pocket
```

The game lives in [`plugins/prism/engine`](plugins/prism/engine). The artwork and puzzle data are checked in, so rebuilding the ROM needs no puzzle generation. From the parent directory, use `python3 tools/generate_puzzles.py --check` with Python 3.10 or newer to verify the packed puzzles, solutions and difficulty tiers.

The [v2 playtest](../verification/v2/playtest.json) covers creating and reopening four profiles, three duplicate checks in color mode, races, clock behavior and migration from the [original ROM](build/Prism-Sudoku.gbc). The [campaign verification](../verification/accessibility/campaign.json) covers all 160 puzzles, from Starter S01 to Nova 128, and the 33,600-point Classic score after a cold boot. Run the following commands from the parent directory with PyBoy 2.7, Pillow and a C compiler installed.

```sh
python3 tools/playtest_v2.py PrismSudoku/build/Prism-Sudoku-v2.2.gbc --output /tmp/prism-gameplay
python3 tools/test_v2_campaign.py PrismSudoku/build/Prism-Sudoku-v3.gbc --output verification/accessibility/campaign.json
python3 tools/test_prism_save.py -v
python3 tools/test_save_upgrade.py PrismSudoku/build/Prism-Sudoku-v3.gbc
python3 tools/test_daily.py PrismSudoku/build/Prism-Sudoku-v3.gbc
python3 tools/test_starter.py PrismSudoku/build/Prism-Sudoku-v3.gbc
python3 tools/test_difficulty.py PrismSudoku/build/Prism-Sudoku-v3.gbc
python3 tools/test_review_fixes.py PrismSudoku/build/Prism-Sudoku-v3.gbc --output verification/review
python3 tools/test_board_features.py PrismSudoku/build/Prism-Sudoku-v3.gbc --output verification/board
python3 tools/test_accessibility.py PrismSudoku/build/Prism-Sudoku-v3.gbc
python3 tools/test_polish.py PrismSudoku/build/Prism-Sudoku-v3.gbc
python3 tools/test_board_feel.py PrismSudoku/build/Prism-Sudoku-v3.gbc
python3 tools/test_insane_campaign.py PrismSudoku/build/Prism-Sudoku-v3.gbc
python3 tools/check_display_palettes.py
```

The [display test](../verification/accessibility/playtest.json) checks the words, digits and symbols on the board and in the picker, grayscale menus, the timer and per-profile settings. The [palette comparison](../verification/accessibility/palette-check.json) measures how closely the nearest pair of swatches matches under each [Machado et al. color-vision simulation](https://www.inf.ufrgs.br/~oliveira/pubs_files/CVD_Simulation/CVD_Simulation.html).

The [difficulty playtest](../verification/difficulty/playtest.json) checks one-, two- and nine-line opening goals, repeat-run modifiers and the light dips. It swaps two tiles inside a completed box, lets a countdown expire after changing the grid, and reads the resulting targets off the game screen. It plays a Minesweeper–Block Run–Minesweeper sequence, counts new squares in a cascade, reaches the 36-square cap in grayscale, and checks both challenge records after a cold boot. A correct grid wins when its countdown ends. The ski tests steer using the trees visible on screen, compare gliding with tucking, and check the finished distance, the crash screen and the return to a timed Sudoku board. The Sane campaign test plays all 160 puzzles, and the Insane campaign test clears all 160 in Classic and Time Attack after checking each book's opening clock. [Grayscale minefield](../verification/difficulty/mines-grayscale.png) · [Ski finish](../verification/difficulty/ski-finish.png) · [Sane campaign results](../verification/difficulty/campaign.json)

The [review fixes playtest](../verification/review/playtest.json) checks the Select confirmation and its empty-cell count, the second **A** needed to leave a run, an Insane Time Attack clock that keeps counting through Block Run, and Insane bests stored apart from Sane bests.

The [polish playtest](../verification/polish/playtest.json) checks the Insane clock shown for each book, practice rounds won and lost from Records without changing them, **Next step** against a Python copy of its search, and **Check** finding a wrong piece placed elsewhere on the board.

The [board feel playtest](../verification/feel/playtest.json) checks the corner tabs on every copy of the piece under the cursor and in the picker, the row and column arrows, **Fill notes** against the candidates computed in Python on both pause menus, the 3×3 note pips, the glow on a finished row and its fade, and a note added to a just-erased cell while its row still glows.

In a [nine-line first run](../verification/difficulty/nine-line-clear.png), a double took the total from seven lines to nine and sent the player back to Sudoku. The [Pocket playtest](../verification/difficulty/pocket.json) covers both difficulties, all three Insane challenges, countdowns and profile records using the native `.pocket` image in a Pocket-aware SameBoy emulator.

Each profile's battery bank keeps a 41-byte record per puzzle: progress flags, the cursor, the pieces in the cells that start empty, both Sane bests and the best run score. That leaves room for 168 puzzles. The [save tests](../tools/test_prism_save.py) compile the save code against simulated battery RAM, build saves with the previous release's code, convert them, and cut power before every single write of the conversion. The [upgrade playtest](../verification/save/playtest.json) plays part of a puzzle on the v2.2 and previous v3 ROMs, then reads it back on this build.

The [daily playtest](../verification/daily/playtest.json) remixes all 999 days with a Python copy of the cartridge's shuffle and checks that each keeps exactly one solution and differs from its shipped puzzle. On the ROM it clears day 1 and compares the board with that copy, then checks the streak, the day picker, its wraparound, **Start**, the records after a cold boot and the Insane clock for a Tide day. The same record bank keeps one 14-byte daily record per profile, written in two alternating copies so a power cut keeps the last complete clear, which the save tests check at every write.

The [Starter playtest](../verification/starter/playtest.json) reads the Starter cover against its drawing, checks that a new profile opens on S01, walks the shelf from Nova 128 through Starter into Dawn and up to the daily page, clears S01 for 50 points, follows **A** into S02 and checks the bookmark and the clear after a cold boot. The [generator](../tools/generate_puzzles.py) checks that every Starter board has one solution, needs naked singles only and has no more clues than the one before.
