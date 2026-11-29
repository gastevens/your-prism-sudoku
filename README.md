# Prism Sudoku

Play Sudoku with nine colors, nine numbers or nine symbols. **Sane** catches duplicates as you place them. **Insane** lets you submit a bad grid, then makes you clear a falling-block challenge to earn your way back. All 128 puzzles are available from the start.

| Play on | Current build with line goals | v3.0.1 release with point goals |
| --- | --- | --- |
| ModRetro Chromatic or a Game Boy Color emulator | [Download .gbc](PrismSudoku/build/Prism-Sudoku-v3.gbc?raw=true) | [Download v3.0.1 .gbc](../../releases/download/v3.0.1/Prism-Sudoku-v3.gbc) |
| Analogue Pocket, from a microSD card | [Download .pocket](PrismSudoku/build/Prism-Sudoku-v3.pocket?raw=true) | [Download v3.0.1 .pocket](../../releases/download/v3.0.1/Prism-Sudoku-v3.pocket) |

| Sane · finish a puzzle | Insane · earn another chance | Insane · the timer runs out |
| --- | --- | --- |
| ![A duplicate is rejected before the player places the last pieces.](media/gameplay/sane.gif) | ![One incorrect box sets a one-line goal. The opening drop clears it and earns 105 points, then Sudoku resumes.](media/gameplay/insane-block-run.gif) | ![The lights dip and the timer expires. With one box still wrong, the second Block Run asks for two lines.](media/gameplay/insane-countdown.gif) |

The countdown GIF speeds up the wait between light dips. Each dip plays at game speed.

## Start playing

**Analogue Pocket.** Copy `Prism-Sudoku-v3.pocket` into a folder named `GB Studio` at the root of your microSD card. Insert the card, open **Tools → GB Studio → Play Creations**, and choose **Prism-Sudoku-v3**. [GB Studio’s Pocket instructions](https://www.gbstudio.dev/docs/build/#build-for-pocket)

**Game Boy Color emulator.** Open `Prism-Sudoku-v3.gbc` in your emulator. Choose **Game Boy Color** if it asks which system to use. Enable battery saves to keep your profiles and records between sessions.

**ModRetro Chromatic.** Use the `.gbc` file with a compatible rewritable homebrew or microSD flash cartridge. The game uses MBC5 and 32 KiB of battery-backed save RAM.

- **MicroSD flash cartridge:** Copy the ROM to the microSD card, eject it and put it back in the cartridge. Insert the cartridge with the Chromatic powered off, turn it on and select Prism Sudoku in the cartridge menu.
- **Rewritable homebrew cartridge:** Back up any saves you want to keep. Writing the ROM replaces the game and can erase its saves. Insert the cartridge with the Chromatic powered off, connect a USB-C data cable, then turn it on. Use a writer compatible with your cartridge, such as the ModRetro Chromatic plugin in Codex for a supported homebrew cartridge. Select the handheld and `Prism-Sudoku-v3.gbc`, wait for the writer to finish, then power-cycle the handheld. If Developer Mode activation is required, use the [official ModRetro Updater](https://support.modretro.com/en_us/articles/chromatic-firmware-updater-ryhoYnzCx).

## How to play

Fill each row, column and outlined 3×3 box with all nine pieces exactly once. Starting clues stay fixed. A small dot in the corner marks a piece you placed.

1. Press **Start** and choose one of four profiles. Each has a name, an icon and its own scores.
2. In **Game Setup**, choose a display, tile style, difficulty and game mode. **Classic** tracks puzzle clears and saves Sane moves as you play. **Time Attack** starts from the clues and records your fastest Sudoku time for each puzzle and tile style.
3. Choose **Play**. Use **Left / Right** to browse puzzles or **Up / Down** to jump between Dawn, Tide, Ember and Nova. Press **A** to open a puzzle.

| On the Sudoku board | Control |
| --- | --- |
| Move the cursor | D-pad |
| Place or change a piece | **A** opens the picker. Choose a piece with the D-pad and press **A** again. |
| Erase your entry or close the picker | **B** |
| Submit an Insane grid | **Select**, with the picker closed |
| Pause or open the guide | **Start** |

### Sane and Insane

**Sane** blocks a move that would repeat a piece in a row, column or box. The last legal placement completes the puzzle.

**Insane** accepts duplicates and leaves the decision to submit to you. Press **Select** to check the grid. A correct solution wins. An incomplete or incorrect grid sends you to **Block Run**.

Your first Block Run asks for **one line per unfinished or incorrect 3×3 box**, from one to nine lines. A box counts once whether it has a blank, a misplaced tile or several mistakes. On each return to Block Run, the game checks your current grid again and adds **one extra line for each Block Run already cleared in this puzzle attempt**. For example, three unfinished boxes ask for three lines on the first run. Fix two boxes and the next run asks for just two lines, one for the remaining box and one for the previous clear.

In Block Run, move with **Left / Right**, rotate with **A / B**, soft-drop with **Down** or hard-drop with **Up**. Fill a horizontal row to clear a line. Clearing two rows with one piece counts as two lines. The opening straight piece fits the four-cell gap for one line and **105 points**. Only cleared lines advance the goal.

Reach the line goal and your Sudoku grid returns with every entry intact. The first countdown gives you **2:00** to make corrections and submit. The lights dip every **20 seconds** during that countdown and every **15 seconds** during the second. Another bad submission or an expired timer starts the next Block Run with faster pieces. A blocked spawn or leaving for the puzzle library ends the attempt. Each challenge clear is saved immediately. Press **Select** in Game Setup to see your best number of Block Runs cleared in one puzzle attempt and your lifetime total.

### Choose a display

| Display | Pieces on the grid and in the picker |
| --- | --- |
| Original | Numbered colored glass or colors alone |
| Deuteranopia, Protanopia, Tritanopia | A distinct palette for each preset, with your choice of color names or digits 1–9 |
| Grayscale | Nine black-and-white symbols |

Each profile remembers its settings. All five displays work in Classic, Time Attack and both difficulties.

![The same puzzle with word labels, number labels and grayscale symbols](verification/accessibility/display-comparison.png)

## Build and verification

Open the [editable project](PrismSudoku/project.gbsproj) in GB Studio 4.3.2. To build both formats from the command line:

```sh
cd PrismSudoku
gb-studio-cli make:rom project.gbsproj build/Prism-Sudoku-v3.gbc
gb-studio-cli make:pocket project.gbsproj build/Prism-Sudoku-v3.pocket
```

The Game Boy Color build cleared all 128 puzzles in PyBoy. The native Pocket build passed both difficulty modes, Block Run, countdowns and save checks in a Pocket-aware SameBoy emulator. Physical Pocket play remains unverified. [Campaign results](verification/difficulty/campaign.json) · [Pocket results](verification/difficulty/pocket.json) · [Project and test guide](PrismSudoku/README.md)

## License and attribution

The original code and tools use [PolyForm Noncommercial 1.0.0](licenses/PolyForm-Noncommercial-1.0.0.md). The original artwork, puzzles, game text, screenshots and documentation use [CC BY-NC 4.0](licenses/CC-BY-NC-4.0.txt). The original author can be contacted through this repository for attribution. [License](LICENSE) · [Third-party notices](THIRD_PARTY_NOTICES.md)
