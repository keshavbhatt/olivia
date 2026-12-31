#!/usr/bin/env python3
"""Pictures of the app for the stores, 1920 x 1080, with music that does not exist.

    scripts/store/grabs.py              # all of them, into dist/screenshots/store
    scripts/store/grabs.py 02 04        # those whose names start so

The app is the one scripts/dev-build.sh made. It runs unseen and silent, in a profile of its own under
build/store, and asks a catalogue on this computer.
"""
import json
import os
import shutil
import sqlite3
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter

import make_sleeves
import make_sound
from sample_music import BY_TITLE, SONGS, album_id, seed, seed_queue
from stand_in import serve

REPO = Path(__file__).resolve().parents[2]
WORK = REPO / "build/store"
OUT = REPO / "dist/screenshots/store"
PROFILE = "store"
AT_ONCE = 4

# name: the song that plays, the second it is at, settings, what the app is told to open
SHOTS = {
    "01-now-playing": ("After the Fair", 40, {}, {"PRESS": "nowPlayingButton"}),
    "02-home": ("Glass Harbour", 71, {}, {"OPEN": "0"}),
    "03-search": ("Marigold", 48, {}, {"SEARCH": "asha rowe"}),
    "04-small-player": None,
    "05-album": ("After the Fair", 66, {}, {"PAGE": f"album {album_id(10)}"}),
    "06-playlists": ("Fernlight", 102, {}, {"OPEN": "3"}),
    "07-full-screen": ("Slow Orbit", 95, {}, {"PRESS": "nowPlayingButton,openFullScreen", "SETTLE": "8500"}),
    "08-moods": ("Monsoon Radio", 83, {}, {"PAGE": "browse 2"}),
    "09-recap": ("Half Past Violet", 77, {}, {"OPEN": "7"}),
    "10-light": ("Paper Suns", 58, {"appearance/theme": "light"}, {"OPEN": "2"}),
}
# The small player in three of its forms: settings and where it stands on the desktop.
SMALL = [
    ("Slow Orbit", 95, {}, (.18, .5)),
    ("After the Fair", 40, {"small/lyrics": "true"}, (.5, .5)),
    ("Marigold", 48, {"small/upNext": "true"}, (.82, .5)),
]
SETTINGS = {"appearance/coverColours": "true", "player/startsPlaying": "true", "player/skipsOther": "false",
            "player/visualizer": "mirror", "player/lyrics": "true", "player/volume": "72", "desktop/tellsSongs": "false",
            "desktop/toldOfTray": "true", "files/look": "false", "app/starts": "1"}


def screen():
    """What the app takes for the screen: 1920 x 1080."""
    file = WORK / "screen.json"
    if not file.exists():
        file.write_text(json.dumps({"screens": [{"name": "store", "x": 0, "y": 0, "width": 1920, "height": 1080, "logicalDpi": 96, "dpr": 1}]}))
    return file


def run(home, address, size, wanted, picture):
    """The app once, in the profile under `home`."""
    env = {k: v for k, v in os.environ.items() if not k.startswith(("OLIVIA_", "SNAP"))}
    env |= {"LC_ALL": "en_US.UTF-8", "QT_QPA_PLATFORM": f"offscreen:configfile={screen()}", "QT_SCALE_FACTOR": "1.25", "DBUS_SESSION_BUS_ADDRESS": "disabled:",
            "XDG_CONFIG_HOME": f"{home}/config", "XDG_DATA_HOME": f"{home}/data", "XDG_CACHE_HOME": f"{home}/cache",
            "OLIVIA_DEBUG_CATALOGUE": f"{address}/", "OLIVIA_DEBUG_AUDIO": "null", "OLIVIA_DEBUG_SUPPORTER": "0",
            "OLIVIA_DEBUG_WINDOW_SIZE": size, "OLIVIA_DEBUG_GRAB": str(picture)}
    env |= {f"OLIVIA_DEBUG_{name}": value for name, value in wanted.items()}
    done = subprocess.run([REPO / "scripts/dev-run.sh", "--", "--profile", f"{PROFILE}-{Path(home).name}"], env=env, timeout=60,
                          stdin=subprocess.DEVNULL, capture_output=True, text=True)
    if not Path(picture).exists():
        raise SystemExit(f"no picture: {picture}, exit {done.returncode}\n{done.stdout[-800:]}{done.stderr[-2000:]}")
    (WORK / f"{Path(picture).stem}.log").write_text(done.stdout + done.stderr)
    for line in done.stderr.splitlines():
        if "fault" in line:
            print(f"{Path(picture).stem}: {line}")


def write_settings(home, more):
    groups = {}
    for key, value in (SETTINGS | more).items():
        group, name = key.split("/")
        groups.setdefault(group, []).append(f"{name}={value}")
    file = Path(home, "config/ktechpit", f"olivia-{PROFILE}-{Path(home).name}.conf")
    file.parent.mkdir(parents=True, exist_ok=True)
    file.write_text("\n".join(f"[{group}]\n" + "\n".join(lines) + "\n" for group, lines in groups.items()))


def make_profile(address):
    """A profile whose library is full, which every picture starts from."""
    base = WORK / "base"
    shutil.rmtree(base, ignore_errors=True)
    write_settings(base, {})
    data = base / "data/ktechpit" / f"olivia-{PROFILE}-base"
    # Every song is there already, so what fetches songs only has to be in its place.
    engine = data / "engine/engine"
    engine.parent.mkdir(parents=True)
    engine.write_text("#!/bin/sh\nexit 1\n")
    engine.chmod(0o755)
    (data / "engine/version").write_text("2026.12.01\n")
    run(base, address, "1024x700", {"SETTLE": "500"}, WORK / "first.png")
    library = data / "library.db"
    with sqlite3.connect(library) as db:
        seed(db, lambda artist: f"{address}/sleeve/{artist}.jpg")
    db.close()
    [cache] = {path for path in base.glob("cache/*/*") if path.is_dir()}
    heard = cache / "heard"
    heard.mkdir(exist_ok=True)
    make_sound.write(WORK / "sound.wav")
    for song in SONGS:
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-stream_loop", "-1", "-i", WORK / "sound.wav", "-t", str(song.seconds), "-c:a", "libopus",
                        "-b:a", "32k", heard / f"{song.id}.best.mka"], check=True) if song.title in PLAYED else os.link(filler(), heard / f"{song.id}.best.mka")
    return base


def filler():
    file = WORK / "short.mka"
    if not file.exists():
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", WORK / "sound.wav", "-t", "8", "-c:a", "libopus", file], check=True)
    return file


PLAYED = {shot[0] for shot in SHOTS.values() if shot} | {small[0] for small in SMALL}


def one(base, address, name, shot, size="1536x864", picture=None):
    title, second, settings, wanted = shot
    home = WORK / name
    shutil.rmtree(home, ignore_errors=True)
    shutil.copytree(base, home)
    for folder in [path for path in home.glob("*/*/*-base") if path.is_dir()]:
        folder.rename(folder.with_name(f"olivia-{PROFILE}-{name}"))
    write_settings(home, settings)
    [library] = home.glob("data/**/library.db")
    with sqlite3.connect(library) as db:
        seed_queue(db, BY_TITLE[title], second)
    db.close()
    run(home, address, size, {"SETTLE": "6500"} | wanted, picture or OUT / f"{name}.png")
    shutil.rmtree(home)


def desktop(windows):
    """The small players side by side over a wallpaper made of the sleeve of the one in the middle."""
    wall = Image.open(WORK / "sleeves/12.jpg").resize((1920, 1920)).crop((0, 330, 1920, 1410)).filter(ImageFilter.GaussianBlur(24))
    wall = Image.blend(wall, Image.new("RGB", wall.size, "#100A28"), .25)
    for (_, _, _, (x, y)), file in zip(SMALL, windows):
        window = Image.open(file).convert("RGBA")
        left, top = round(1920 * x - window.width / 2), round(1080 * y - window.height / 2)
        mask = Image.new("L", window.size, 0)
        ImageDraw.Draw(mask).rounded_rectangle((0, 0, window.width - 1, window.height - 1), 15, fill=255)
        mask = ImageChops.multiply(mask, window.getchannel("A"))
        shade = Image.new("L", wall.size, 0)
        shade.paste(mask.point(lambda v: v * 150 // 255), (left, top + 20))
        wall.paste(Image.new("RGB", wall.size, "#000"), mask=shade.filter(ImageFilter.GaussianBlur(26)))
        wall.paste(window.convert("RGB"), (left, top), mask)
    wall.save(OUT / "04-small-player.png")


def main():
    wanted = [name for name in SHOTS if not sys.argv[1:] or name.startswith(tuple(sys.argv[1:]))]
    WORK.mkdir(parents=True, exist_ok=True)
    OUT.mkdir(parents=True, exist_ok=True)
    make_sleeves.draw(WORK / "sleeves")
    address = serve(WORK / "sleeves")
    base = make_profile(address)
    with ThreadPoolExecutor(AT_ONCE) as pool:
        jobs = [pool.submit(one, base, address, name, SHOTS[name]) for name in wanted if SHOTS[name]]
        small = [WORK / f"small-{i}.png" for i in range(len(SMALL))]
        if "04-small-player" in wanted:
            jobs += [pool.submit(one, base, address, f"small-{i}", (title, second, settings | {"small/rests": "false"}, {"PRESS": "smallPlayerButton"}), picture=small[i])
                     for i, (title, second, settings, _) in enumerate(SMALL)]
        for job in jobs:
            job.result()
    if "04-small-player" in wanted:
        desktop(small)


if __name__ == "__main__":
    main()
