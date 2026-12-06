# Link cable playtest

The test boots two independent copies of the native ROM and connects SameBoy’s serial bit callbacks. The host and guest receive separate gamepad input. The assertions read the rendered LCDs for the box-border animation, countdown digits, edit locks, and both scorecards. A read-only tilemap probe follows the horizontal and vertical flame fronts to all four edges. Each console starts with a fresh save.

Both copies open Game Setup with Solo Play selected. The test holds Right to highlight Link 2P and measures zero serial clock edges before role confirmation. It then leaves one copy waiting as Host while the other enters and erases a Sudoku tile in Solo. Both copies return to Solo Play before the test deliberately connects them for a race. [Game Setup screen](choose-solo.png)

The host fills row 6, column 4 to finish the center box. The highlight circles the box clockwise twice while the guest sees a fuse on that same square. Flames travel along row 6 and column 4, leaving seventeen scorched gray squares. Numbers and symbols stay readable throughout the lock. The original colors return when the lock expires. [Captured race](box-attack.gif) · [Blast](blast.png) · [Scorched row and column](scorched.png) · [Match result](puzzles-win.png)

Use a C compiler, Git, Python with PyBoy and Pillow, a SameBoy source checkout, and a compatible boot ROM. The Game Boy Color test uses the open CGB bootstrap distributed by PyBoy.

```sh
git clone https://github.com/LIJI32/SameBoy.git sameboy
git -C sameboy checkout ea667ad79aa28409f034b1fd6da7304e1844750d
python tools/test_link_match.py PrismSudoku/build/Prism-Sudoku-v3.gbc \
  --sameboy sameboy --boot /path/to/pyboy/core/bootrom_cgb.bin --output /tmp/prism-link-gbc
```

The native `.pocket` file uses the Pocket-aware SameBoy fork. The open bootstrap for this test is the 256-byte PyBoy CGB bootstrap with its LCD-enable instruction adapted to the Pocket LCD register.

```sh
git clone https://github.com/JoseJX/SameBoy.git pocket-sameboy
git -C pocket-sameboy checkout 6f8c35c09cb9aaa48f4cb0a16e569f20402cfeb5
python - <<'PY'
from importlib import resources
from pathlib import Path
data = bytearray(resources.files("pyboy.core").joinpath("bootrom_cgb.bin").read_bytes())
assert len(data) == 256 and data[60:64] == bytes.fromhex("3e 91 e0 40")
data[61], data[63] = 0x89, 0x4e
Path("/tmp/prism-open-pocket.bin").write_bytes(data)
PY
python tools/test_link_match.py PrismSudoku/build/Prism-Sudoku-v3.pocket \
  --sameboy pocket-sameboy --boot /tmp/prism-open-pocket.bin --output /tmp/prism-link-pocket
```

Both native builds showed a fuse of 120 to 121 frames and a 301-frame edit lock, measured from the LCD at roughly 59.7 frames per second. The two eight-position laps were visible for 95 frames. The final box also completed both laps before the next puzzle appeared. They examine all 256 pixels on every scorched face, compare their colors against the emulator’s RGB555 gray ramp, and verify that every cell regains its original pixels. A second pair of explosions checks that a shared column stays scorched after the first row unlocks. The suite also covers a puzzle-count win, a box-score tiebreak, a draw, disconnect detection, and a new match after reconnecting. The reports include ROM hashes, emulator commits, and the observed frame counts. [Game Boy Color results](gbc.json) · [Pocket results](pocket.json)

The Game Boy Color and Pocket builds also played each other in emulation, with each taking a turn as host. Both pairings started at 5:00 and sent the bomb to the matching square. In a separate match, a grayscale player faced a player using Deuteranopia color words. Both recovered their previous solo puzzle, score and display preference after restarting. [Mixed-platform results](mixed-platforms.json) · [Profile results](mixed-profiles.json) · [Grayscale and word displays](mixed-lock.png)

A further pair of rematches covers the race options. The host picks Tide remixed. Both systems show the same remix of Tide 033, built from the session byte the host sent in the handshake, and solving it moves the host on to the matching remix of Tide 034. The choice is kept for the next rematch, where the host steps left past Dawn to Starter and both systems open the shipped S01. [Race options](race-options.png) · [Remixed race](race-remix.png) · [Starter race](race-starter.png)

The host is on the left in paired captures. In the JSON reports, cell 0 is the top-left square and cell 80 is the bottom-right square.
