# Prism Sudoku

Play Sudoku with nine colors, nine numbers or nine symbols. **Sane** catches duplicates as you place them. In **Insane**, a bad submission sends you to Block Run, Minesweeper or Prism Ski to earn another chance. All 128 puzzles are available from the start. Connect two copies for [Link Time Attack](#link-time-attack).

**[Play Prism Sudoku in your browser](https://gastevens.github.io/your-prism-sudoku/)**

Press **Enter** or tap **Start** to play. Use the arrow keys to move, **Z** to choose, and **X** to go back. Profiles and progress save in this browser when local storage is available.

| Play on | Current build with Link Time Attack | v3.0.1 release with point goals |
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

**ModRetro Chromatic.** Use the `.gbc` file with a compatible rewritable homebrew or microSD flash cartridge. The game uses MBC5 and 32 KiB of battery-backed save RAM. GB Studio marks its MBC5 cartridges as MBC5 with rumble (header type `0x1E`). The game never uses the rumble motor, and cartridges and emulators that support MBC5 save RAM load it normally.

- **MicroSD flash cartridge:** Copy the ROM to the microSD card, eject it and put it back in the cartridge. Insert the cartridge with the Chromatic powered off, turn it on and select Prism Sudoku in the cartridge menu.
- **Rewritable homebrew cartridge:** Back up any saves you want to keep. Writing the ROM replaces the game and can erase its saves. Insert the cartridge with the Chromatic powered off, connect a USB-C data cable, then turn it on. Use a writer compatible with your cartridge, such as the ModRetro Chromatic plugin in Codex for a supported homebrew cartridge. Select the handheld and `Prism-Sudoku-v3.gbc`, wait for the writer to finish, then power-cycle the handheld. If Developer Mode activation is required, use the [official ModRetro Updater](https://support.modretro.com/en_us/articles/chromatic-firmware-updater-ryhoYnzCx).

## How to play

Fill each row, column and outlined 3×3 box with all nine pieces exactly once. Starting clues stay fixed. A small dot in the corner marks a piece you placed.

1. Press **Start** and choose one of four profiles. Each has a name, an icon and its own scores. Press **Select** on a profile to rename it or change its icon. In the editor, press **Select** twice to delete a profile when you have more than one.
2. In **Game Setup**, choose a tile style, game mode, display and rules (**Sane** or **Insane**). A display change applies right away. **Classic** tracks puzzle clears and saves Sane moves as you play. **Time Attack** starts from the clues and records your fastest Sudoku time for each puzzle. Sane keeps a best time for each tile style. Insane keeps its own best for each puzzle, and its clock keeps running through challenges.
3. **Solo Play** is highlighted when you open Game Setup. Press **A** to enter the solo library. From a settings row, press **Start** to return to Solo Play, then **A** to confirm. Use **Left / Right** to browse puzzles or **Up / Down** to jump between Dawn, Tide, Ember and Nova. Press **A** to open a puzzle, or **Start** to jump to a random puzzle you haven’t cleared yet.

| On the Sudoku board | Control |
| --- | --- |
| Move the cursor | D-pad |
| Place or change a piece | **A** opens the picker. Choose a piece with the D-pad and press **A** again. |
| Erase your entry or close the picker | **B** |
| Add or remove a note | Open the picker, choose a piece and press **Select**. Notes show as small pips placed like a phone keypad: 1 top left, 9 bottom right. |
| Undo (Sane) | **Select** with the picker closed undoes your last 16 placements or erasures |
| Submit an Insane grid | **Select** with the picker closed, then **A** to confirm or **B** to keep solving |
| Pause or open the guide | **Start** |
| Restart the puzzle | **Start**, then **Restart**, then **A** again to confirm |

Placing a piece clears that piece from the notes in its row, column and box. Notes stay through Insane challenges but aren't saved when you leave a puzzle. Link Time Attack has no notes or undo.

### Link Time Attack

Connect two handhelds with a compatible Game Boy Color link cable, or pair two instances of a link-capable emulator. Link play isn’t available in the browser version. Load this build on both and choose a profile on each. In **Game Setup**, press **Right** on the top row to highlight **Link 2P**, then **A** to open the role menu. You can play Solo with a cable connected. Choose **Host** on one and **Guest** on the other, then press **A** on each.

Both players start at puzzle 001 and race through the same sequence for **five minutes**. Each player can use their preferred colors, words, numbers or grayscale symbols. Duplicate placements are blocked. A solved puzzle advances you to the next one. When time runs out, the player with **more solved puzzles** wins. A tie goes to the higher box score. Equal scores and puzzle counts give a draw.

Correctly finish a 3×3 box to earn **10 points**. A highlight circles the box **twice clockwise**, and one bomb appears on your opponent’s board at the position of your final piece. After **two seconds**, the blast travels to both ends of that row and column. The locked tiles turn ash gray with cracked edges for **five seconds**. Their clues and entries stay in place, and you can keep playing elsewhere. When their usual appearance returns, you can edit them again. Each box awards points and sends a bomb only once per puzzle. Match scores appear on the results screen. Your solo save and records stay available after the race.

[Watch a box completion and bomb on both screens](verification/link/box-attack.gif)

### Sane and Insane

**Sane** blocks a move that would repeat a piece in a row, column or box. The last legal placement completes the puzzle.

**Insane** gives you **5:00** on each new or restarted Sudoku in Classic and Time Attack. The clock runs while you pick tiles and pauses in the pause menu. The opening round stays at full brightness. Insane accepts duplicates. Press **Select**, then **A**, to check the grid. The confirmation shows how many cells are still empty, and **B** returns to the board. A correct solution wins, and a correct grid also wins if the countdown runs out before you submit it. If you submit an incorrect grid, or the clock expires with a blank or incorrect tile, the game picks a challenge. **Block Run, Minesweeper and Prism Ski each have a one-in-three chance.** You can draw the same game twice in a row. Win the challenge to return to the same Sudoku grid.

**Block Run.** Clear **one line per unfinished or incorrect 3×3 box**, plus **one line for each earlier challenge cleared** in this Sudoku attempt. A box counts once whether it has one blank or several mistakes. For example, three unfinished boxes ask for three lines on the first run. Fix two boxes and the next Block Run asks for two lines, one for the remaining box and one for the previous clear.

In Block Run, move with **Left / Right**, rotate with **A / B**, soft-drop with **Down** or hard-drop with **Up**. Fill a horizontal row to clear a line. Clearing two rows with one piece counts as two lines. The opening straight piece fits the four-cell gap for one line and **105 points**. Only cleared lines advance the goal.

**Minesweeper.** Use the **D-pad** to move, **A** to reveal a square, and **B** to place or remove a flag. A number tells you how many of the eight neighboring squares contain mines. Four squares in one corner of the 9×9 field are already open. Use their clues to make your first move. Your counter starts at zero. Uncovering an empty square also opens nearby safe squares. Every newly revealed square in that cascade counts once.

The target is **3 safe squares per unfinished or incorrect box, plus 2 per earlier challenge cleared**, up to **36**. With all nine boxes unfinished, a first Minesweeper round asks for **27**. With three boxes left and one earlier clear, it asks for **11**. The counter shows the full cascade, even when it takes you past the target. [Opening minefield](verification/difficulty/mines-open.png) · [Completed minefield](verification/difficulty/mines-cleared.png)

**Prism Ski.** After a short **READY**, steer downhill with **Left / Right** to dodge the trees. Hold **Down** to tuck and ski at double speed. The goal is **50 meters per unfinished or incorrect 3×3 box, plus 25 meters per earlier challenge cleared**, up to **600 meters**. With all nine boxes unfinished, the first run is **450 m**. With one box left and one earlier win, it’s **75 m**. Reach the distance on the counter to earn another chance at Sudoku. [Watch a 450 m ski run](media/gameplay/insane-prism-ski.gif)

The first time you win a challenge, your grid returns with **2:00** to make corrections and submit. Each later win shortens the retry by 15 seconds, down to **0:45**. The lights dip every **20 seconds** during the first retry and every **15 seconds** during the second. Hitting a tree or a mine, topping out in Block Run, or leaving for the puzzle library ends the attempt. Leaving asks for a second press of **A** on **Level select** in the pause menu. Press **Select** in Game Setup to see your profile’s records: most challenges won in one Sudoku attempt and the lifetime total across all three games, puzzles solved, and how many puzzles have a Time Attack best.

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

Each of the 128 starting boards has exactly one solution. Controller tests in PyBoy cleared every board in Sane Classic, Insane Classic and Insane Time Attack. [Puzzle audit](verification/difficulty/puzzle-audit.json) · [Insane campaign results](verification/difficulty/insane-campaign.json) The native Pocket build passed both difficulty modes, all three win-back games, countdowns and save checks in a Pocket-aware SameBoy emulator. Physical Pocket play remains unverified. [Campaign results](verification/difficulty/campaign.json) · [Pocket results](verification/difficulty/pocket.json) · [Project and test guide](PrismSudoku/README.md)

## License and attribution

The original code and tools use [PolyForm Noncommercial 1.0.0](licenses/PolyForm-Noncommercial-1.0.0.md). The original artwork, puzzles, game text, screenshots and documentation use [CC BY-NC 4.0](licenses/CC-BY-NC-4.0.txt). The original author can be contacted through this repository for attribution. [License](LICENSE) · [Third-party notices](THIRD_PARTY_NOTICES.md)
