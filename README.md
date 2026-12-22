# koboLdLand

Közösen fejlesztett Nintendo DS játék. Mindenki a saját gépén, a saját
Claude-jával dolgozik, a közös munka itt, a GitHubon találkozik.

A tesztarénában egyedül vagy három konzolon próbálható ki a hat kaszt.
Induláskor állítsd be a koboldot, majd A-val lépj a főmenübe.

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
3. Mozogjatok mindhárman. Mindenkinél mindhárom koboldnak mozognia kell.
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
| `vilag/` | A világ és a demo története |
| `content/` | Játékadatok: kasztok, tárgyak, mobok ([leírás](content/README.md)) |
| `tests/` | A játékszabályok tesztje (`make test`) |
| `graphics/` | PNG képek és `.grit` beállításaik |
| `audio/` | Zene és hangeffektek |
| `data/` | Egyéb bináris adatok (`.bin`) |

A `Makefile` és az `icon.gif` a BlocksDS CC0 licencű sablonjából származik.

### Koboldkészítő és aréna (3-as protokoll)

Fel/le léptet a sorok között, bal/jobb vált. A főmenüben B-vel újra
szerkeszthető a karakter. A választás a program bezárásáig marad meg.
A három fajta, hat bőrszín, három haj és négy köpeny 216 külsőt ad.
Az aréna saját pixelrajzot használ. A 3D világ külön próba, egyedül: a főmenüből
SELECT indítja, START lép vissza.

| Kaszt | Fegyver | Kombóötlet |
| --- | --- | --- |
| Harcos | Kard, balta | Y kábítás után X erős csapás |
| Vadász | Íj, tőr | L csapda után R nyílzápor |
| Mágus | Bot, pálca | Y lassítását az R meteor többletsebzéssé alakítja |
| Sámán | Bot, buzogány | L csapatvédelem, Y a közelben legrosszabb állapotú társat gyógyítja |
| Árnyékpenge | Kard, tőr | X mérgezés, Y kábítás, R kivégzés a maradék méregidőből |
| Rúnavár | Balta, buzogány | Y védelem után L rengés, R közös gyógyítás és védelem |

A próba 10. szintről indul. Mozgás iránygombokkal vagy érintéssel, A nyomva
tartva alaptámadás, B rövid sebezhetetlenség. A sárga keret közelgő ütést jelez.
A legközelebbi ellenfél a célpont. Halál után három másodperc múlva újraéledsz.
SELECT+Y petjelző, SELECT+X a gazdánál vagy egyedül vált a gyakorló Nyálka és
az aréna között. START vissza a menübe. Az XP és a tárgyak csak az adott
menetben élnek. A gazda kiesésekor új helyi próba indul.

Minden harmadik sikeres támadás késleltetett hatást hagy a célpont helyén.
A kard kábult célon, a tőr mérgezett célon duplázza ezt. A balta fél élet
alatt erősödik, az íj nagy területet fed le. A bot összehúzza a csoportot,
a pálca lassít, a buzogány kábít. A ritkaság növeli az alaptámadást, a
tulajdonságok számát és a harmadik találat erejét. Legendásan a nyom
másodszor is kisül. Az azonos típusú ritkább fegyver automatikusan felszerelődik.
A próba gyorsítása miatt két Bányarémenként garantált egy fokozat.
Más tárgyakból csak az utolsó zsákmányt és a darabszámot tartjuk meg.
