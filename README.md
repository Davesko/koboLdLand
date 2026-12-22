# koboLdLand

Közösen fejlesztett Nintendo DS játék. Mindenki a saját gépén, a saját
Claude-jával dolgozik, a közös munka itt, a GitHubon találkozik.

Most a hálózati próba van benne: legfeljebb három konzolon három négyzet mozog,
és mindenki látja a többieket. Egyedül is elindul.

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

## A közös játék tesztelése

Mindenkinél **ugyanabból a buildből** származó `.nds` legyen.

1. Indítsátok el mindhárom gépen. Fent a `DSi mod` feliratnak kell látszania.
   Ha `DS mod` van ott, a konzol nem DSi módban futtatja a játékot.
2. Az egyik gépen **X** (közös játék indítása), a másik kettőn **Y**, majd ha
   megjelent a gazda neve, **A**.
3. Mozogjatok mindhárman. Mindenkinél mindhárom négyzetnek mozognia kell.
4. Hagyjátok futni 10 percig, és írjátok fel a gazda képernyőjéről az időt, a
   kieséseket, a `/mp` értékeket (jó esetben 60 körül) és a leghosszabb szünetet.
5. Kapcsoljátok ki az egyik csatlakozót, várjatok 5 másodpercet, majd
   csatlakozzatok vissza. A többieknek közben zavartalanul kell játszaniuk.
6. Kapcsoljátok ki a gazdát. A többiek kb. 3 másodperc múlva a „megszakadt”
   feliratot látják, és egyedül folytathatják.

Ha DSi módban nem megy, próbáljátok ki DS módban is: ebből kiderül, hogy a
rádióval vagy a kóddal van-e a baj.

## Mappák

| Mappa | Tartalom |
| --- | --- |
| `source/` | C kód |
| `content/` | Játékadatok: kasztok, tárgyak, mobok ([leírás](content/README.md)) |
| `tests/` | A játékszabályok tesztje (`make test`) |
| `graphics/` | PNG képek és `.grit` beállításaik |
| `audio/` | Zene és hangeffektek |
| `data/` | Egyéb bináris adatok (`.bin`) |

A `Makefile` és az `icon.gif` a BlocksDS CC0 licencű sablonjából származik.

### Közös szabálypróba (2-es protokoll)

A hálózati próba mindhárom gépén azonos új ROM kell. A menü kezelése változatlan.
A játékban A üti a közös Nyálkát távolságtól függetlenül, Y kapcsolja a sárga
petjelzőt. A gazda X gombja két tesztzóna között vált és új ellenfelet indít.
A számok a felső képernyőn látszanak. Ellenőrizzétek, hogy mindhárom gépen
azonos a HP, három ölésnél megáll a küldetésszámláló, a loot különbözhet.
A loot utolsó tárgyának alapazonosítója a # után jelenik meg.

A név a konzolból képzett tesztnév, a kaszt Harcos. A zónák ugyanazt a
képernyőteret használják. A jutalom csak a kapcsolat idejére szól, kiesés
után a menüből lehet visszalépni, a számlálók újraindulnak. Nincs SD-mentés.
A make test a gazda szabályait vizsgálja, a rádiót külön kell mérni.
