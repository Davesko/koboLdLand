# koboLdLand

Közösen fejlesztett Nintendo DS játék. Mindenki a saját gépén, a saját
Claude-jával dolgozik, a közös munka itt, a GitHubon találkozik.

A közös 3D világban egyedül vagy legfeljebb négy konzolon próbálható ki a hat kaszt.
Válassz kasztot, fegyvert és külsőt, majd olvasd el Bögre Mama üzenetét.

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

Induláskor az alsó képernyőn betöltőcsík fut, négy lépésben. Ha a játék elakad,
az ott álló lépés, vagy a piros hibaképernyő szövege mutatja, hol a baj.

## A közös játék tesztelése

Mindenkinél **ugyanabból a buildből** származó `.nds` legyen.

1. Indítsátok el mind a négy gépen (kevesebben is megy). Válasszátok a Haverokkal menüt, majd a tábortűznél a karaktereteket. A csapatkereső jobb felső sarkában `DSi` látszik.
   Ha `DS` van ott, a konzol nem DSi módban futtatja a játékot.
2. Az egyik gépen **X** (közös játék indítása), a többin **Y**, majd ha
   megjelent a gazda neve, **A**.
3. Mozogjatok mindannyian. Mindenkinél az összes koboldnak mozognia kell.
4. Teszteljétek tíz percig a közös harcot, a Csapat fülön az életet és a Naplóban a közös öléseket.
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
| `vilag/` | A világ leírása |
| `content/` | Játékadatok: kasztok, tárgyak, mobok ([leírás](content/README.md)) |
| `tests/` | A játékszabályok tesztje (`make test`) |
| `tools/preview/` | Képernyőképek a saját gépen, BlocksDS nélkül |
| `graphics/` | PNG képek és `.grit` beállításaik |
| `audio/` | A háttérzene, a `tools/make_music.py` írja |
| `data/` | `world.bin`: az előre kiszámolt világ, a `make bake` készíti |

A `Makefile` és az `icon.gif` a BlocksDS CC0 licencű sablonjából származik.

## Zene

A kották a `tools/zenek.py`-ban vannak, a hangszereket és a kész `audio/zene.xm` modult a
`python3 tools/make_music.py` készíti, csak alap Python kell hozzá. Minden zene ebben az egy
fájlban van, mert így a közös hangszerek csak egyszer foglalnak memóriát. A gépeden így
hallgatod meg, a végén a zene kezdő része áll a `source/music_parts.def`-ből:

```bash
mkdir -p build && cc -O2 -o build/xm tools/xm_render.c -lm && build/xm audio/zene.xm varos.wav 1
```

Új tájhoz írj egy kottát, vedd fel a `source/songs.h` listájára, és párosítsd a tájjal a
`source/songs.c`-ben.

## Karakterek és mentés

- Az első kobold elkészítése után a játék a **tábortűznél** indul: konzolonként
  hat karakter fér el. Bal/jobb választ, A játék, Y új, X törlés. Törölni csak a
  nevét visszaírva lehet.
- Új kobold 1. szinten indul: egy fegyver, egy ing, egy nadrág, egy képesség,
  három ital és a próba idejére 60 000 garas. A név legfeljebb 8 betű, a haverok is látják.
- Ugyanaz a karakter játszik egyedül és közösen. A szintkülönbség nem számít.
- **Magától ment 5 percenként**, ha történt valami. Harcban megvárja a végét, de
  legfeljebb 10 percig. Ilyenkor kis lemez villan a jobb felső sarokban.
  A Menü fül alján a **Mentés** gomb azonnal ment, a START pedig ment és
  visszavisz a tábortűzhöz. Kikapcsolás előtt használd valamelyiket, különben
  az utolsó mentés óta történtek elvesznek.
- Ott folytatod, ahol abbahagytad. Dungeonből a kapuja elé kerülsz.
- A **Közös láda** Alsókortyban áll: 40 tárgy, a konzol minden karaktere eléri.
- A mentés az SD-kártya `koboldland` mappájában van, mindenből két példányban.
  Emulátorban kapcsold be az SD-kártya (DS módban a DLDI) kezelését. Kártya
  nélkül is lehet játszani, de semmi nem marad meg, és ezt a játék ki is írja.

- A festés előtti mentések is működnek: a kobold a régi külseje alapján újat kap, és
  a tábortűznél a SELECT gombbal egyszer ingyen átszabhatod.

## Kinézet és festés

- Minden tárgypéldány máshogy néz ki, és viselve látszik a koboldon.
- **Festés:** Táska fül, a babán a Festés gomb. Fent a tárgyat, középen az oldalát,
  jobbra a festéket választod, bal oldalt rajzolsz. A felső képernyőn rögtön látszik.
- Gombokkal: fel/le oldal, bal/jobb szín, Y kiöntés vagy ecset, X visszavonás,
  L/R forgat, A kész, B elveti. Harc közben a kobold elrakja az ecsetet.
- Egy tégely 64 képpontra elég. A lekapart festék nem jár vissza. A sima színeket
  Pacás Pista árulja Alsókortyban, a többi legyőzött ellenfelekből esik, a legjobbak
  a csarnokok uraiból.
- Egyszerre 12 festett tárgyad lehet, a közös ládában még 12. Elajándékozva a
  tárgyról lekopik a festés.
- Képernyőképek készítése: `python3 tools/preview/preview.py kepek`

## Közös 3D próba

A felső képernyőn a 3D karakter látható. Alul érintéssel vagy iránygombokkal
választhatsz, L/R fegyvert vált, A továbblép. A külső beállításakor L/R forgat,
Y a következő lap, X véletlen koboldot dob.
A csapat minden tagja azonos ROM-ot használjon. Egyedül az Egyedül gombbal indulhatsz. A Haverokkal menüben X a gazda, Y a keresés.

- D-pad mozgás, B ugrás, Y gurulás, L/R kamera, SELECT világtérkép, L + SELECT napszak.
- Minden táj nyitva áll, a térkép az ajánlott szintet írja. A próba idejére az új kobold
  60 000 garassal indul.
- L + R + START bekapcsolja a terhelésmérőt az alsó képernyőn: a legnehezebb kép ideje,
  hány kép késett az utolsó másodpercben, mennyire van tele a rajzoló, mennyit spórol
  a játék, és hány kép csíkozott. Ugyanígy kapcsol ki.
- Nyereg gomb: röviden érintve felülsz vagy leszállsz, hosszan nyomva a hátasok és
  kísérők listája nyílik. Nyeregből A vagy Y is leszáll. Repülő hátassal B felszáll
  és emelkedik, Y ereszkedik. Szobába nyeregben nem lehet bemenni.
- Társ gomb: akinek van kísérője vagy szelíd társa, annak a nyereg gombja kettéválik.
  Az alsó fele röviden érintve elrakja vagy előveszi az állatot, hosszan nyomva
  a listát nyitja. Ha kint van, itt látszik az élete. Ha elfogy, fél percig pihen.
- A legyőzött ellenfél tárgya a földre esik, a fényoszlop színe a ritkasága. Menj
  rá, és a tiéd. Tele táskánál ott marad.
- A támadás: röviden gyenge. Tartsd nyomva, és a felvillanáskor engedd el: ez a
  legerősebb, és félbeszakítja az ellenfél ütését.
- X röviden befog egy ellenfelet, újra röviden a következőre vált. Hosszan
  nyomva elenged. Magától nem vált.
- A négy képesség a térkép mellett érinthető. A szám a költség, töltéskor a
  hátralévő idő is látszik. Arany keret: a célponton most nagyobbat üt. A nagy
  varázslatnál a gomb után a térképen bökj oda, ahová szánod.
- A Tudás fülön a képességfa. Szintenként egy pontot kapsz, a fülön zöld pötty
  jelzi, ha van elkölthető. Ágonként három képesség és tíz passzív hely van,
  köztük két elágazás, ahol csak az egyiket veheted fel. A 15. ponttal jön a nagy
  képesség, és ez kijelöli a fő ágadat: csak az tölthető fel 30 pontig, a végén
  egy mesterfokkal. A másik kettőbe legfeljebb 15-15 pont mehet. Az újraosztás ingyenes.
- Balra lent a gyorsgomb: röviden érintve használja a rátett italt vagy eszközt,
  hosszan nyomva a készletet nyitja. Jobbra a társ jelzője.
- A lakók mellett A vagy a szalag érintése nyitja a beszélgetést. Akinek jelenete
  van, azzal kezdi: A lép tovább, B átugorja, és utána jön a feladat vagy a bolt.
- Városban, szobában és csarnokban a kerek térkép a hely egész alaprajzát
  mutatja, a vadonban követ. Megérintve naggyá nyílik, fent az Itt és a Világ
  gomb vált. SELECT bárhonnan, szobából is a világtérképet nyitja. A Világ gombot
  újra megnyomva a többi világ térképe jön.
- A nagy térképet a tollal húzod, a + és a - nagyít, az Én gomb visszavisz magadhoz.
  Egy jelre bökve kiírja, ki vagy mi az, és célt tesz rá.
- **Szűrő** a térkép mellett: ha minden látszik, egy sorra bökve csak az marad, például
  csak a boltok. Utána a többi sor hozzáad vagy elvesz, a Minden visszahoz mindent. A
  kerek térkép is ehhez igazodik, és a beállítás a karakterrel mentődik.
- **Helyek**: a közeli lakók, a világtérképen a tájak és települések. Rábökve oda visz.
- A csapattársak a nagy térképen (Itt és Világ) nevükkel látszanak. Aki bent van, az
  az ajtajánál, aki messze, az a szélén, aki másik világban, az az odavezető kapunál.
  A kerek térképen színes pont mutatja azt, aki ugyanabban a világban vagy szobában van.
- A lakók feje fölött ott a nevük és hogy mit csinálnak. Megszólításkor mindenki a
  saját hangján szólal meg.
- Az alsó kijelzőn a fülek fölötti aranycsík az XP: ha megtelik, szintet lépsz. A
  szinted a kerek térkép alján áll. Az utakon nyugodtan lehet járni, a szörnyek
  a vadonban laknak.
- A világtérképre bökve saját jelet teszel le, a jelre bökve leveszed. A pontsor a
  járható úton vezet oda, hidakon, réveken, barlangokon és portálokon át.
- A Napló fülön legfeljebb 16 küldetés van: elöl a leadhatók, utánuk ami közel van.
  A sor végén a távolságra bökve rögtön azt követed, a címére bökve a részletek nyílnak meg.
  A nagy térképen arany kereszt mutatja a többit, arra bökve is követheted. Az arany pont az úti cél,
  a sárga pont nyugodt, a piros támadó ellenfél, a fehér gyűrű a befogott. A harc a napló és a táska böngészése alatt is folytatódik.
- A táskában koppints a tárgyra az összehasonlításhoz. Újabb koppintás megszünteti
  a kijelölést. Ekkor a Rendezés ritkaság szerint sorba rakja a tárgyakat.
- START bezárja a megnyitott fület. A harci nézetből START ment és kilép a
  tábortűzhöz. Ha a gazda kiesik, egyedül folytatod onnan, ahol tartottál.

A küldetések vidékenként a `content/quests/` alatt vannak. A táska 20 férőhelyes, szabómunkával 40-ig nő. Minden legyőzött Bányarém
egy fokozattal fejleszti a fegyvert. Az ellenfelek
állandó táborokban élnek, egyszerre legfeljebb négy csapat ébren.
A csoport együtt utazzon.

Ha a legyőzött ellenfél teteménél a szalag kisjátékot ajánl, A indítja, és az
érintőceruzával kell megoldani. A segítség a felső képernyőn látszik. A B
abbahagyja, a tetem ilyenkor megmarad. Csak akkor
kezdhető, ha nincs ellenfél a közelben, és ha közben megtámadnak, megszakad.
A térkép lila pontja világeseményt jelez.

A követett küldetés teendője és távolsága a felső képernyő tetején olvasható, a célt
fényoszlop mutatja. A helyszínen ott áll a tárgy, amiről a küldetés szól: lépj a
fénykörébe, és nyomd meg az A gombot. Ha a játék "A: valami" feliratot mutat, az A
csak azt csinálja, nem támad. Akit le kell győzni, annak piros nyíl van a feje fölött.

## Mesterségek

- Alsókortyban hét mester tanít, az első mesterség ingyenes. Egyszerre egy lehet.
- Lelőhelynél A indítja a gyűjtést. Nyomd meg az A-t, amikor a jelölő a zöld
  sávban jár, háromszor.
- Tudás fül, Mesterség gomb: receptek, anyagok, készlet, kísérlet. A készítés
  kis játék az alsó képernyőn, a jó munka jobb tárgyat ad.
- Csapat fül: az Adok gombbal tárgyat, anyagot vagy készletet adhatsz egy társnak.

## Útikalauz

A város kapuin belül a kaput vagy ajtót a kerek térkép alatti szalag nevezi meg:
nyomd meg az A-t, vagy érintsd meg a szalagot, és átlépsz. Magától semmi nem visz
át. Ha ellenfél van a közelben, az A üt, ilyenkor csak az érintés működik.

Minden vidék az első perctől nyitva áll, a térkép az ajánlott szintet írja ki. DS módban a
küldetések párbeszéd nélkül mennek, csak a történet és a cél látszik.

Füstkapu áll az Adósnegyedben és Lidércfalván, Parázskapu a Vulkánszájban és az
Utolsó Tükörnél.

A világ három kontinens. Nyugaton Zöldhon, az Éjerdő, az Aranyerdő és a
Pöfetegdzsungel, keleten Hamuföld, a Lángtorok és a Szomjas-sivatag, északon
Fagyperem és a Feketejég. Maradj a széles úton, ha nyugalmat akarsz: a szörnyek a
vadonban laknak, a nyúl, a szarvas és a többi békés állat pedig elfut előled.

- **Meredek hegyoldalon** visszacsúszol. Keresd az utat vagy a hágót.
- **Útjelző** áll a kereszteződésekben: a nyilak a két legközelebbi településre mutatnak.
- **Fogadó** az utak mentén: állj a fogadós mellé, és nyomd meg az A gombot. A pihenés
  ingyenes és teljesen meggyógyít, van ital és bolt is.
- **Repülőjárat**: a települések reptetőmesterénél (kék madár mellett) az A gomb nyitja a
  listát. Csak oda visz, ahol már jártál, és garasba kerül.
- **Fogadalom:** a fogadósnál megesküdhetsz egy nehezítésre (nincs ital, kevesebb élet, éjjeli műszak).
  Amíg tartod, minden ölés többet ér. Letenni is a fogadóban tudod,
  újat viszont csak a következő szinten vállalhatsz.
- **Döntések:** néhány küldetés leadása után választanod kell. Az érintettek nem felejtenek: egy későbbi
  küldetésnél visszakapod, amit adtál. Van ékszer és fegyverrúna, amit csak így szerezhetsz meg. Az eddigi
  döntéseid, a jellemed és a rúnáid a Napló **Döntéseim** sorában vannak.
  Hat rúna rejtett: két jellem keveréke vagy egyetlen jellem a végletekig nyitja ki őket.
- **Híred:** a jellemed mindenhová megelőz. A Szív népe nem bírja a Zsebet, a Zsebé a Cselt, a Cselé a Szívet.
  Akinek tetszel, annál olcsóbb vagy, akinek nem, annál drágább. Ha egy maffiacsalád bír, és 50 a bizalmatok,
  a főnökénél egyszer, örökre felesküdhetsz. A **Döntéseim** lap „Kinek tetszik ez?” sora mindenkit felsorol.
- **Szintlépéskor** minden sebed begyógyul. Magától nem jön vissza az élet: ital, képesség vagy fogadó kell.
- **Ha egyedül esel el**, a legközelebbi településen vagy fogadóban térsz magadhoz.

Alsókortyban, a főtér közelében indulsz. A központi
ház előtt érintsd meg a helyszín nevét a kör alakú térkép alatt. A fogadó
déli falánál ugyanezzel a mozdulattal jössz ki. Északra a régi bánya
bejárata nyílik a Harmadik Műszakba.

Harcban figyeld a célpont tábláját fent: ott áll, milyen **elem** van rajta (Vizes, Dermedt,
Parázslik…). Más elemű képesség reakciót vált ki, ilyenkor aranyos a gombja. Az Útikalauz harmadik
lapja, a Reakciótan mutatja, melyik elempárt láttad már. Aki még nem vett észre, azt az első ütés
rajtaütésként éri: hátulról, éjjel és esőben könnyebb közel jutni. Az elitek neve előtt a
jellemvonásuk áll. Ha egy tábori szörny leterít, megjegyez magának, és a térképen látod, hol vár.

A keleti rév áthajóz Hamuföldre. Üstvárosban a Lángkohó, a második rév után
Dértoronyban a Csillagvizsgáló járható be. A szigetekhez úszni kell.
A térképen arany kapu jelzi az ajtókat, kék hajó a réveket, piros keret a követett célt.
A szobákból az atlasz az épület külső helyét mutatja. Kilépés előtt a naplóban
vedd át a kész feladat jutalmát. A haladás magától mentődik.

Minden földrész alatt az Alvilág húzódik: a hét barlangszáj mind
ide visz, így gyalog is át lehet jutni egyikből a másikba. A tavak és öblök négy
örvénye a Tengerfenékre visz. Elrejtett ládák mindenhol vannak.

## Boltok, hátasok, kísérők

- 24 bolt van, mindegyikben tíz tárgy. Minden tárgyhoz szint kell: alatta sem
  megvenni, sem viselni nem lehet.
- Nyihaha Ubul az Alsókorty főterén árulja a hét hátast és a hét kísérőt.
  A bagoly, a viharmadár és a sárkány repül.
- A kísérő melletted jön, és egy dolgot tud: gyógyít, harap, füstöt ad, pajzsot
  tart, zsákmányt szed, ládát szimatol vagy lassít. Egyszerre egy lehet veled.

## Társak, események, odú, kocsma

- **Szelíd társ:** a ritka színű szörnyet gyengítsd le. Ha elfáradt, állj mellé, és
  nyomd meg az A gombot. A csordádat Nyihaha Ubulnál, a Szelídek fülön kezeled.
- **Események:** a kerek térképen lila pont, a nagyon csillag mutatja, hol történik valami.
- **Kobold-odú:** Alsókortyban van a kapuja. Bent egy bútorhelynél az A gomb nyitja a listát.
- **Kaszinó:** Alsókortyban, az Arany Csikk Kaszinóban állj a pult, egy asztal vagy egy gép
  mellé, és nyomd meg az A gombot. A pultnál zsetont váltasz. A rulettnél válassz zsetont, és
  bökj a számokra: a vonalra bökve két szám, a sarokra négy közé teszel. Mindenhol a B a felállás.
  A gépnél az A nyomva tartása gyorsít. A kifizetés mérése: `./build/slots_test 2000000`.
- **Kocsmai játékok:** kocsmában egy asztal mellett nyomd meg az A gombot. A többiek
  20 másodpercig ülhetnek be, utána törzsvendégek töltik ki a négy helyet. Kockánál A dob,
  X megáll. Ivásnál a zöld sávban nyomd meg az A gombot. Libánál az A biztat, de fáraszt.
- **Dungeon:** az ajtajánál A, aztán Egyéni vagy Csapat. A megkezdett menet megmarad, amíg
  a játék fut: kimehetsz eladni, és a Folytatás visszavisz. Az **Új menet** (Y) mindent újra benépesít.
  A piros és narancs lap csapda: akkor lépj rá, amikor kialszik. A repedt falat és a ládát az A nyitja,
  a zárt láda kulcsa a kisbossnál van. A főboss kapuja a kisbossok halálára nyílik ki.
  Zárt rácshoz érve mindkét képernyő kiírja, mi nyitja. A főboss után a termében
  Füstike, a tündér az A gombra kivisz.
- **Csarnokfokozat:** az 50. szinttől a csarnokok kapujában választható.
- **Maffiák:** három család bandái járják az utakat, a világtérképen is látszanak. Menj oda
  és nyomj A-t: munka, védelem, feketepiac, vagy sértés. A főnökök Zsebvárosban laknak, náluk
  lehet békét kötni.
- **Kalandorok:** más koboldok is járják a vadont: harcolnak, pihennek, néha kidőlnek. A gombbal
  szólítod meg őket, és emlékeznek rá, mit tettél velük. A jellem ablakában az Ismerőseim sor
  mutatja, kit ismersz, és ott ki is kapcsolhatók.
- **Megbízás:** a fogadósnál és a reptetőmesternél a „Kinek mi baja?" sor. Az állása a Napló
  Munkáim sorában van, rábökve a térkép is mutatja, hova kell menni.
- **Kincses térkép:** a 35. szinttől eshet. A Menü fülön a Térképek gomb megmutatja, melyik
  csarnokba szól, ott a kapuban kell választani.
- **Kasztküldetés:** Hatszoros Hugó indítja a Céhházban, az 5. szinttől. A Naplóban a Kaszt sor,
  onnan a térképen is megmutatható, ki a következő.
- **Vidékek:** a Napló Vidékek sora mutatja a hírnevedet, a készültséget és a napi küldetést (`!`).
  Egy sorra bökve a térkép megjelöli, hol van tennivaló, a jobb szélén a megszerzett cím választható.
- **Megrendelés:** nyolc távolabbi város mestere naponta kér valamit, ami a mesterségedhez tartozik.
- **Szörnykönyv:** Menü, Guide, és a jobb oldali lapra bökve (vagy X) vált át rá.
- **Elterült társ:** a szalagra bökve felkapod, még egyszer bökve leteszed. Ha nincs
  ellenség a közelben, az A gomb is jó.
- **Rajz a térképen:** nagy térkép, Toll. A Töröl az utolsó vonalat veszi le.

## Bányarém

A bánya az első keleti kereszteződéstől északra van. A Bányarém a bejárat előtt
alszik, közelről felébred. Sárga körből gurulj ki (Y), piros körnél süss el rá
egy képességet, lilánál álljatok össze. Ha a kék csíkja elfogy, kiütve fekszik:
ilyenkor üssétek. A sínről menj le, ha felizzik, vagy csald rá őt.
Az élete utolsó negyedében a szalagra bökve énekelhetsz neki: bökj az alsó képernyőre,
amikor a hang a karikába ér. Amíg jól megy, lassabb, három hibától megvadul.
A nehézség mérése: `./build/boss_test 0` … `8` (a csapatok a teszt végén).

## A három mélység

A főmenüben a Beállítások alatt a zene hangereje és a kamera forgásiránya állítható.
A naplóban érintsd meg a küldetést, majd a Követés gombot. Az arany pontsor a
következő rév, bejárat, kijárat vagy közeli cél felé mutat. A tereptárgyakat
kerüld meg. Az atlaszon a lila kapukhoz érve koppints a hely nevére.

| Hely | Főellenfél | Védekezés | Felszerelhető jutalom |
|---|---|---|---|
| Spórakert (84, 28) | Spóraanya | Gurulj el a méreg elől | Gyökér, rövidebb italvárakozás |
| Salakverem (172, 44) | Üllőkirály | Menekülj három mezőn kívülre | Parázs, hosszabb kitérés |
| Dérkripta (276, 44) | Dérkántor | Tartalékolj manát, gurulj a jelzésre | Esthajnal, guruláskor mana |

A második hullám után érkezik a főellenfél. Legyen üres hely a táskában.
Kilépés és új belépés után újra megküzdhettek vele. A csapat maradjon a gazdával.
