# koboLdLand – közös szabályok minden Claude-nak

Nintendo DS homebrew játék C-ben, BlocksDS-szel (libnds). Többen fejlesztik
egyszerre, mindenki a saját Claude-jával. A `main` ág a közös, mindig
lefordítható állapot. A felhasználóval az ő nyelvén beszélj.

**Mit építünk:** a `JATEKTERV.md`-ben van. Új funkció előtt olvasd el, és ha a
csapat eltér tőle, a tervet is frissítsd ugyanabban a pull requestben. Szöveg,
szereplő, helyszín vagy grafika előtt olvasd el a `vilag/VILAG.md`-t is.

## Munkamenet

1. **Kezdés:** `git status`, majd `git fetch --prune`. Ha van nem commitolt
   munka, azt ne dobd el, kérdezz rá. Tiszta állapotnál: `git switch main`,
   `git pull --ff-only`.
2. **Ki min dolgozik:** nézd meg a távoli ágakat (`git branch -r --no-merged
   origin/main`). Ha valaki ugyanahhoz a részhez nyúl, szólj a felhasználónak,
   mielőtt elkezded.
3. **Saját ág feladatonként:** `nev/rovid-leiras` (például `anna/ellenfelek`).
   Az első commit után rögtön pushold, hogy a többiek lássák.
4. **Kis lépések:** gyakori, kicsi commitok, magyar üzenettel. A feladat ágára
   külön kérés nélkül commitolhatsz és pusholhatsz.
5. **Frissítés:** push előtt `git fetch`, majd `git merge origin/main`.
   Konfliktusnál mindkét fél szándékát tartsd meg. Ha nem egyértelmű, kérdezz.
6. **Befejezés:** pull request a `main`-re. Ha nincs `gh`, add meg a
   felhasználónak a push kimenetében kapott linket. Merge csak zöld Build után
   és a felhasználó jóváhagyásával.

Tilos: közvetlen push a `main`-re, force push, más ágának módosítása vagy
törlése kérés nélkül.

## Build

- `make` → `koboldland.nds`; `make clean` takarít.
- `make test` a játékszabályokat teszteli a saját gépen, BlocksDS nélkül.
  Futtasd, ha a `content/`, `stats`, `loot`, `combat`, `skills` vagy
  `rng` változik.
- Ha nincs helyi BlocksDS, a GitHub Actions fordít minden pull requestnél, és a
  ROM onnan letölthető. Ilyenkor ne állítsd, hogy lefordul, amíg a Build nem zöld.
- A SDK verziója a `.github/workflows/build.yml`-ben rögzített (v2.0.2).
  Frissítése külön pull request.
- libnds API-t ne emlékezetből írj: nézd meg a fejlécfájlt vagy a
  https://blocksds.skylyrac.net/ dokumentációját.

## Kód

- `source/main.c`: csak inicializálás és fő ciklus. Új funkció új
  `modul.c` + `modul.h` párba kerül, így kevesebb a konfliktus.
- Modulonként `modul_init`, `modul_update`, `modul_draw` függvények.
- A fő ciklusban `cothread_yield_irq(IRQ_VBLANK)` kell, nem
  `swiWaitForVBlank()`, mert a wifi saját szálon fut.
- Hálózathoz csak a `net` modul nyúl. Ha egy csomag felépítése változik, növeld
  a `NET_PROTOCOL_VERSION` értékét.
- Gombokat csak az `input` modul olvas (`scanKeys` képkockánként egyszer).
- A Makefile a `source/` alatti `.c` fájlokat magától megtalálja.
- Grafika: `graphics/nev.png` + `graphics/nev.grit`. Hang: `audio/`.
  Generált fájl nem kerül a repóba.

## Hardverkorlátok

- Két 256×192-es képernyő, 60 képkocka/mp. Csak az alsó érintős.
- Célgép: DSi mód, 16 MB fő memória (DS módban csak 4 MB), 656 KB VRAM.
- Kb. 2048 háromszög képkockánként, 3D teljes sebességgel csak az egyik képernyőn.
- Nincs lebegőpontos egység: játéklogikában egész vagy fixpontos számolás.

## Jogtisztaság

Csak saját vagy szabad licencű grafika és hang. Kereskedelmi játék ROM-ja vagy
abból kinyert anyag nem kerülhet a repóba. Külső anyagnál a forrást és a
licencet írd mellé egy `.txt` fájlba.
