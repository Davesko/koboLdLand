#!/usr/bin/env python3
"""Képernyőképek a saját gépen: python3 tools/preview/preview.py [célmappa]

A játék igazi rajzoló kódját fordítja le egy szoftveres 3D-pótlékkal, és PNG
képeket ment. BlocksDS nem kell hozzá, de Pillow és egy C fordító igen.
"""
import glob
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
BUILD = os.path.join(ROOT, "build", "preview")
OUT = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else BUILD
os.makedirs(BUILD, exist_ok=True)
os.makedirs(OUT, exist_ok=True)

for name in ("atlas", "uisheet", "casino_cards", "casino_signs"):  # Amit a játéknál a grit készít
    image = Image.open(os.path.join(ROOT, "graphics", name + ".png"))
    colors = (image.getpalette() + [0] * 768)[:768]
    entries = [colors[i] >> 3 | colors[i + 1] >> 3 << 5 | colors[i + 2] >> 3 << 10 for i in range(0, 768, 3)]
    with open(os.path.join(BUILD, name + ".h"), "w") as f:
        f.write(f"#define {name}PalLen 512\n")
        f.write(f"static const unsigned short {name}Pal[256] = {{{','.join(map(str, entries))}}};\n")
        f.write(f"static const unsigned char {name}Bitmap[] = {{{','.join(map(str, image.getdata()))}}};\n")

SOURCES = "gfx kobold kobold_head breeds emote packs effects grip weapons look gear paint loot parts trades content stats rng craft skills combat fx ui menu_style".split()
SCREENS = [] if os.environ.get("CSAK_KOBOLD") else "arena_creator paint_ui bag market shops pets net_party knacks knack_show air elements traits grudge lore agenda vows fates fate_table fates_ui repute boons boon_data tips wire carry den events feats talents search quest_game quest_draw quest_props quest_props.twl quest_guide grades powers tame tame_data tavern tricks craft_net hall_gate nodes camps trial corpses sets drop_table bestiary maps ink maps_host lug stack orders renown duties pals pocket hall boss delve delve_plan doors delve_draw delve_ui delve_text.twl mini_draw journal regions world camera world_draw bridges bridge_draw landmarks trims wilds creature ground floor_draw live_draw hall_draw mafia mafia_ties mafia_ui rovers.twl rovers_door rover_ties rover_text.twl rovers_ui.twl jobs jobs_ui errands wages choice den_ui tavern_ui names casino casino_door casino_ui.twl casino_felt casino_draw.twl roulette blackjack poker slots happen_ui flock town town_talk.twl guide sing sing_draw hero beasts ride panel chart craft_panel craft_work tree_panel skill_text minimap map_pins route footing trail chest craft_game folk nameplate baked fauna critters flora drawing land plan shape ways roads rests signs slope arrive prefs stash sell_page relics marks wayhouse list load glide herds prowl overlay banner feed target quest_ink story_game prizes waves quests daily hall_id dialog dialog_text.twl".split()
have = SOURCES + SCREENS
program = os.path.join(BUILD, "preview")
FLAGS = ["-std=gnu11", "-g", "-O1", "-Wall", "-fsanitize=address,undefined", "-I" + HERE, "-I" + BUILD,
         "-I" + os.path.join(ROOT, "source"), "-I" + os.path.join(ROOT, "content")]


def compile_one(path):  # Egyszerre több fájl fordul, így pár másodperc az egész
    out = os.path.join(BUILD, os.path.basename(path)[:-2] + ".o")
    return out, subprocess.run(["cc", *FLAGS, "-c", path, "-o", out]).returncode


paths = [os.path.join(HERE, s) for s in ("preview.c", "scenes.c", "gl.c")] + [os.path.join(ROOT, "source", s + ".c") for s in have]
with ThreadPoolExecutor(max(2, (os.cpu_count() or 4) - 2)) as pool:
    results = list(pool.map(compile_one, paths))
if any(code for _, code in results) or subprocess.run(["cc", *FLAGS, "-o", program, *[o for o, _ in results], "-lm"]).returncode:
    sys.exit("Nem fordul le")
for old in glob.glob(os.path.join(BUILD, "*.ppm")):
    os.remove(old)
subprocess.run([program, BUILD], check=True)
for path in sorted(glob.glob(os.path.join(BUILD, "*.ppm"))):
    target = os.path.join(OUT, os.path.basename(path)[:-4] + ".png")
    Image.open(path).save(target)
    print(target)
