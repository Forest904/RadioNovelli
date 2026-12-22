"""Generate local EQ measurements and one response plot per preset."""
import argparse
import csv
import math
from pathlib import Path
import subprocess

NAMES = ("Naturale", "Bassi profondi", "Voce e parlato", "Pop", "Rock",
         "Classica", "Jazz", "Alti brillanti", "Ascolto serale")


def rows(path):
    with path.open(encoding="utf-8") as file:
        data = list(csv.DictReader(file))
    if len(data) != 2 * len(NAMES) * 66:
        raise ValueError(f"Incomplete measurement {path}")
    return data


def series(data, rate, preset):
    return sorted((int(r["hz"]), float(r["db"]), float(r["target_db"]))
                  for r in data if int(r["rate"]) == rate and int(r["id"]) == preset)


def plot(name, traces):
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" width="800" height="420">',
           '<rect width="100%" height="100%" fill="white"/>',
           f'<text x="40" y="28" font-size="20">{name} · risposta PCM (dB)</text>']
    for db in range(-15, 4, 3):
        y = 100 - 15 * db
        svg.append(f'<path d="M56 {y}h704" stroke="#ddd"/><text x="22" y="{y}">{db}</text>')
    for hz in (20, 80, 250, 1000, 4000, 10000, 20000):
        x = 56 + 230 * math.log10(hz / 20)
        svg.append(f'<text x="{x}" y="350" text-anchor="middle">{hz} Hz</text>')
    for i, (label, color, points) in enumerate(traces):
        xy = " ".join(f"{56+230*math.log10(f/20):.2f},{100-15*g:.2f}" for f, g, _ in points)
        svg.append(f'<polyline points="{xy}" stroke="{color}" stroke-width="2" fill="none"/>')
        svg.append(f'<text x="{55+i*180}" y="394" fill="{color}">{label}</text>')
    return "\n".join(svg + ["</svg>"])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--baseline", type=Path)
    parser.add_argument("--input", choices=["full", "web", "disc"], default="full")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    path = args.output / "response.csv"
    with path.open("wb") as file:
        subprocess.run([args.binary.resolve(), str(["full", "web", "disc"].index(args.input))], stdout=file, check=True)
    data = rows(path)
    old = rows(args.baseline) if args.baseline else None
    with (args.output / "summary.csv").open("w", newline="") as file:
        report = csv.writer(file)
        report.writerow(["preset", "rate", "max_error_db", "max_delta_baseline_db"])
        for i, name in enumerate(NAMES):
            traces = []
            for rate, color in [(44100, "#035886"), (48000, "#b33919")]:
                points = series(data, rate, i)
                if len(points) != 66:
                    raise ValueError(name)
                error = max(abs(g-t) for _, g, t in points)
                delta = ""
                if old:
                    previous = series(old, rate, i)
                    if [p[0] for p in points] != [p[0] for p in previous]:
                        raise ValueError("Mismatched frequency grid")
                    delta = max(abs(a[1]-b[1]) for a, b in zip(points, previous))
                    traces.append((f"Prima {rate}", "#888" if rate == 44100 else "#b39265", previous))
                traces.append((f"EQ {rate}", color, points))
                report.writerow([name, rate, error, delta])
            (args.output / f"preset-{i}.svg").write_text(plot(f"{name} · {args.input}", traces), encoding="utf-8")


if __name__ == "__main__":
    main()
