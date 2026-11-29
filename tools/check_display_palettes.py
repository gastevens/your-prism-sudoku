"""Compare the nine swatch fills in actual PyBoy captures under CVD simulation.

Run after test_accessibility.py. The full-severity linear-RGB matrices are from
Machado, Oliveira and Fernandes (2009), supplementary Table 1. CIE76 distances
compare the fills; word, number and symbol rendering are checked in test_accessibility.py.
"""
from argparse import ArgumentParser
from itertools import combinations
import json
from math import dist
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCE = "https://www.inf.ufrgs.br/~oliveira/pubs_files/CVD_Simulation/CVD_Simulation.html"
MATRICES = {
    "deuteranopia": ((0.367322, 0.860646, -0.227968), (0.280085, 0.672501, 0.047413), (-0.011820, 0.042940, 0.968881)),
    "protanopia": ((0.152286, 1.052583, -0.204868), (0.114503, 0.786281, 0.099216), (-0.003882, -0.048116, 1.051998)),
    "tritanopia": ((1.255528, -0.076749, -0.178779), (-0.078411, 0.930809, 0.147602), (0.004733, 0.691367, 0.303900)),
}
RGB_TO_XYZ = (
    (0.4124564, 0.3575761, 0.1804375),
    (0.2126729, 0.7151522, 0.0721750),
    (0.0193339, 0.1191920, 0.9503041),
)


def swatches(frame):
    with Image.open(frame) as image:
        if image.size != (160, 144):
            raise ValueError(f"Expected a native game screen: {frame}")
        pixels = image.convert("RGB")
        # The right edge of each swatch stays clear of words, digits, and symbols.
        return [pixels.getpixel((159, row * 16 + 7)) for row in range(9)]


def multiply(matrix, vector):
    return [sum(a*b for a, b in zip(row, vector)) for row in matrix]


def linear(value):
    value /= 255
    return value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4


def lab_component(value):
    return value ** (1/3) if value > (6/29)**3 else (841/108)*value + 4/29


def simulated_lab(rgb, matrix):
    simulated = multiply(matrix, [linear(c) for c in rgb])
    x, y, z = multiply(RGB_TO_XYZ, [min(1, max(0, c)) for c in simulated])
    fx, fy, fz = map(lab_component, (x / 0.95047, y, z / 1.08883))
    return (116*fy - 16, 500*(fx-fy), 200*(fy-fz))


def closest(fills, matrix):
    labs = [simulated_lab(fill, matrix) for fill in fills]
    distance, i, j = min((dist(labs[i], labs[j]), i, j) for i, j in combinations(range(9), 2))
    return {"pieces": [i+1, j+1], "delta_e76": round(distance, 1)}


def main():
    args = ArgumentParser(description=__doc__)
    args.add_argument("--frames", type=Path, default=ROOT/"verification/accessibility")
    args.add_argument("--original", type=Path, default=ROOT/"verification/v2/colors-board.png")
    args.add_argument("--output", type=Path)
    options = args.parse_args()
    originals = swatches(options.original)
    report = {"source": SOURCE, "simulation_severity": 1.0, "closest_pair_per_display": {}}
    for name, matrix in MATRICES.items():
        old = closest(originals, matrix)
        new = closest(swatches(options.frames / f"{name}.png"), matrix)
        if new["delta_e76"] <= old["delta_e76"]:
            raise AssertionError(f"{name}: closest swatch pair did not gain separation")
        report["closest_pair_per_display"][name] = {"original": old, "preset": new}
    result = json.dumps(report, indent=2) + "\n"
    if options.output:
        options.output.write_text(result)
    print(result, end="")


if __name__ == "__main__":
    main()
