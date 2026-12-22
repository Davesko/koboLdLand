# koboLdLand

Közösen fejlesztett Nintendo DS játék. Mindenki a saját gépén, a saját
Claude-jával dolgozik, a közös munka itt, a GitHubon találkozik.

Most egy induló váz van benne: az alsó képernyőn egy négyzet mozog az
iránygombokkal vagy érintéssel, a felsőn a pozíciója látszik.

Hogy mit építünk, és milyen sorrendben: [JATEKTERV.md](JATEKTERV.md).

## Csatlakozás

1. Fogadd el a GitHub-meghívót.
2. Klónozd a repót GitHub Desktoppal (**File → Clone repository**).
   Szóköz nélküli útvonalra tedd, mert a build a szóközt nem bírja.
3. Nyisd meg a mappát a Claude Code-ban. A közös szabályokat a `CLAUDE.md`-ből
   magától beolvassa.
4. Mondd meg neki, mit szeretnél, például: „Csinálj ellenfeleket, akik
   követik a játékost.”

## Hogyan dolgozunk együtt

- Minden feladat saját ágon készül, és pull requesttel kerül a `main`-be.
- A változás akkor jut el a többiekhez, amikor feltöltöd, náluk pedig akkor
  jelenik meg, amikor letöltik. Nem betűnként élő, mint a Google Docs, ezért
  érdemes kicsi lépésekben dolgozni és gyakran feltölteni.
- Ötletek és hibák: a GitHub **Issues** fülén. Amin dolgozol, azt rendeld
  magadhoz.

## Kipróbálás

Fordító nélkül is megy: az **Actions** fülön nyisd meg a legfrissebb zöld
buildet, töltsd le a `koboldland` csomagot, és nyisd meg a benne lévő `.nds`
fájlt egy DS-emulátorban (például melonDS).

Helyi fordításhoz telepítsd a [BlocksDS](https://blocksds.skylyrac.net/docs/setup/)
v2.0.2-t, majd futtasd a `make` parancsot.

## Mappák

| Mappa | Tartalom |
| --- | --- |
| `source/` | C kód |
| `vilag/` | A világ és a demo története |
| `content/` | Játékadatok: kasztok, tárgyak, mobok ([leírás](content/README.md)) |
| `tests/` | A játékszabályok tesztje (`make test`) |
| `graphics/` | PNG képek és `.grit` beállításaik |
| `audio/` | Zene és hangeffektek |
| `data/` | Egyéb bináris adatok (`.bin`) |

A `Makefile` és az `icon.gif` a BlocksDS CC0 licencű sablonjából származik.
