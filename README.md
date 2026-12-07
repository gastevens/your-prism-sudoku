# Prism Sudoku

**Sudoku in stained glass for the Game Boy Color, where one wrong answer on Insane sends you skiing, sweeping mines, stacking blocks, dealing cards or matching tiles to earn your grid back.**

**[Play in your browser](https://gastevens.github.io/your-prism-sudoku/)** · [Game Boy Color ROM (.gbc)](PrismSudoku/build/Prism-Sudoku-v3.gbc?raw=true) · [Analogue Pocket (.pocket)](PrismSudoku/build/Prism-Sudoku-v3.pocket?raw=true)

<img src="media/title.png" width="320" alt="Prism Sudoku title screen: a stained-glass prism over the word PRISM, with A / Start underneath"> <img src="media/gameplay/sane.gif" width="320" alt="Sane mode. A duplicate is turned away, then the last pieces go in and the puzzle is cleared.">

Nine pieces, nine rows, nine boxes. Play it calm on **Sane**, where the board won't let you repeat yourself. Or play it on **Insane**, with three to ten minutes on the clock and a minigame waiting behind every mistake.

## What's inside

160 puzzles in five books, every one open from the start and every one with exactly one solution.

| | Book | |
| :---: | --- | --- |
| <img src="media/art/book-starter.png" alt="Starter: a two-leaf sprout in a blue diamond"> | **Starter** · Gentle | Puzzles S01 to S32, where a new profile begins. 56 clues down to 49, solved one obvious placement at a time. S01 to S05 each open on a short tip until you start them. |
| <img src="media/art/book-dawn.png" alt="Dawn: a rising sun in a coral diamond"> | **Dawn** · Easy | Puzzles 001 to 032. The second half eases you toward Tide, from 44 clues down to 37. |
| <img src="media/art/book-tide.png" alt="Tide: a teal wave in a diamond"> | **Tide** · Medium | Puzzles 033 to 064. |
| <img src="media/art/book-ember.png" alt="Ember: an orange flame in a diamond"> | **Ember** · Hard | Puzzles 065 to 096. |
| <img src="media/art/book-nova.png" alt="Nova: a violet star burst in a diamond"> | **Nova** · Expert | Puzzles 097 to 128. |

Pick how you play each one:

- **Classic.** Work through the books at your own pace. Clears count toward your profile, and Sane saves your moves as you go.
- **Time Attack.** Start from the clues and race your own best time for that puzzle.
- **Sane or Insane.** Sane blocks mistakes before they land. Insane lets you make them, then makes you pay. [More below](#sane-and-insane).
- **Daily.** A fresh remix of a shipped puzzle every day, with streaks and best times. [More below](#how-to-play)
- **Link Time Attack.** Two handhelds, one cable, three to ten minutes, and bombs. [More below](#link-time-attack).

Around the puzzles: four profiles with their own names, icons and records, five displays including three color-vision presets and a grayscale set, pencil notes with a one-press fill, undo, and five minigames.

<img src="media/gameplay/insane-block-run.gif" width="320" alt="Insane. One wrong box sets a one-line Block Run goal. The opening drop clears it for 105 points and the Sudoku comes back."> <img src="media/gameplay/insane-countdown.gif" width="320" alt="Insane. The lights dip as the clock runs down. It expires with one box still wrong and Block Run asks for two lines.">

## How to play

Fill every row, column and outlined 3×3 box with all nine pieces, once each. The starting clues are fixed. A small dot in the corner marks a piece you placed.

The pieces can look however suits your eyes. Each profile remembers its choice, and a change shows up straight away.

| Display | The nine pieces |
| --- | --- |
| **Original**, colors | <img src="media/art/pieces-colors.png" width="320" alt="Nine colored glass tiles: red, orange, yellow, lime, green, cyan, blue, violet and pink"> |
| **Original**, numbers | <img src="media/art/pieces-numbers.png" width="320" alt="The same nine colors, numbered 1 to 9"> |
| **Deuteranopia** | <img src="media/art/pieces-deuteranopia.png" width="320" alt="A palette for deuteranopia, labeled with color names: sun, tan, oat, pea, sea, ice, sky, fig, ash"> |
| **Protanopia** | <img src="media/art/pieces-protanopia.png" width="320" alt="A palette for protanopia, labeled with color names: oak, sun, oat, pea, sea, ice, sky, fig, ash"> |
| **Tritanopia** | <img src="media/art/pieces-tritanopia.png" width="320" alt="A palette for tritanopia, labeled with color names: red, tan, oat, ivy, pea, ice, ash, fig, lip"> |
| **Grayscale** | <img src="media/art/pieces-grayscale.png" width="320" alt="Nine black-and-white symbols, each with a different shape"> |

The three color-vision presets show three-letter color names, large enough to read at a glance, or the digits 1 to 9. Every display works in every mode.

| Button | On the board |
| :---: | --- |
| **D-pad** | Move the cursor. Small arrows in the right and bottom margins point at its row and column. |
| **A** | Open the picker. Choose a piece with the D-pad and press **A** again to place it. In Sane, the picker opens on a piece that fits (a noted one first) and **Up / Down** skip pieces already in that row, column or box. **Left / Right** step through all nine. |
| **B** | Erase your piece, or close the picker. |
| **Select** in the picker | Add or remove a note. Notes are square pips laid out like a phone keypad, 1 top left to 9 bottom right. |
| **Select** | **Sane:** undo, up to your last 16 moves. **Insane:** submit the grid. |
| **Start** | Pause. The guide and **Restart** live here. In Sane Classic, **Check** jumps to your first wrong piece and **Next step** points at a cell you can fill by logic alone. In Sane and Insane Classic, **Fill notes** pencils every candidate into every empty cell. |

In the browser: arrow keys, **Z** for A, **X** for B, **Enter** for Start, **Shift** for Select.

When the cursor sits on a piece, or you're choosing one in the picker, every copy of that piece on the board gets a small white corner tab. Placing a piece wipes it from the notes in its row, column and box. Finishing a row, column or box plays a chime and lights it up for a moment. In Sane Classic, each profile keeps the notes of the last puzzle you pencilled in, so you can leave, switch off and pick up where you were. Insane notes last through its minigames but end with the attempt.

**Getting to a puzzle.** Press **Start**, pick one of four profiles (**Select** renames it or changes its icon), and you're in **Game Setup**, which shows the build's version (such as **V3.4**) in the top-right corner. Choose your tiles, game, display, rules and sound, then press **A** on **Solo Play**. **Sound** sits under Rules: each profile picks **ON** (music and effects), **FX** (effects only) or **OFF**. The menus share one calm loop, each book has its own song, and the minigames have a quicker one; every board action, minigame move, win and loss also has its own short sound. In the library, **Left / Right** steps through puzzles, **Up / Down** jumps between books (Starter sits above Dawn), **A** opens one, and **Start** jumps to a random puzzle you haven't cleared.

**Daily puzzle.** Press **Up** from Starter (or **Down** from Nova) for the daily page. Each of 999 days remixes one of the shipped puzzles by relabelling the pieces, swapping rows and bands and sometimes transposing, so it's a fresh grid with the same single solution and the same difficulty. Days cycle through the four books. **Left / Right** picks a day, **Start** jumps to the day after your last clear, and **A** starts a timed run. Clear days in order to build a streak. Each profile keeps its streak, its longest streak and a best daily time for Sane and for Insane.

<img src="media/library.png" width="320" alt="The puzzle library on Book II, Tide, Medium. Puzzle 033 is unplayed."> <img src="media/notes.png" width="320" alt="A puzzle in Dawn after Fill notes. Every empty cell shows its candidates as square pips laid out like a phone keypad, and the cursor rests on a 5, so every 5 carries a white corner tab.">

## Sane and Insane

**Sane** turns away any move that would repeat a piece in a row, column or box. The last legal piece finishes the puzzle.

**Insane** accepts anything and checks nothing until you ask. Each new or restarted puzzle gets **3:00** in Starter, **4:00** in Dawn, **6:00** in Tide, **8:00** in Ember and **10:00** in Nova, and the library shows the clock for the book you're in. The clock pauses only in the pause menu. Press **Select**, then **A**, to submit. The confirmation tells you how many cells are still empty, and **B** takes you back. A correct grid wins, even if the clock runs out before you submit it. Need to stop? Leave through **Level select** in the pause menu and the run is kept, clock and all: the library shows **RUN SAVED** and **A RESUME** on that puzzle. A saved run picks up once, in the same mode, and each profile keeps one.

Submit a wrong grid, or run out of time with a blank or wrong cell, and the game rolls a minigame. Each one has a one-in-five chance, and the same one can come up twice in a row. Win it and you go back to the same grid.

| | Minigame | Goal | Controls |
| :---: | --- | --- | --- |
| <img src="media/art/challenge-block-run.png" alt="A stack of colored blocks near the bottom of a well"> | **Block Run** | One line per unfinished or wrong 3×3 box, plus one per minigame already won on this puzzle. | **Left / Right** move, **A / B** turn, **Down** soft drop, **Up** hard drop. |
| <img src="media/art/challenge-minesweeper.png" alt="A Minesweeper field with numbered squares uncovered"> | **Minesweeper** | Uncover 3 safe squares per unfinished or wrong box, plus 2 per earlier win, up to 36. | **D-pad** move, **A** dig, **B** flag. **A** on a digit whose mines are all flagged digs the rest around it. |
| <img src="media/art/challenge-prism-ski.png" alt="A skier heading downhill toward a pine tree"> | **Prism Ski** | Ski 50 m per unfinished or wrong box, plus 25 m per earlier win, up to 600 m. | **Left / Right** steer, hold **Down** to tuck at double speed, **A** to hop. Off a ramp, the **arrows** do spins and flips. |
| <img src="media/art/challenge-free-cell.png" alt="Four columns of playing cards, Ace to 8, in red and black"> | **Free Cell** | Send 3 cards home per unfinished or wrong box, plus 2 per earlier win, up to all 32, before the clock runs out. | **D-pad** move, **A** pick up and put down, **B** send a card home. Safe cards fly home by themselves. |
| <img src="media/art/challenge-mahjong.png" alt="Mahjong tiles showing numbered Sudoku pieces, with pips for stack height"> | **Mahjong** | Take 2 pairs per unfinished or wrong box, plus 1 per earlier win, up to all 18, before the clock runs out. | **D-pad** move, **A** pick and match, **B** let go, **Select** shows a free pair for 5 seconds of clock. |

A box counts once, however many mistakes are in it. Three bad boxes on your first try means three lines, 9 safe squares, 150 m, 9 cards or 6 pairs.

- **Block Run** opens with a straight piece that drops into a four-wide gap: one line and **105 points**. Pieces fall faster with each earlier win, from 52 frames a row down to 16 after nine wins. A landed piece waits half a second before it locks, so it can still slide or turn, and finished rows flash before they go.
- **Minesweeper** opens with four squares already uncovered in one corner. A cascade counts every square it opens, even past the goal. Each round has one **SHIELD**: the first mine you dig is shown and the round goes on. Most fields need a guess soon after the opening, so without it even perfect play lost about one round in nine. A lost round shows every mine and crosses out wrong flags.
- **Prism Ski** starts after a short **READY**. Pines and other skiers end the run unless you hop over them. Ski between a gate's two flags for 5 m, or clear a whole slalom run of three or four gates for 15 m on the last one. A ramp launches you over the next row: each spin adds 10 m and each flip 15 m, paid when you land, but land mid-trick and you crash. Other skiers keep their own pace, some straight down and some weaving a slalom, and the fastest can only be passed in a tuck.
- **Free Cell** deals a short deck, Ace to 8 in four suits, four cards to each of eight columns. Build down in alternating colors; four free cells hold one card each. Pick up a column and put it down on another, and the longest run that fits moves at once. The clock starts at one minute plus eight seconds per card in the goal. A card is safe to fly home when no card still out could need to sit on it. Both card games tick and flash their clock in the last ten seconds.
- **Mahjong** stacks 36 tiles, four of each Sudoku piece, in three layers, drawn in your own display. A tile is free when nothing sits on it and its left or right side is open; pips under each stack show its height, bright when the top tile is free. Every deal can be cleared, and if you leave no free pair the tiles still standing are shuffled into a layout that can. The clock starts at thirty seconds plus six per pair in the goal.

Win and your grid comes back with **2:00** to fix it. Every later win takes 15 seconds off, down to **0:45**, and the lights dip every 20 seconds on the first retry and every 15 on the second. Crash on the slope, step on a second mine, top out the well or let a card or tile clock run out and the attempt is over.

<img src="media/gameplay/insane-prism-ski.gif" width="320" alt="A 450 m Prism Ski run. The skier weaves past pines and other skiers, threads slalom gates, and spins and flips off two ramps until the counter reaches the goal."> <img src="verification/difficulty/mines-cleared.png" width="320" alt="A finished Minesweeper round: 58 safe squares against a goal of 27, and CLEARED.">

Press **Select** in Game Setup for your records: the most minigames won on one puzzle, your lifetime total, puzzles solved, and how many puzzles have a Time Attack best. Press **Up** there for **Books**: a square for each of the 32 puzzles in every book, lit when solved and brightest where you hold an Insane best, with a count beside each book. The records page also lets you practise: pick a minigame with **Left / Right**, a size with **Down** (one, three, six or nine boxes, or **FULL**: every card, pair or safe square to the cap, 600 m, or 25 lines at top speed), and press **A**. Practice doesn't touch your other records, but each minigame keeps a **BEST**: your fastest full game. Sane keeps a best time per tile style. Insane keeps its own best per puzzle, with the clock running through every minigame.

## Link Time Attack

Race a friend through the same puzzles for **five minutes**, or **three** or **ten**: the host presses **Select** on the Link Match page to change it. Most puzzles solved wins. A tie goes to the higher box score, and a tie on both is a draw.

- **Setting up.** Connect two handhelds with a Game Boy Color link cable, or pair two link-capable emulators, with this build on both. In **Game Setup**, press **Right** on the top row to highlight **Link 2P**, press **A**, then choose **Host** on one and **Guest** on the other. Link play isn't available in the browser.
- **Same race, your colors.** Both players start on the same puzzle, Dawn 001 unless the host picks another. Each can use their own tiles and display. Duplicates are blocked, and a solved puzzle moves you straight to the next.
- **Pick the race.** On the role screen the host can press **Left / Right** to start from another book (Starter, Dawn, Tide, Ember or Nova) and to switch between the shipped puzzles and remixed ones. A remixed race builds fresh grids from the shipped puzzles, the same on both systems and different every match. The guest's screen says HOST PICKS RACE. The original race, Dawn 001 as shipped, is the default, and the choice carries over to rematches.
- **Box bombs.** Finish a 3×3 box correctly for **10 points**. The box lights up and circles twice, and a bomb lands on your rival's board where you placed your last piece. Two seconds later it blasts along that row and column.
- **Ash.** The blasted tiles turn ash gray and cracked for **five seconds**. Nothing on them is lost, but they can't be changed until the color comes back. Keep playing elsewhere in the meantime.

Each box scores and sends a bomb once per puzzle. There are no notes or undo in a link match, and your solo save is waiting when you're done.

<img src="verification/link/box-attack.gif" width="656" alt="Two screens side by side. One player finishes a box, it circles twice, and a bomb blasts a row and column on the other player's board.">

## Get it running

- **Browser.** [Play here](https://gastevens.github.io/your-prism-sudoku/). Profiles and progress stay in that browser when local storage is available.
- **Analogue Pocket.** Copy `Prism-Sudoku-v3.pocket` to a folder named `GB Studio` at the root of the microSD card, then open **Tools → GB Studio → Play Creations** and choose **Prism-Sudoku-v3**. [GB Studio's Pocket guide](https://www.gbstudio.dev/docs/build/#build-for-pocket)
- **Emulator.** Open `Prism-Sudoku-v3.gbc` as a Game Boy Color game and turn on battery saves to keep your profiles and records.
- **ModRetro Chromatic.** Put `Prism-Sudoku-v3.gbc` on a compatible flash cartridge.
  - *MicroSD cartridge:* copy the ROM to the card, insert the cartridge with the Chromatic off, then turn it on and pick Prism Sudoku.
  - *Rewritable cartridge:* back up any saves first, because writing the ROM can erase them. With the Chromatic off, insert the cartridge, connect a USB-C data cable and turn it on. Write the ROM with a compatible writer, such as the ModRetro Chromatic plugin in Codex, then power-cycle. If Developer Mode activation is required, use the [official ModRetro Updater](https://support.modretro.com/en_us/articles/chromatic-firmware-updater-ryhoYnzCx).

The ROM is MBC5 with 32 KiB of battery-backed save RAM. GB Studio labels its MBC5 cartridges as MBC5 with rumble (header type `0x1E`). The game never uses the motor, and anything that supports MBC5 save RAM loads it normally. Saves from earlier builds carry over. The first time each profile opens, the game converts its records to the current layout, and a power cut partway through is safe.

The links at the top are the current build. The [v3.4 release](../../releases/tag/v3.4) packages it: [.gbc](../../releases/download/v3.4/Prism-Sudoku-v3.gbc) · [.pocket](../../releases/download/v3.4/Prism-Sudoku-v3.pocket). [v3.0.1](../../releases/tag/v3.0.1) is the earlier version with point goals and Block Run only.

## Build and verification

Open the [editable project](PrismSudoku/project.gbsproj) in GB Studio 4.3.2. To build both formats from the command line:

```sh
cd PrismSudoku
gb-studio-cli make:rom project.gbsproj build/Prism-Sudoku-v3.gbc
gb-studio-cli make:pocket project.gbsproj build/Prism-Sudoku-v3.pocket
```

Each of the 160 starting boards, and each of the 999 daily remixes, has exactly one solution. Controller tests in PyBoy cleared every board in Sane Classic, Insane Classic and Insane Time Attack, and read the markers, notes and finishing glow off the screen. [Puzzle audit](verification/difficulty/puzzle-audit.json) · [Insane campaign results](verification/difficulty/insane-campaign.json) The native Pocket build passed both difficulty modes, the first three minigames, countdowns and save checks in a Pocket-aware SameBoy emulator. Free Cell and Mahjong were played to wins, losses and returns to the grid in PyBoy. [Card and tile results](verification/card-minis/playtest.json) Physical Pocket play remains unverified. [Campaign results](verification/difficulty/campaign.json) · [Pocket results](verification/difficulty/pocket.json) · [Project and test guide](PrismSudoku/README.md)

## License and attribution

The original code and tools use [PolyForm Noncommercial 1.0.0](licenses/PolyForm-Noncommercial-1.0.0.md). The original artwork, puzzles, game text, screenshots and documentation use [CC BY-NC 4.0](licenses/CC-BY-NC-4.0.txt). The original author can be contacted through this repository for attribution. [License](LICENSE) · [Third-party notices](THIRD_PARTY_NOTICES.md)
