"""Check repeatability, visual invariants and renderer timings on a local install."""

import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import re
import subprocess
import tempfile


def clicks(*points):
    return [arg for x, y in points for arg in ("--click", f"{x},{y}")]


START = ["OutE3.Odm", "--pos", "-9728,320,-11319", "--look", "180,0"]
SCENES = {
    "day": [*START, "--time", "12"],
    "night": [*START, "--time", "0"],
    "coast": ["OutE3.Odm", "--pos", "-9728,5400,-11319", "--look", "5,-20",
              "--fly", "--time", "12"],
    "shore": ["OutE3.Odm", "--pos", "-20323,160,-10112", "--look", "-90,-21",
              "--fly", "--time", "9"],
    "trunk": ["OutC3.Odm", "--pos", "-13575.7,338.408,-14684", "--look", "-17.43,0",
              "--time", "8"],
    "castle": ["CD1.Blv"],
    "hive": ["Hive.Blv"],
    "preset": ["OutE3.Odm", "--create"],
    "sheet": ["OutE3.Odm", "--sheet", "1"],
    "pack": ["OutE3.Odm", "--pack", "1"],
    "shop": ["OutE3.Odm", "--shop", "1"],
    "throne": ["OutD3.Odm", "--walk", "43"],
    "speaker": ["OutD3.Odm", "--walk", "43", *clicks((548, 69), (609, 52))],
    "tower": ["OutE3.Odm", "--pos", "-17727,1768,-14520", "--look", "5,0", "--time", "10"],
    "inn": ["OutE3.Odm", "--shop", "10"],
    "andover": ["OutE3.Odm", "--shop", "10", *clicks((519, 241))],
    "maria": ["OutE3.Odm", "--shop", "10", *clicks((589, 241))],
    "letter": ["OutE3.Odm", "--shop", "10", *clicks((519, 241), (555, 152))],
    "town": ["OutD3.Odm", "--look", "-120,0", "--time", "12"],
    "book": ["OutE3.Odm", "--book"],
    "camp": ["OutE3.Odm", "--rest", "--time", "12"],
    "notes": ["OutE3.Odm", *clicks((536, 275))],
    "title": ["--title"],
    "story": ["--title", *clicks((540, 30))],
    "creation": ["--title", *clicks((540, 30), (165, 450))],
    "new_game": ["--title", *clicks((540, 30), (540, 450))],
    "reset": ["--create", *clicks((55, 11), (540, 450))],
    "title_load": ["--title", *clicks((540, 92))],
    "game_menu": ["OutE3.Odm", *clicks((609, 429))],
    "options": ["OutE3.Odm", *clicks((609, 429), (350, 181), (400, 90))],
    "save_menu": ["OutE3.Odm", *clicks((609, 429), (115, 280))],
    "load_menu": ["OutE3.Odm", *clicks((609, 429), (321, 230))],
    "zoom": [*START, "--time", "12", *clicks((603, 50))],
    # Select the second weapon, buy, open the pack, equip, return and inspect.
    "gear": ["OutE3.Odm", "--shop", "1",
             *clicks((511, 95), (599, 427), (521, 430), (88, 32), (514, 401),
                     (417, 329), (526, 405), (48, 390), (230, 329))],
}
MAPS = ("OutE3.Odm", "OutC2.Odm", "CD1.Blv", "Hive.Blv")
TIMING = re.compile(r"(geometry|billboards|frame)\s*:\s*median ([.\d]+) ms, p95 ([.\d]+) ms")


def run(binary, args, profile=None):
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy",
               SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software")
    if profile is not None:
        # Keep the save lists deterministic, including the legacy working-directory slot.
        env.update(HOME=str(profile), LOCALAPPDATA=str(profile), XDG_DATA_HOME=str(profile),
                   STARHAVEN_GAME_DIR=str(Path(env["STARHAVEN_GAME_DIR"]).resolve()))
    result = subprocess.run([binary, *args, "--no-music", "--no-movies"], env=env, cwd=profile,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                            errors="replace", timeout=180)
    if result.returncode:
        raise SystemExit(result.stdout)
    return result.stdout


def capture(binary, args, path):
    run(binary, [*args, "--screenshot", path.resolve()], path.resolve().parent)
    data = path.read_bytes()
    path.unlink()
    header = b"P6\n640 480\n255\n"
    if not data.startswith(header) or len(data) != len(header) + 640 * 480 * 3:
        raise SystemExit(f"Invalid frame for {args}")
    return data[len(header):]


def crop(rgb, left, top, right, bottom):
    return b"".join(rgb[3 * (640*y + left):3 * (640*y + right)] for y in range(top, bottom))


def world(rgb):
    return crop(rgb, 8, 8, 468, 352)


def count_color(rgb, color):
    return sum(rgb[i:i+3] == color for i in range(0, len(rgb), 3))


def check_custom_party(binary, path, gate):
    # Spend one point before changing class. The class reset must refund it.
    route = [(540, 30), (165, 450), (55, 10), (592, 410), (62, 407)]
    for x in (24, 183, 341, 500):
        # Ten Might and two elective skills per seat.
        route += [(x, 178)] + [(592, 410)] * 10 + [(222, 410), (312, 410)]
    # The last ten points go to the Knight's Endurance.
    route += [(24, 225)] + [(592, 410)] * 10 + [(540, 450)]
    result = capture(binary, ["--title", *clicks(*route)], path)
    if sum(abs(a - b) for a, b in zip(gate, world(result))) > 3 * len(gate):
        raise SystemExit("A manually built party did not reach the morning gate")
    print("Custom class, shared points and elective skills reached the gate")


def screenshots(binary):
    images = {}
    hashes = {}
    with tempfile.TemporaryDirectory(prefix="starhaven-frames-") as directory:
        for name, args in SCENES.items():
            path = Path(directory) / f"{name}.ppm"
            rgb = capture(binary, args, path)
            if rgb != capture(binary, args, path):
                raise SystemExit(f"{name} changed between identical runs")
            images[name] = rgb
            hashes[name] = hashlib.sha256(rgb).hexdigest()
            print(f"{name:10}  {hashes[name][:12]}  repeatable", flush=True)
        path = Path(directory) / "route.ppm"
        # Master Wizard Eye should reveal actors, loot and event faces on
        # both maps. The final framebuffer expands RGB565 back to RGB888.
        eye = capture(binary, [*START, "--eye"], path)
        globe = capture(binary, [*START, "--eye", "--map"], path)
        for name, region in (("minimap", crop(eye, 468, 0, 640, 142)), ("globe", world(globe))):
            for color in ((206, 60, 49), (222, 203, 82), (107, 203, 222)):
                if not count_color(region, bytes(color)):
                    raise SystemExit(f"Wizard Eye marker {color} missing on {name}")
        print("Wizard Eye shows all three marker types on both maps")
        gate = world(capture(binary, [*START, "--time", "9"], path))
        opening = world(images["new_game"])
        if sum(abs(a - b) for a, b in zip(gate, opening)) > 3 * len(gate):
            raise SystemExit("New game differs from the 09:00 north-facing gate view")
        check_custom_party(binary, path, gate)
        routes = {
            "pack": ["--scale", "3", "--sheet", "1", *clicks((230, 329))],
            "sheet": ["--scale", "2", "--pack", "1", *clicks((41, 330))],
            "maria": ["--scale", "3", "--shop", "10", *clicks((516, 241), (610, 55))],
            "inn": ["--scale", "1", "--shop", "10", *clicks((516, 241), (514, 402))],
            "book": ["--scale", "1", *clicks((504, 429))],
            "game_menu": ["--scale", "3", *clicks((609, 429))],
            "options": ["--scale", "3", *clicks((609, 429), (350, 181))],
            "title_load": ["--title", "--scale", "3", *clicks((483, 72))],
            "title": ["--title", "--scale", "1", *clicks((617, 9))],
            "story": ["--title", "--scale", "3", *clicks((482, 9))],
            "creation": ["--title", "--scale", "1", *clicks((616, 53), (74, 434))],
            "new_game": ["--title", "--scale", "3", *clicks((540, 30), (566, 474))],
        }
        for name, args in routes.items():
            if capture(binary, ["OutE3.Odm", *args], path) != images[name]:
                raise SystemExit(f"Scaled mouse route to {name} differs from direct view")
        # Save to slot 2 in the disposable profile. A cancelled overwrite from a
        # different map must leave both ways of opening the party equivalent.
        save = clicks((609, 429), (116, 280), (86, 226), (304, 317))
        capture(binary, ["OutE3.Odm", *save], path)
        files = list(Path(directory).rglob("starhaven-2.save"))
        if len(files) != 1:
            raise SystemExit("Game menu did not write slot 2 in the temporary profile")
        original = files[0].read_bytes()
        capture(binary, ["CD1.Blv", *save, *clicks((286, 271))], path)
        if files[0].read_bytes() != original:
            raise SystemExit("Cancelling overwrite changed the save")
        title = capture(binary, ["--title", *clicks((540, 92), (130, 285), (382, 379))], path)
        resumed = capture(binary, ["CD1.Blv", *clicks((609, 429), (350, 230), (86, 226),
                                                      (304, 317))], path)
        if title != resumed or world(resumed) == world(images["castle"]):
            raise SystemExit("Title and in-game load did not return to the same party")
        print("Menu save, cancel overwrite and both load routes agree")
    if crop(images["day"], 468, 0, 640, 142) == crop(images["zoom"], 468, 0, 640, 142):
        raise SystemExit("Map zoom did not change the local map")
    for name in ("day", "night", "castle"):
        corner = crop(images[name], 468, 0, 640, 142)
        if any(count_color(corner, key) > 100 for key in (bytes((0, 255, 0)), bytes((255, 0, 0)))):
            raise SystemExit(f"Visible map mask in {name}")
    if not any(crop(images["camp"], 16, 26, 460, 134)):
        raise SystemExit("Missing camp landscape")
    # Each gold socket surrounds two six-pixel columns. Quick Start fills both.
    for offset in (0, 113, 226, 338):
        for x, channel in ((96 + offset, 1), (105 + offset, 2)):
            for y in range(382, 462):
                rgb = crop(images["new_game"], x, y, x + 1, y + 1)
                filled = rgb[channel] > 170 and rgb[channel] == max(rgb)
                if filled != (383 <= y < 461):
                    raise SystemExit(f"Misplaced party gauge at {x},{y}")
    for name in ("sheet", "pack", "inn", "andover", "maria"):
        if crop(images[name], 88, 377, 111, 466) != crop(images["day"], 88, 377, 111, 466):
            raise SystemExit(f"Missing party strip on {name}")
    if crop(images["letter"], 556, 355, 607, 370) == crop(images["inn"], 556, 355, 607, 370):
        raise SystemExit("The Letter did not change the displayed gold")
    # The north-facing wall at Goblinwatch is dark stone. A brown patch in
    # the mortar here is the ground showing through index-zero texels.
    stone = crop(images["tower"], 210, 192, 335, 299)
    if sum(r > b + 22 for r, b in zip(stone[::3], stone[2::3])) > 50:
        raise SystemExit("Terrain visible through the tower")
    if crop(images["gear"], 470, 8, 630, 343) == crop(images["pack"], 470, 8, 630, 343):
        raise SystemExit("Equipping a weapon did not change the portrait")
    if len(set(hashes.values())) != len(images):
        raise SystemExit("Different scenes produced identical frames")
    if sum(world(images["day"])) <= sum(world(images["night"])):
        raise SystemExit("Daylight should brighten the outdoor view")
    # At this saved position a single trunk used to cover the entire patch
    # with seven colors. Require visible landscape detail through the trunk.
    patch = crop(images["trunk"], 215, 60, 440, 220)
    if len(set(zip(patch[::3], patch[1::3], patch[2::3]))) < 100:
        raise SystemExit("Close tree obscures the Mire view")
    clear = count_color(world(images["castle"]), bytes((16, 16, 24)))
    if clear > 460 * 344 * 0.01:
        raise SystemExit(f"Castle view has {clear} clear-color pixels")
    if count_color(images["creation"][:640*23*3], bytes((0, 255, 0))):
        raise SystemExit("Green mask visible in the creation header")
    print(f"Castle clear-color pixels {clear} / {460*344}")
    return hashes


def benchmark(binary, frames):
    result = {}
    for name in MAPS:
        output = run(binary, [name, "--bench", str(frames)])
        stages = {stage: {"median": float(median), "p95": float(p95)}
                  for stage, median, p95 in TIMING.findall(output)}
        if set(stages) != {"geometry", "billboards", "frame"}:
            raise SystemExit(f"Missing timings for {name}\n{output}")
        result[name] = stages
        frame = stages["frame"]
        print(f"{name:10}  median {frame['median']:.2f} ms  p95 {frame['p95']:.2f} ms")
    return result


def compare(current, baseline, tolerance):
    errors = []
    if current["frames"] != baseline["frames"]:
        errors.append("Benchmark frame counts differ")
    for name, digest in current["images"].items():
        if digest != baseline["images"].get(name):
            errors.append(f"{name} image changed")
    for name, stages in current["timings"].items():
        for metric, value in stages["frame"].items():
            previous = baseline["timings"][name]["frame"][metric]
            if value > previous * (1 + tolerance / 100):
                errors.append(f"{name} {metric} rose from {previous:.2f} to {value:.2f} ms")
    if errors:
        raise SystemExit("\n".join(errors))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--frames", type=int, default=120, help="frames per benchmark, 0 skips timings")
    parser.add_argument("--max-regression", type=float, default=25, help="allowed frame time increase in percent")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--record", type=Path, help="write hashes and stage timings as JSON")
    mode.add_argument("--compare", type=Path, help="check hashes and frame times against a record")
    args = parser.parse_args()
    if not os.environ.get("STARHAVEN_GAME_DIR"):
        parser.error("Set STARHAVEN_GAME_DIR to your game installation")
    if args.frames < 0 or not math.isfinite(args.max_regression) or args.max_regression < 0:
        parser.error("Use nonnegative frame counts and a finite nonnegative tolerance")
    binary = args.binary.resolve()
    result = {"frames": args.frames, "images": screenshots(binary),
              "timings": benchmark(binary, args.frames) if args.frames else {}}
    if args.record:
        args.record.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    elif args.compare:
        compare(result, json.loads(args.compare.read_text(encoding="utf-8")), args.max_regression)
        print("Matched baseline")


if __name__ == "__main__":
    main()
