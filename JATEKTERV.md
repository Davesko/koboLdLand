# koboLdLand – játékterv

Ez a közös terv. Minden Claude ebből dolgozik. Ha valami itt nem szerepel vagy
ellentmond egy kérésnek, előbb kérdezz, és a döntést írd be ide.

Jelölés: **[ELDÖNTVE]** a csapat kérte, **[JAVASLAT]** még átírható.

## A játék egy mondatban

Fantasy akció-RPG Nintendo DSi-re, MMORPG-hangulattal: egyedül offline vagy
egymás mellett ülve, helyi kapcsolattal farmolsz, küldetéseket és dungeonöket
csinálsz, és egyre jobb felszerelést gyűjtesz.

## Alapelvek

- **[ELDÖNTVE]** A fő hajtóerő a farmolás és a loot.
- **[ELDÖNTVE]** Minden végigjátszható egyedül, offline is.
- **[ELDÖNTVE]** Legfeljebb négyen valós időben látják egymást, együtt küldeteznek és farmolnak.
- **[ELDÖNTVE]** Könnyen érthető, de mély: kevés gomb, sok kombináció.
- **[ELDÖNTVE]** Vannak petek, több város, több kontinens, sok mob és dungeon, XP és szintek.
- **[ELDÖNTVE]** Nyílt világ felfedezhető helyekkel, zónaváltás nélkül.
- **[ELDÖNTVE]** Mindenki saját koboldot alakít ki, és a viselt felszerelés
  látszik rajta.
- **[ELDÖNTVE]** A stílus részletes, kockás: a haj, a ruha, a fegyver, a szörny és
  az épület is több rétegből áll (karima, varrás, csat, tekercs, virágláda), de
  semmi nem lóghat át máson. Az apróságok csak közelről látszanak (`trims`).
- **[JAVASLAT]** Saját világ, nevek és grafika. A WoW és a Diablo csak hangulati
  minta, semmit nem veszünk át belőlük.

## Stílus

- **[ELDÖNTVE]** Stoner koboldok élénk, mesés fantasy világban: laza hippi és
  reggae, stoner metal, pszichedelikus színek, szétesett humor. Nagy fej, álmos
  szemek.
- **[ELDÖNTVE]** A növény kitalált, de az utalás egyértelmű. A füstje a **mana
  helyett** van, és ideiglenes erősítést is ad. A kódban a neve marad `mana`.
- **[JAVASLAT]** A növény neve **mohafű**, a manáé **füst**.
- **[ELDÖNTVE]** A kobold minden része állítható: bőrszín és mintázat, alkat,
  farok, frizura, hajszín, szakáll, szemforma, -méret és -szín, pupilla,
  szemöldök, orrforma és -méret, száj, fül, szarv, arcdísz. Mindenből sok van.
- **[ELDÖNTVE]** Az új kobold rongyos felsőben és nadrágban indul, sapka és köpeny
  nélkül. Ami rajta van, azt mind szerezte, és látszik is rajta.
- **[ELDÖNTVE]** Minden tárgypéldány egyedi: forma, vállvért, tüske, szegély, minta,
  szín. Két azonos nevű sisak is lehet más. A ritkább díszesebb. A kinézet nem
  változtat az értékeken.
- **[ELDÖNTVE]** A páncél az alsó képernyőn festhető, oldalanként, képpontonként.
  A festék **elfogy**: a közönséges tégely garasért kapható, a ritka szín csak
  szörnyből esik. Bárhol lehet festeni, csak harcban nem.
  A rajz mindig a tárgy látszó részére kerül: ami dísz eltakarná (homlokpánt,
  mellvért, köpenyredő, térdvédő), az a festett oldalról lekerül. A hátra festett
  rajz köpenynél a köpenyen látszik, szoknyánál a ruha és a szoknya közösen viszi.

### Harc és felfedezés [ELDÖNTVE]

- A játék legyen kihívás. A győzelemhez számítson a kombók időzítése, a helyezkedés és az ellenfélhez választott felszerelés.
- A szintlépések során új útvonalak és egyre összetettebb harci helyzetek nyíljanak meg.
- A települések és állomások között különböző lények éljenek. A játékos találjon felfedeznivalót a kijelölt úton kívül is, és lássa a világ lakóit a saját dolguk után járni.
- Legyen meglovagolható pet, amellyel gyorsabban járhatjuk be a világot.

Az első játszható útvonal és az egyensúlyozás részletei a [harc és felfedezés tervében](FELFEDEZES.md) szerepelnek javaslatként.

## Játékmenet

A kör: **küldetés vagy farmolás → XP és loot → erősebb karakter → nehezebb
terület vagy dungeon → jobb loot.**

### Irányítás

**[ELDÖNTVE]** Az L és az R a kamerát forgatja, a célpont gombbal rögzíthető,
és van futás, ugrás, gurulás, mászás, úszás és hátas. A többi **[JAVASLAT]**.

| Bemenet | Funkció |
| --- | --- |
| Iránygombok | Futás a kamerához képest, vízben úszás |
| L, R | Kamera forgatása |
| A | Alaptámadás: röviden gyenge, tartva és a felvillanáskor elengedve hatalmas. Beszéd, felvétel, tetem nyúzása, belépés ajtón és portálon |
| B | Ugrás |
| Y | Gurulás (kitérés) |
| X | Röviden: célpont rögzítése, majd váltás a következőre. Hosszan: elengedés |
| Érintés | Négy képesség (a nagy varázslatnál utána a térképen a hely), ital, társállat, térkép és a fülek |
| SELECT | Világtérkép, bárhonnan. L-lel együtt napszakváltás |
| START | Nyitott fülből vissza a harchoz, különben mentés és vissza a tábortűzhöz |

**[ELDÖNTVE]** Ajtó, portál vagy rév magától nem visz át: az A gomb vagy a térkép
alatti, aranykeretes szalag érintése kell hozzá (`source/doors.c`).

**[ELDÖNTVE]** Felül szinte csak a játékvilág látszik, minden kijelzés az alsó
képernyőre kerül. A képességek ezért nagy, hüvelykujjal elérhető gombok.

**[ELDÖNTVE]** Az alsó képernyő faragott fa és bronz. Harc közben középen kerek
térkép van, körülötte az élet (piros) és a füst (zöld) íve. A térkép közepe mindig
a játékos, és mindig arra néz, amerre a kamera: ami a felső képernyőn előtted van,
az a térképen fent van (`source/minimap.c`). A nyíl a kobold saját irányát mutatja,
az észak betűje a korong szélén vándorol. Alul öt fül: táska,
képességek, küldetések, csapat, menü. A világ nyitott fülnél sem áll meg.
Új képernyőhöz a `menu_style` `wood()`, `card()` és `label()` függvényét
használjátok, ezek adják a deszkafalat, a bronzkeretet és az árnyékos betűt.

### Harc [JAVASLAT]

**[ELDÖNTVE]** A fegyvert rendesen fogják, és a töltés minden fegyvernél látszik: a
kobold felhúzza az íjat, a válla mögé emeli a kardot, két kézre kapja a pörölyt. A
fegyver közben felizzik, a felvillanáskor fehér. A csapattársak töltése is látszik.
A testtartások táblázata: `source/grip.c`, a modellek: `source/weapons.c`. Új
fegyverfajtához mindkettőbe kell egy bejegyzés. Az egyedi fegyvereknek saját
formájuk van.

Valós idejű, mert a közös játék is az. A képességeknek töltési ideje és
manaköltsége van. A karakter sok képességet tanul, de egyszerre négyet visz
magával: ettől egyszerű kezelni, és ettől lesz mély.

**Ütem és összjáték [KIPRÓBÁLÁS ALATT]** Nem a gyors nyomkodás nyer:

- Az alaptámadás töltődik (`HOLD_FRAMES`). A felvillanáskor elengedett ütés a
  legerősebb, füstöt ad vissza, és félbeszakítja az ellenfél támadását.
- A képességek egymásra épülnek: az egyik kábít, lassít, mérgez vagy megjelöl, a
  másik ezt elhasználva sokkal nagyobbat üt. Ilyenkor a gomb arany keretet kap.
- **Csapatkombó:** ha más hatására építesz, még nagyobbat szól, és mindketten
  füstöt kaptok.
- **Egymásra rakott varázslatok:** ha két játékos területre ható képessége másfél
  másodpercen belül ugyanott csap le, a körük összeolvad, és egy harmadik, nagyobb
  robbanás lesz belőle, mindkettő hatásával (`source/stack.c`). Hárman, négyen
  még nagyobbat szól. Ilyenkor a csapatkombó nem jár külön.
- Az ellenfelek körrel jelzik az ütésüket. Az utolsó pillanatban kigurulva
  füstöt kapsz, az ellenfél pedig megtántorodik.
- A befogott célpont befogva marad, amíg a játékos nem vált. Ha meghal vagy
  messze kerül, a befogás megszűnik, magától sosem ugrik másikra.

- **Gyógyulás:** magától nem jön vissza az élet, hogy a harcnak súlya legyen. Szintlépéskor
  minden seb begyógyul, a fogadó tüze azonnal gyógyít, máskor az ital és a képesség segít.

- **Első lépések [KIPRÓBÁLÁS ALATT]** (`source/tips.c`): a 6. szintig az alsó szalag a
  helyzethez illő tanácsot ad (séta, úti cél, villanó ütés, gurulás, befogás, ital,
  képesség, gyógyulás). Mind egyszer jön, és ami már ment magától, az kimarad.

**Táborok [KIPRÓBÁLÁS ALATT]** (`source/camps.c`) Az ellenfelek állandó
helyeken élnek és ott járőröznek. Amíg ütitek egymást, messzire
is követnek. Ha elfutsz, hazamennek, de csak pár másodperc után gyógyulnak, addig a harc folytatható. A
legyőzöttek 2,5 perc múlva (négyen játszva már 1 perc múlva) térnek vissza, de csak ha mindenki legalább 34 mezőre van.
Egyszerre 12 lehet ébren. A többi, még alvó falkát a gépek maguk rajzolják ki a
helyére (`source/herds.c`), ezért már a ködből látszanak. A helyüket a
`make bake` sorsolja ki: veszélyes foltokban sűrűn, köztük nyugalom van. Nagy építmény
mellé és gyalog elérhetetlen hegyzugba nem kerül tábor, és ahol egy vidék legalább tíz szinttel erősebb a szomszédjánál, ott
üres sáv marad. Aki fának vagy sziklának feszül üldözés közben, megkerüli. A mobtanyákon
vezér él, mellette láda. Egy küldetés vadászhelyén 70 mezőn belül van annyi szörny, amennyit a küldetés kér. A tábor ott
legfeljebb egy szinttel erősebb a küldetésnél,
és ha kiürült, a nyom előbb a hasonló szintű következőhöz visz. A szabadban álló lakóktól 12 mezőn belül nincs tábor.
A védekezés és a kísérés támadói is a küldetés szintjén jönnek (a napi ismétlésnél a játékosén), a keményebb
fajták kettesével.

**[ELDÖNTVE]** Vidékenként nyolc-kilenc faj él, a fele valódi állat, a fele képtelenség.
Vannak **békés állatok** is (nyúl, szarvas, birka, sirály, pingvin és társaik,
`source/fauna.c`): elfutnak, sosem támadnak, bőrt és vadhúst adnak a szakácsnak.

**[ELDÖNTVE]** Minden faj a maga módján él (`source/packs.c`): a farkas, a hiúz és
a skorpió magányos vándor, a libák és a denevérek népes csapatban járnak, a nyálka
lusta. A csapatban élők egymásnak is segítenek, a többi csak magáért harcol. Minden
vidéknek saját szinttartománya van, a belépéstől befelé erősödik. Minden vidéken él
egy ritka, nevesített szörny is, a térképen ezüst pont jelzi.

**[ELDÖNTVE]** Az utak biztonságosak: a táborok az utaktól távolabb vannak, a lakóik
nem járnak oda, és az úton menőt csak egészen közelről veszik észre. Aki már harcol,
abba más tábor nem köt bele. Egy falkából egyszerre ketten támadnak, minden közeli
társsal eggyel többen, az úton járóra csak egy. Akit megütsz, az mindig visszaüt.

**Saját fogások [KIPRÓBÁLÁS ALATT]** (`source/feats.c`) Több fajnak van olyan
mozdulata, amire más a jó válasz:

| Ellenfél | Fogása | Teendő |
| --- | --- | --- |
| Nyálka, Hiúz | Oda ugrik, ahol az előjelkor álltál | Lépj el |
| Farkas, Dérfarkas | Félholtan egyszer társat hív | Üsd le vonyítás közben |
| Borostyánbogár | Elölről páncélos | Kerülj mögé, amíg üt |
| Behajtó liba | Találatkor garast lop | Győzd le, visszakapod |
| Pöfeteg | Halála után felrobban | Fuss a körből |
| Skorpió | Mérgez | Ne hagyd, hogy eltaláljon |
| Homokjós | Közelről odébb tűnik | Utána pihen, akkor érd utol |

Néhány tábornak **elit** vezére van, mindig ugyanazoknak. Nagyobb, erősebb, többet
ér, és a tetemét kisjátékban ki lehet fosztani.

**Főellenségek [KIPRÓBÁLÁS ALATT]** Az első a Bányarém a bánya előtt
(`source/boss.c`). Minden nagy ütését szín jelzi előre a talajon:

| Jel | Teendő |
| --- | --- |
| Sárga kör | Gurulj el. Az utolsó pillanatban indított gurulás füstöt ad vissza |
| Piros kör | Gurulni nem elég: képességgel kell félbeszakítani. Csapatban két játékos kell hozzá, vagy egy kábítás |
| Lila kör | Álljatok össze, a sebzés megoszlik. Csak csapatban jön |

Az élete mellett **tartása** is van (kék csík). Amíg tart, kevés sebzést kap.
Ha elfogy, 5 másodpercig kiütve fekszik, és sokkal többet sebződik. Az ütése
utáni szünetben a tartása duplán fogy. 60% élet alatt csille indul a síneken: aki
ott áll, azt elüti, a Bányarémet is, és ez nagyot visz a tartásából. 25%
alatt gyorsabb, és hármat csap egymás után. Egyedül és ketten kisebbet üt, mert ott nincs
tartalék: egy páros esélye az egyedüli és a háromfős csapaté közé essen (`boss_test`). Aki legyőzi, annak a fegyvere egy
fokozatot fejlődik.

Még nincs kész: fegyvertípusok előnyei, a denevérek és az éneklés a harmadik szakaszban.

### Elemek, rajtaütés, jellemvonások, bosszú [KIPRÓBÁLÁS ALATT]

Négy rendszer, ami egymásra is hat. Mindet a gazda gépe számolja.

- **Elemek** (`elements.c`): a legtöbb támadó képességnek eleme van (tűz, jég, villám, méreg, kő,
  víz), és 8 mp-ig nyomot hagy a célponton. Ha egy másik elem éri, a kettő **reagál**. Mind a 15 pár
  mást tesz: a kő szilánkokra töri a dermedtet, a villám átugrik a vizesről a többire, a tűz
  kirobbantja a mérget. Minden kasztnak legalább két eleme van, így egyedül is megy, csapatban több
  a pár. Ugyanazon a szörnyön 2,5 mp-enként lehet
  reakció, a természet vizével csak 5,5 mp-enként. Ha egy képességed most reagálna, aranyos
  a gombja.
- **Reakciótan** (`lore.c`): az Útikalauz harmadik lapja. Egy tábla mutatja, melyik párt láttad már.
  Egy új reakció 40 garast ér, mind a 15 együtt még 600-at.
- **A természet is elem**: esőben és vízparton minden szörny vizes. Bomba, lángoló és jeges föld is
  hagy nyomot.
- **Rajtaütés** (`air.c`): amelyik tábori szörny még nem vett észre, azt közelről az első ütés 175%-kal
  éri. Akit egy csapásra leterítesz, az nem riasztja a falkáját. Hátulról, éjjel és esőben később
  vesznek észre. Éjjel viszont 12%-kal nagyobbat ütnek, és 15%-kal több tapasztalatot adnak.
- **Az elitek jellemvonásai** (`traits.c`), a 6. szinttől, a nevük előtt áll:

| Jellemvonás | Mit tesz | Mit kér tőled |
| --- | --- | --- |
| Tüskés | A gyors közeli ütés visszaszúr | Képesség vagy nagy ütés |
| Vérszívó | Az ütése gyógyítja | Gurulj el előle |
| Puskaporos | Halálakor robban | Fuss el időben |
| Falkavezér | A társai keményebbek, nagyobbat ütnek | Őt öld meg előbb |
| Burkos | Alig sebződik, amíg ép a burka | Reakció vagy villanó ütés |
| Viharos | Időnként a lábad alá csap | Ne állj meg |

- **Megfutamodás**: ha az elit vezér elesik, a harcoló falkája 3 mp-ig fut, és közben 25%-kal többet
  sebződik. Dönthetsz: előbb a gyengéket, vagy a vezért, és utána vadászol.
- **Csalogatás**: a vadonban a Puskaporos robbanása és a Viharos csapása a szörnyeket is éri, és
  tűznyomot hagy rajtuk.
- **Bosszú** (`grudge.c`): a tábori szörny, amelyik az ütésével leterít, nevet kap, szintet lép, a 8. szinttől elit
  lesz, és ott vár a táborában. A térkép mutatja. Ha újra nyer, tovább erősödik, legfeljebb három
  szintet. Aki legyőzi, ritka tárgyat, garast és sok tapasztalatot kap, három győzelem után hősit.
  Ha rögtön leütik, mielőtt megerősödne, nem jár érte jutalom. Játékosonként egy ilyen ellenség él, és csak addig, amíg a gazda játéka fut.

### Kasztok [JAVASLAT]

| Kaszt | Szerep | Fegyver | Páncél |
| --- | --- | --- | --- |
| Harcos | Bírja az ütést, közelharc | Kard, balta, pajzs | Lemez |
| Vadász | Távolsági, erősebb pet | Íj, tőr | Bőr |
| Mágus | Területi sebzés | Bot, pálca | Szövet |
| Sámán | Gyógyít és erősít | Buzogány, bot | Lánc |
| Árnyékpenge | Méreg, kivégzés, eltűnés | Tőr, kard | Bőr |
| Rúnavár | Véd, összehúz, lefog | Buzogány, balta, pajzs | Lemez |

**Képességfa [ELDÖNTVE]** Kasztonként három ág, ágonként három képesség és tíz
passzív hely. A képességek számai: `content/skills.def`, a passzívoké:
`content/talents.def`, a szabályok: `source/skills.c`, a harci hatások:
`source/talents.c`.

| Kaszt | Ágak | A nagy képességek |
| --- | --- | --- |
| Harcos | Pusztítás, Pajzs, Hadikürt | Világhasító, Vasfal, Hadizászló |
| Vadász | Íjászat, Csapdák, Vadászat | Nyílzápor, Puskaporos hordó, Falkaösztön |
| Mágus | Tűz, Jég, Arkán | Meteor, Hóvihar, Örvény |
| Sámán | Vihar, Víz, Ősök | Égiháború, Gyógyító eső, Ősök haragja |
| Árnyékpenge | Méreg, Árnyék, Pengék | Kivégzés, Éjfél, Vérszomj |
| Rúnavár | Rúna, Bástya, Föld | Rúnarobbanás, Őreskü, Hegyomlás |

- **[ELDÖNTVE]** Szintenként egy pont, összesen 50. Egy ág 30 pont, így a fő ág a
  30. szinten lehet teljes, a maradék 20 a másik kettőé.
- **[ELDÖNTVE]** A fő ágat a pontok döntik el: amelyikbe előbb kerül 15. A nagy
  képesség a 15. pont. A mellékágak 15 pontnál megállnak.
- **[ELDÖNTVE]** Ágonként két elágazás van (5 és 20 ponttól): a kettőből csak az
  egyik vehető fel. A 30. pont a mesterfok, ágonként egy saját új szabály.
- **[ELDÖNTVE]** Kasztonként egy ágban van olyan hely, ami a közeli társakra is hat.
- A képességek 3 rangosak: rangonként +15% sebzés vagy gyógyítás, a többi
  hatásnál +15% idő.
- **[KIPRÓBÁLÁS ALATT]** Az összes passzív együtt kb. másfélszeres erőt ad. Ez
  becslés a `tests/talents_test.c`-ben, nem végigjátszott érték.
- Négy képesség van a gombokon. Cserélni és a pontokat ingyen újraosztani
  bármikor lehet, csak harc közben nem.
- A manaköltség a teljes mana százaléka. Másodpercenként 2% töltődik vissza, a
  többit a jól időzített ütés, kitérés és a kombó adja.
- Azonos hatásból egy lehet valakin: két mérgezés nem adódik össze.
- Töltődő képesség nem cserélhető le a gombról.
- **[ELDÖNTVE]** A fában minden helyről látszik, hogy elsüthető-e (arany sáv, háromszög)
  vagy magától hat (menta sáv). A leírásra bökve teljes magyarázat nyílik
  (`source/skill_text.c`).

### A három nép [ELDÖNTVE]

A külső fő jegye kötött, minden más szabadon választható. A karakterkészítő első lapján alul a
három nép, a hat kaszt és a kiválasztott leírása látszik, fent a kobold. A szabályok:
`source/breeds.c`, a mozdulatok: `source/emote.c`.

| Nép | Mindig van | Innen indul | Harcban | Úton |
| --- | --- | --- | --- | --- |
| Szarvas | Szarv | Szarvasliget | Kemény koponya: 15%-kal rövidebb rossz hatások, a gurulás végén öklel | Fakoma: minden negyedik fű dupla, a füvek a térképen |
| Bozontos | Bunda | Dérfalva | Vastag bunda: +5% élet, 20%-kal kisebb fagysebzés | Nagy zsebek: négy hellyel nagyobb táska, 40-ig |
| Nagyfülű | Nagy fül | Zöldhon | Jó fül: +2% kritikus, előbb látszik a rá készülő ütés | Hallgatózó: ládák, ritka szörnyek, messzi események a térképen |

- **Mozdulatok:** aki áll, tíz másodperc után a népe módján ácsorog, aztán rágyújt. A Csapat
  fül Bulijel gombja a népe táncát indítja, a társak is látják.
- **Otthon:** a saját főváros boltjaiban 20%-kal olcsóbb minden. A lakók néha a népéhez szólnak,
  néhány küldetésben más sorok jönnek, és van, amit eleve félig készen kap.
- **Régi karakter:** a külsejéből derül ki a népe, a tábortűznél egyszer ingyen megváltoztathatja.

### Fejlődés [JAVASLAT]

- Maximum szint 50, szintenként jellemzők és egy képességpont.
- Szintlépéshez azonos szintű mobból az 1. szinten 10, a 49.-en 106 kell.
  A háromnál több szinttel gyengébb mob egyre kevesebb XP-t ad.
- A mesterségek külön fejlődnek, lásd lent.

### Felszerelés és loot [JAVASLAT]

- 8 hely: fegyver, pajzs/másodkéz, fej, test, kéz, láb, gyűrű, amulett.
- 5 ritkaság: közönséges, jó, ritka, hősi, legendás.
- Egy tárgy = **alaptípus + ritkaság + véletlen tulajdonságok**. Így 60
  alaptípusból és 40 tulajdonságból nagyon sokféle tárgy lesz, kevés rajzzal.
- Együtt játszva mindenkinek **saját lootja** esik, nincs veszekedés rajta.
- **[ELDÖNTVE]** Minden szörnynek saját táblázata van (`content/loot.def`): limlom,
  mesterséganyag, hozzá illő páncél és fegyver, meg egy ritka különlegesség. A sima
  tárgyak háromnegyede a saját kasztnak való, a többi eladó vagy ajándék.
- **[ELDÖNTVE]** A Menü fül Guide-ja vidékenként és csarnokonként mutatja, mi mit dob
  és hány százalékkal. Ugyanabból a táblázatból számol, mint a gazda.
- **[KIPRÓBÁLÁS ALATT]** A Guide másik lapja a **Szörnykönyv** (`source/bestiary.c`):
  minden szörnynek számlálója, leírása és három csillaga van (1, 25 és 100 győzelem,
  a nagyoknál és a nevesítetteknél 1, 3 és 8). A csillagért garas jár, az összes
  csillag címet ad. A játékos gépe számol, a karakterrel mentődik.
- **[ELDÖNTVE]** Négy készlet esik a főellenségektől, páncélfajtánként egy
  (`source/sets.c`). Két darab jellemzőt ad, négy a gurulást erősíti.
- **[ELDÖNTVE]** A limlom külön zsebbe megy, nem foglal helyet. Az Eladás oldalon (Y)
  minden látszik, ami nálad van, és mindennek van ára: tárgy, limlom, alapanyag,
  készlet, varázstárgy. A: egy darab, X: az egész kupac. Két gomb adja el egyben a
  limlomot és a gyengébb felszerelést. Az értékes holmira visszakérdez
  (`source/stash.c`, `source/sell_page.c`).
- Esélyek ritkaság szerint: 60%, 27%, 10%, 2,7%, 0,3%.
- **[KIPRÓBÁLÁS ALATT]** A tárgy a földre esik, fényoszloppal, és oda kell menni
  érte (`source/drops.c`). Mindenki csak a sajátját látja.
- **[KIPRÓBÁLÁS ALATT]** Minden tárgy szinthez kötött. A boltok
  (`content/shops.def`) egyszerűbb holmit árulnak, a jó loot az ellenfeleknél van.
- Kezdő garas a próbához: 60 000 (`START_GARAS`). Az éles érték még nincs meg.

### Mesterségek [KIPRÓBÁLÁS ALATT]

Hét van, egy koboldnak egy lehet. A váltás megengedett, de az új nulláról indul.

| Mesterség | Mit készít | Kis játék |
| --- | --- | --- |
| Főzetkeverő | Italok, fegyverolajok | Kavarás |
| Kovács | Nehéz páncél, fegyver, pajzs | Kalapálás |
| Szabó és bőrös | Könnyű páncél, nagyobb táska | Varrás |
| Rúnavéső | Rúnák viselt tárgyra, tárgyak zúzása | Jelrajzolás |
| Ékszerész | Gyűrű, amulett, drágakő | Csiszolás |
| Kotyvasztó szakács | Étel, a közeli csapatra is hat | Hozzávalók elkapása |
| Bütykös | Bomba, ágyú, csapda, zsebtűzhely | Sorrend ismétlése |

- **[ELDÖNTVE]** A legyőzött szörny teteméből A-val anyag nyerhető ki (`source/corpses.c`).
  Egy percig marad ott, azé, aki előbb ér oda. Akinek a mesterségéhez való, annak
  a kiírt esély jár, másnak annak 30%-a.
- **[ELDÖNTVE]** Mesterenként nyolclépéses küldetéssor van (`content/duties.def`), a Napló
  Mester sorában követhető. Minden fokhoz két újabb lépés kell, a garas mellett.
  Két egyedi receptet tanít, a végén a mester saját tárgya jár.
- Szint 1–300. A recept színe mutatja, mennyit tanít: narancs, sárga, zöld,
  szürke. Végigvinni a becslés szerint 6–8 óra.
- A jó kis játék jobb tárgyat ad. A készített holmi kicsit jobb a szokásos
  zsákmánynál, de a legjobb tárgyak a főellenségektől jönnek.
- **[ELDÖNTVE]** A tárgyakat **alkatrészekből** építed (`source/parts.c`): a fő anyag adja a
  legnagyobb szintet és a színt, a kötés egy tulajdonságot, a dísz egy **fogást**, amit
  zsákmány sosem tud. Egy képernyőn választod ki mindhármat, közben látod, mit fog tudni.
  Főnökszívvel (225. szinttől) mestermunkából legendás lesz, annyit ér, mint a bosszsákmány:
  a jobb fő anyag az alapértéket is emeli (`parts_base`), a 4. fokú a bossok holmijának 84–106%-a,
  a mesterek egyedi receptjeié legfeljebb 140%. A `craft_test` ezt minden receptre méri.
- Tanulni csak a szintedhez illő anyagból lehet: rézből 85 fölött egyre kevesebbet, 125-től semmit.
  Az építő képernyőn a tárgy nevének színe mutatja.
- Eladva a készített tárgy az anyaga 1,4–2,6-szorosát éri, a készlet az anyagához igazodó árat.
  A megrendelés annyit kér, amennyit a bére megér.
- Fogások (`source/knacks.c`): Tüzes, Fagyos, Mérges, Dupla, Rugós, Tüskés, Héjas, Fürge, Kapzsi,
  Bőkezű, Szimatoló, és a bolondosak: Beszélő, Füstölgő, Böfögő. Ugyanaz a dísz mást tud
  fegyveren, ruhán és ékszeren. Egy fogás egyszer számít, akárhány tárgyon van rajta.
- **[ELDÖNTVE]** Minden dungeonboss saját **rajzot** ad (`source/trades.c`): az első győzelem fele
  eséllyel, a harmadik biztosan. A dísz helyére kerül, egy szívbe kerül, és két fogást tud.
- **[ELDÖNTVE]** Bármelyik tárgy **szétszedhető** a Bontás lapon: anyag jár érte, és néha rájössz
  egy ugyanoda való darab receptjére. A készített tárgyból a saját részeinek a fele jön vissza.
- Tekercs gyakrabban esik, a bossoktól mindig. Amiből már nincs új recept, az két szintet tanít.
- **[ELDÖNTVE]** Italba, ételbe, olajba, bombába és szerkezetbe egy **adalék** tehető: tovább hat,
  erősebb, több lesz belőle, vagy bolondos mellékhatása van (lebegés, szivárvány, böfögés).
- **[ELDÖNTVE]** Egy **fő** (300) és egy **mellék** mesterséged (150) lehet. A melléket bármelyik
  mester megtanítja, küldetései nincsenek. A kitanult mellékből lehet fő, a régi ekkor 150-re esik.
- **[ELDÖNTVE]** **Szakosodás**: minden 25. szint egy pont, mesterségenként három ágra (a kovácsnál
  Fegyver, Páncél, Gyors kéz). A jobb felső sarokra koppintva nyílik, 60 garasért újrakezdhető.
  A kis játék minden készítésnél megmarad.
- Egyszerű dolog bárhol készülhet, komolyabb csak műhelynél. A hét mester
  műhelye Alsókortyban van. Közös műhely: Üstváros, Dértorony, Lidércfalva,
  Vulkánszáj, Utolsó Slukk, Csikkperem.
- Nagyjából 3000 lelőhely van. A sötét tájak és a portálvilágok a régi kontinensek anyagait
  adják: Éjerdő 2., Lángtorok és Túlfüst 3., Feketejég és Hamutál 4. fok.
- Recept jön mestertől, zsákmányból, elrejtett jegyzetből és kísérletezésből.
- Mindenki mindent gyűjthet. A saját mesterség anyaga dupla, a ritka anyag csak
  a mesteré. A lelőhely azé, aki előbb ér oda.
- Egyszerre egy ital és egy étel hat. A mókás italok hatását a társak is látják.
- Az anyag külön zsákban van. Ajándékozni a Csapat fülön lehet.
- A mesterség, az anyagok és a készletek a karakter mentésének részei.

Szabályok: `source/craft.c`, a gazda dolga: `source/craft_net.c`, lelőhelyek és
műhelyek: `source/nodes.c`, adatok: `content/`.

### Hátasok és kísérők [KIPRÓBÁLÁS ALATT]

Külön dolog a kettő, mindkettő Nyihaha Ubulnál vehető (`content/pets.def`):

- **Hátas:** négy földi és három repülő (bagoly, viharmadár, sárkány). A repülők
  drágák és magas szinthez kötöttek. Nyeregben és levegőben nincs harc, szobában
  nincs nyereg. A repülés csak a domborzat fölött visz, másik világba nem.
- **Kísérő:** melletted jön, és egyetlen képessége van. Egyszerre egy lehet kint.

### Szelíd társak [KIPRÓBÁLÁS ALATT]

A vadonban néha ritka színű szörny bukkan fel (`content/tame.def`, 23 faj). Ha
legyengül, elfárad és nem sebezhető: aki odalép és megnyomja az A gombot, magához
szelídíti. A társ veled harcol, a közös győzelmekből fejlődik, a 10. és a 20.
szinten megnő. A képessége a fajától függ. Nyihahánál válogathatsz közülük.

**A társak élete** (`source/pals.c`, a bolti kísérőkre is igaz): **[ELDÖNTVE]** a
társ elrakható és elővehető, és ha kint van, az alsó képernyőn látszik az élete.
**[JAVASLAT]** A gazdája sebeinek egy része rá is jut, és akit megtámad, az
visszaharap. Nyugalomban és elrakva gyógyul. Ha elfogy az élete, kidől, fél percig
pihen, aztán fél élettel magától visszajön. Végleg nem vész el.

Későbbre: a lovagolható társ hátasként is használható.

### Élő világ [KIPRÓBÁLÁS ALATT]

Időnként történik valami a játékosok közelében (`source/events.c`). Egyszerre egy
esemény van, a térképen lila pont jelzi, és minden közeli résztvevő kap jutalmat.

| Esemény | Mi történik |
| --- | --- |
| Kocsmai verekedés | Három hullám a Részeg Vakond előtt |
| Karaván | Két hullám rabló után el kell kísérni, félúton lesben áll a harmadik |
| Kóborló óriás | Vándorol a vidéken. Elit, a tetemét ki lehet fosztani |
| Libahad | Három turnus behajtó liba |
| Kincsvakond | Menekül a kincsével, 50 mp után elássa magát |
| Éjféli kereskedő | Ritka holmit árul |

Minden vadon élő fajnak saját résztája van, ahol fészkel (`source/packs.c`), a
Szörnykönyv ki is írja. A 96. fajtól a rajzuk a `source/critters.c`-ben van.

### Maffiák [KIPRÓBÁLÁS ALATT]

**[ELDÖNTVE]** Három család él a világban, közös városuk Zsebváros. Lehet velük üzletelni
és össze is lehet veszni velük. A többi szám **[JAVASLAT]**.

| Család | Főnök | Riválisa |
| --- | --- | --- |
| A Csendes Kéz | Suttogó Szilárd | Az Olajos Kanál |
| Az Olajos Kanál | Kanalas Keresztély | A Selyemzokni |
| A Selyemzokni | Selyem Szidónia | A Csendes Kéz |

- **Bandák:** családonként négy, három emberrel. Települések közt járnak, az útjukat a
  `make bake` számolja ki. A gazda mind a tizenkettőt lépteti, de egyszerre csak egy él
  szörnyként (`source/mafia.c`). A világtérképen látszanak.
- **Bizalom:** -100-tól 100-ig, játékosonként, a mentésben (`source/mafia_ties.c`). Amit az
  egyik család kap, annak a felét a riválisa rossz néven veszi, de ettől még nem támad.
- **Üzlet** a bandával vagy a főnökkel: munka, húsz perc védelem, feketepiac 10
  bizalomtól, boríték. 50 bizalomtól vagy védelem alatt beszállnak a harcodba.
- **Harag:** ha megütöd vagy megsérted őket, -30 alatt meglátásra támadnak, városon
  kívül. A verekedés a közelben lévő társaknak is szól, a viszony nem. Békét a főnöknél
  lehet venni.
- Csomagszállítás közben a megbízó riválisa a csomagért jön.
- Amíg nincs harag, a banda nem célpont, és véletlen ütés sem éri. Aki befogja és
  megüti, az szándékosan teszi.

### Vándorló kalandorok [KIPRÓBÁLÁS ALATT]

Tizenhat állandó kobold járja a vadont (`source/rovers.twl.c`), és nagyjából úgy játszik, mint mi.
Mindegyiknek saját neve, faja, kasztja, jelleme és külseje van (`source/rover_ties.c`).

- **Mikor és hol:** véletlen. Óránként nagyjából nyolcszor fut beléjük az ember, egyszerre
  legfeljebb kettő van a közelben. Mindig a ködön túl jelennek meg és ott tűnnek el.
- **Mit csinálnak:** tábort irtanak, vándorolnak, tűznél pihennek, cigiznek, gyűjtögetnek,
  menekülnek. Harcban feltöltött ütés és gurulás is van, és néha kidőlnek.
- **Nem zavarnak:** nincs róluk értesítés, maguktól nem nyitnak ablakot, és az A gombnál
  minden más megelőzi őket. A játékos szörnyét nem ölik meg, a zsákmányát nem viszik el, és egy
  táborból csak pár szörnyet vernek le. Városban, csarnokban és dungeonben nincsenek.
- **Emlékezet:** játékosonként, a mentésben: viszony -100-tól 100-ig, hányszor találkoztatok, és
  mi volt a legutóbbi fontos dolog. A köszönésük ebből jön. A tartozás és a lopás addig él,
  amíg nem rendezitek.
- **Amit tehetsz velük:** felsegíted, kizsebeled vagy otthagyod, ha kidőlt. Különben cigi, hírek,
  beszólás. A Zseb embere kölcsönkér és kamattal ad vissza, a Csel embere néha meglop, a haver ajándékot ad.
- **Fejlődés:** a szintjük a játékoséval nő, a felszerelésük vele együtt cserélődik.
- **Ismerőseim:** a jellem ablakából nyílik. Itt állítható be a gyakoriság is: Néha,
  Gyakran, Soha. Csapatban a gazdáé számít.
- A kódjuk a DSi többletmemóriájában van (`source/rovers_door.c`), ezért sima DS módban nincsenek.
- Társnak nem szegődnek, és dungeonbe nem jönnek. Ezt külön kell eldönteni.

### Megbízások [KIPRÓBÁLÁS ALATT]

Minden fogadóban és reptetőmesternél akad valaki, akinek baja van. A játék tizenkét
megbízóból és a környékből rak össze három-öt lépéses láncot: vadászat, szállítás,
felderítés (`source/jobs.c`, `source/errands.c`). Lépésenként fizet, a végén tárgyat is
ad. Egyszerre egy megbízás és egy családi munka fut, a Napló „Munkáim” sorában.
A bért a gazda fizeti (`source/wages.c`), de hogy a munka kész-e, azt a játékos gépe
mondja meg, ahogy a bestiáriumnál is.

### Kobold-odú [KIPRÓBÁLÁS ALATT]

Alsókortyban mindenkinek saját odúja van (`source/den.c`): tizenhat bútorhely,
trófeák a legyőzött urakról, és egy próbababa a saját festett páncéloddal. A
kapunál választható, kihez mész be, így egymást is meglátogathatjátok.

### Kocsmai játékok [KIPRÓBÁLÁS ALATT]

Mind a hét kocsma asztalainál három játék van garasért (`source/tavern.c`):
huszonegy kockával, ivóverseny és libafuttatás. **[ELDÖNTVE]** Mindegyik négy
főre szól. Az üres helyekre törzsvendégek ülnek, ezért egyedül is játszható. A
kassza a négy tét, a győztes viszi, holtversenyben osztoznak.

### Kaszinó [KIPRÓBÁLÁS ALATT]

- **Két helyen:** az alsókortyi Arany Csikk Kaszinóban az elejétől, és a hamuföldi Piros
  Kaszinóban. Az asztalaik közösek, a másikban ülőkkel is együtt játszotok.
- **Zseton:** a pénztárnál garasból váltható, oda-vissza egy az egyben. A karakterrel
  mentődik, 99 999 999-ig nőhet, és annyi váltható vissza, amennyi garas elfér. Aki
  100 alá fogy, naponta egyszer 200-at kap ingyen. A tét 10 és 5000 között van.
- **Képernyők:** a látvány mindig fent van (kerék, asztal, tábla), lent a saját tét,
  lap és gombok.
- **Rulett:** európai, egy nullával, minden szokásos téttel. Mindenki ugyanarra a posztóra
  rak, a társak zsetonja a saját színükben látszik. 25 másodperc, vagy ha mindenki kész.
- **Blackjack:** hat pakli, duplázás, szétosztás, biztosítás, a blackjack 3:2-t fizet,
  az osztó 17-nél megáll.
- **Póker:** Texas Hold'em egymás ellen négy helyre, három vakszinttel. Az üres helyekre
  eltérő természetű gépek ülnek, ez kikapcsolható. A ház a flop utáni kasszákból 5%-ot vesz el, felső határral.
- **Három nyerőgép, mindegyik saját kobold figurákkal:** Kobolimposz (három őskobold segít,
  az üres tábla bónuszt ad), Csatornabanda (egy járgány gyűjti a bandát), Csikkonomikon (a
  nyerők töltik a könyvet). Mérve 96%-ot fizetnek vissza. A bónusz a tét százszorosáért meg is vehető.
- **Együtt a gépnél:** a társ pörgetése nézhető, saját téttel be is lehet szállni, és egy
  gombbal saját géphez lehet ülni.
- A gazda sorsol és számol. A nyerőgépnél csak egy mag utazik, abból mindenki ugyanazt látja.
- A kaszinó képernyői a DSi többletmemóriájában vannak (`source/casino_door.h`), mert a DS mód
  3,5 MB-ja betelt. DS módban a kaszinó zárva tart, a játék többi része megy.

### Alsókorty és a küldetésadók [KIPRÓBÁLÁS ALATT]

A főváros a kezdőhely (`content/places.def`). A lakók és a boltok:
`source/town.c`, a mellékszálak: `source/journal.c`. Az új feladatot a
küldetésadónál kell elvállalni és annál leadni, akit a Napló ír.

| Ki | Hol | Mit ad |
| --- | --- | --- |
| Bögre Mama | Részeg Vakond | Az eltűnt kecske, Zöldhon első küldetéssora |
| Kovász Karcsi | Pékség | Az elszabadult sütik |
| Kampó | Főtér | Gá |
| Magányos Dezső | Céhház | Közös munka társakkal |
| Kormos Ilka | Kovács | Fegyver nemesítése garasért |

A város öt negyedből áll, 64×64 mezőn: az óváros a főtérrel, a Bögrekikötő, a
Lánghajlék tere a székesegyházzal, az Adósnegyed a Füstkapuval, és a kapun túli
rét. Kilenc épületbe és a csatornába lehet bemenni.

A városban és környékén nyolc titok van, a Csapat fül számolja őket.

A küldetések párbeszédei a `content/quests/` alatt vannak, közvetlenül a küldetésük
mellett: egy a felvételhez, egy a leadáshoz.

### Dungeonök [KIPRÓBÁLÁS ALATT]

**[ELDÖNTVE]** Tizenkét dungeon, mindegyik saját, többtermes alaprajzzal (`source/delve.c`).
Az elsők 5–8 percesek, a végjáték dungeonjei kb. 20 percesek: a szinttel nő a termek száma.

- **Bossok:** mindegyikben egy főboss és egy vagy két kisboss van. Az egyik kisboss teljesen saját
  alak, a másik egy ismert szörny felnagyított, feldíszített változata. A kisbossnak egy trükkje és
  fele akkora élete van. A főboss a saját, nagyobb termében áll, és 60, majd 30% életnél új
  szakaszba lép. A termét a kisbossok halála nyitja.
- **A halottak halottak maradnak:** amíg a menet él, senki nem támad fel, a játékos halálától
  sem. Ki lehet menni eladni, és vissza lehet jönni ugyanoda. Új menet csak a kapuban, külön
  gombbal indul.
- **Halál:** az utoljára legyőzött bossnál ébredsz. Akivel épp harcoltál, annak visszatelik az élete.
- **Őrök:** kettő-négy fős vegyes csapatok, szerepekkel: szívós, lövész, gyógyító. Egy részük járőrözik.
- **Csapdák:** tüskék, lángcsövek, beszakadó padló, guruló hordó. Az ütemüket ki lehet lesni,
  gurulással át lehet jutni rajtuk.
- **Feladatok kapukkal:** a rúnák, a gyűjtés, a kör és a két kő zárt kaput nyit. Nem minden teremben van.
- **Zárt kapuk [ELDÖNTVE]:** a rács elé érve mindkét képernyő kiírja, mi nyitja: melyik feladat, vagy melyik kisboss él még.
- **Kijárat [ELDÖNTVE]:** a főboss halála után Füstike, a tündér várja a termében. Az A gombra kivisz a kapu elé,
  mindenkit külön. Az útmutató és a térkép is őt mutatja, ha közelebb van, mint a bejárat.
- **Titkok:** repedt fal mögötti terem és zárt láda, amit az első kisboss kulcsa nyit.
- **Zsákmány:** minden bossnak saját listája van, a Guide is mutatja.
- **Térkép:** az alsó képernyőn a bejárt termek rajzolódnak ki, a bossokat koponya jelzi.
- **Beszólások:** a bossok a harc elején, szakaszváltáskor és a haláluknál szólnak, a játék nem áll meg.

Az urak csapása a talajon látszik. A Vámház, a Behajtóiroda és a Záróra ura óriás, nem
kábítható, és kétszer segítséget hív: addig sebezhetetlen.

Egyszerre egy dungeon él, azé, aki elkezdte. Aki közben egy másikba lép be, annak kiírja,
hogy előbb a társai végeznek. Aki végzett, vagy fél perce mozdulatlanul áll bent, az nem
tartja fel a többieket.

**[ELDÖNTVE]** Az ajtóban két változat közül lehet választani (`source/trial.c`). Aki
másodiknak ér oda, az elsőét kapja.

| | Egyéni | Csapat |
| --- | --- | --- |
| Kinek | Egyedül is végigvihető | Két ügyes játékosra szabva, hárman könnyebb |
| Főellenség | Gyengébb | Egyedül is kétemberes az élete |
| Zsákmány | Sima tárgyak | Készletek, egyedi fegyverek, szív |

A Csapat változat próbái: a főellenség foglyot ejt, akit egy társ mellé állva szabadít
ki (különben 15 mp alatt elfogy az élete). Hosszú varázslatba kezd, amit két játékos
képessége tör meg. Négy perc után bőszül, és háromszorosát üti.

**[ELDÖNTVE]** A Záróra egyedül is végigvihető. Egyedül a két követ
felváltva kell megérinteni, a Záróra és az alvilági csarnokok ura pedig az Egyéni
változatban 10 szinttel gyengébb, és kevesebb az élete is (`source/trial.c`). Ketten a
köveken egyszerre kell állni. Dezső feladataihoz továbbra is társ kell.

Minden úrnak saját trükkje is van (`source/tricks.c`), és mindegyikre más a jó
válasz. A teendőt az alsó képernyő kiírja. Trükk és csapatpróba sosem fut egyszerre,
mert a fogoly nem tudna felelni rá.

**Végjáték:** az 50. szinttől a csarnokok kapujában fokozat választható, 1-től
10-ig (`source/grades.c`). Mindig a legjobb teljesített utáni nyílik meg. A
magasabb fokozat erősebb ellenfeleket és jobb zsákmányt ad, és hetente váltó
különös szabály él benne, az 5. fokozattól kettő. Az Egyéni és a Csapat változatban
is választható, de legendás ráadás csak a Csapatban jár.

**Kincses térképek [KIPRÓBÁLÁS ALATT]** (`source/maps.c`): a 35. szinttől a csarnokok
urai, a kincsvakond és a nevesítettek térképet ejthetnek. A térkép egy szint (35-60)
és egy mag, a magból jön, melyik csarnokba visz, ki az ura, kik az őrei, mi a
feladata és a különös szabálya. **Az alaprajz a csarnoké marad, csak a tartalma
véletlen.** A lap csak a győzelemkor fogy el, és mindenki, aki ott volt, egy ugyanolyan
vagy legfeljebb hárommal magasabb szintűt kap. Az 50. szint felett az ellenfelek a
fokozatok szerint erősödnek. Hat lap fér el, a Menü fülön a Térképek gomb mutatja,
hová szólnak. Ez tölti ki a 40-50. szint közötti részt.

**Legendás fegyverek:** mindegyiknek van egy képessége, ami a játékmódot
változtatja meg, nem csak a számokat (`content/powers.def`).

### Csapat [KIPRÓBÁLÁS ALATT]

- Közeli társsal több az XP, és a közös győzelmek a kötelék öt szintjét
  építik: szintenként +5% XP és +2% sebzés egymás mellett.
- Az elterült társ mellé állva két másodperc alatt felsegíthető.
- **[ELDÖNTVE]** Aki a vadonban társ nélkül esik el, a legközelebbi településen vagy
  fogadóban tér magához (`rest_for`). Csarnokban és szobában marad a helyén.
- Az elterült társ fekve látszik, fel is kapható, és arrébb vihető (`source/lug.c`).
  Aki viszi, lassabb, és nem tud ütni. Amíg viszik, a felsegítése áll, ezért
  biztonságos helyen le kell tenni.
- **Nagy térkép** (`source/chart.c`): húzható, kétszeres lépésekben nagyítható, és
  nyolcféle jel külön kapcsolható rajta (küldetés, bolt, mester, lakó, átjáró, dungeon,
  csapat, esemény). A bent lévő lakók és társak a házuk ajtajánál látszanak, egy ház
  egy jel. Messziről a `data/world.bin` kész világképéből rajzol, közelről a valódi
  mezőkből. A tájak közepét a `lands[]`, a világokat a `spots[]` adja a rajz mezőiben,
  ezért velük együtt költöznek. Közelebbről az út menti fogadók is látszanak. A szűrő a mentésben a `map_hidden`, a kerek térkép is ezt nézi.
- **Névtáblák és hangok** (`content/folk.def`, `source/nameplate.c`, `source/voice.c`):
  minden lakónak egy sora van a nevével, a foglalkozásával és a hangjával. Új lakóhoz
  új sor kell, a teszt szól, ha hiányzik. **[ELDÖNTVE]** A lakók egyelőre némák, mert
  sem a felolvasás, sem a halandzsa nem szólt jól. A kód megvan, a `VOICE_ON` kapcsolja be. A társak fölött a nevük, kasztjuk és szintjük áll.
- A térképekre a Toll gombbal rajzolni lehet, három színnel (`source/ink.c`). A rajz
  a karakterrel mentődik, és **[ELDÖNTVE]** a csapattársak is látják.
- A Csapat fülön egy társhoz vagy haza lehet ugrani.

### Kasztküldetések [KIPRÓBÁLÁS ALATT]

Mind a hat kasztnak saját, kilencrészes története és mestere van (`content/quests/kasztok.def`).
Hatszoros Hugó a Céhházban ajánlólevelet ad, onnantól az alsókortyi mester folytatja, az 5.
szinttől a 42.-ig. Csak a saját kaszt veheti fel, pontosan az ajánlott szinttől. A feladatok a
kaszt játékmódjára épülnek: képességek, kombó, kitérés, félbeszakítás, érintős játékok,
csarnokok. A negyedik rész hősi ékszert, a kilencedik legendás fegyvert ad saját képességgel.
Ez a tizenkét tárgy sehonnan máshonnan nem szerezhető meg. Az állása a Napló „Kaszt" sorában
látszik, a gombja a térképen megmutatja a következő szereplőt.

### Városi megrendelések [KIPRÓBÁLÁS ALATT]

Alsókortyon kívül nyolc városban van egy mester (`source/orders.c`), aki naponta egy
megrendelést ad a játékos saját mesterségéhez: egy ismert recept készletét vagy anyagát kéri.
A bére a következő szint XP-jének 6%-a, garas és egy mesterségszint, városonként naponta egyszer.

### Küldetések [ELDÖNTVE]

Nincs rögzített főtörténet. Minden vidéknek saját küldetései vannak: 2-3 rövid sor más-más
szereplőktől, mellettük különállók, mind az ottani élethez kötve. A világ az első perctől
nyitva áll, a térkép az ajánlott szintet írja ki. Mindennel lehet szintet lépni, így egy
új karakterrel más úton is végig lehet menni.

A küldetések és a párbeszédeik: `content/quests/*.def`, a szabályaik: `source/journal.c`, a
játékos oldala: `source/quests.c`, a jutalom a gazdánál: `source/prizes.c`.

| Szint | Vidék | Mit tesz ott a füst |
| --- | --- | --- |
| 1-9 | Zöldhon (Nagyfülű), Szarvasliget (Szarvas), Dérfalva (Bozontos) | Nevetős; beszélnek a fákkal; lelassulnak |
| 9-18 | Éjerdő, Aranyerdő, Zsebváros | Paranoia; falánkság; összeesküvés |
| 17-27 | Hamuföld, Alvilág, Borostyánlépcső és Vihartű | Túlpörgés; filozofálás; időzavar |
| 26-36 | Szomjas-sivatag, Lángtorok, Túlfüst | Délibáb; túl sok önbizalom; lebegés |
| 35-44 | Pöfetegdzsungel, Tengerfenék, Fagyperem | Közös gombatudat; éneklés; hallgatás |
| 43-50 | Feketejég, Hamutál | Szellemek; teljes kiütés |

- **Kész [KIPRÓBÁLÁS ALATT]:** mind a tizenhét vidék (280 küldetés) és mind a tizenkét dungeon
  két-két küldetése, a hat kaszt (54 küldetés) és a hét mesterség története, és az 50. szint
  utáni tartalom.
- **Hírnév:** minden vidék közösségénél külön gyűlik (`source/renown.c`): Idegen, Ismerős, Haver,
  Cimbora, Családtag. Minden leadott küldetés ad, a legtöbbet a csapatküldetés. Havertól az ottani
  boltok 5, 10, majd 15%-kal olcsóbbak. A kezdő nép a saját fővárosában eleve Ismerős.
- **Napi küldetés:** az 50. szinten minden vidék naponta egyet újra kér abból, ami már megvolt,
  mert elfelejtette. Garast és hírnevet ad, a hírnévvel többet.
- **Kész vidék:** ha egy vidék minden küldetése megvan, garas, egy kasztnak való tárgy és egy cím
  jár. A cím a társak feje fölött a kaszttal felváltva látszik. Mind a tizenhét után külön cím van.
- **Kemény csapatküldetések:** négy háromrészes sor pontosan az 50. szinttől (`content/quests/csapat.def`),
  egyszerre három vén szörnnyel vagy tizennyolc támadóval. A végén legendás tárgy választható.
- **DS mód:** a párbeszédek és a lakók csevegése a DSi többletmemóriájában van (`source/dialog_text.twl.c`, `source/town_talk.twl.c`),
  mert a DS mód memóriája betelt. DS módban a küldetések ugyanúgy mennek, de párbeszéd
  helyett csak a történet és a cél sora látszik.
- **Dungeonküldetések:** a térkép a kapuhoz visz. Naponta az első győzelem minden dungeonben
  nagy bónusz: a következő szint 45%-a és garas, a kapu ki is írja (`source/daily.c`). A nap
  a gép órája szerint éjfélkor vált. A magas szintű karakter a gyenge dungeonben ehhez képest keveset kap.
  Csarnokban a küldetés holmija mindig leesik, mert ott véges sok szörny van.
- **Napló:** egyszerre 16 küldetés, bármelyik eldobható. Az adók fölött `!`, a leadásnál `?`.
- **Teendők [ELDÖNTVE]:** a Napló elején a leadható küldetések állnak, utánuk a többi közelség szerint,
  a lejártak leghátul. A sor végén a távolság gomb is: egy bökés, és azt követed. A lapon ugyanaz a
  mondat mondja meg a következő lépést, mint a felső képernyőn, és látszik, hányadik része a sorozatnak.
  A térképen arany kereszt jelzi a többi felvett küldetés helyét. Ha a követett küldetés elfogy, a játék
  a sor elejéről választ újat, és szól, ha egy leadható gazdája mellett mész el (`source/agenda.h`).
- **Fajták:** ölés, szörnyből eső holmi, nyúzás, gyűjtögetés, nyomkövetés, beszélgetés, időre
  szállítás, kísérés, védekezés hullámok ellen, idézett ellenfél, világesemény, érintős játék.
- **Jutalom:** a kicsik garast és italt adnak, a sorok vége három tárgyból egyet.
- **Csapat:** ami az egyiknek sikerül, a közeli társnak is, ha nála is fent van. A társ új
  küldetését egy bökéssel én is elvállalhatom.
- **Régi mentés:** a szint és a holmi marad, a küldetések állása törlődik.
- **Tapasztalat:** a `tests/journey_test.c` számolja, hogy a vidékek a szintsávjuk
  végéig elvisznek-e. Aki egynél több szinttel le van maradva a társaitól, 25%-kal többet kap.

**Egyértelmű küldetések [ELDÖNTVE]** (`source/quest_guide.c`, `quest_props.c`)
Minden küldetés helyén az a tárgy áll, amiről szól: kád, széf, gong, oltár, láda.
Fölötte lebegő nyíl és felirat, alatta fénykör. A felső képernyő sora mindig
megmondja, mi a teendő és hány méter az út odáig, a célt magas fényoszlop jelzi. A
keresett szörnyek feje fölött piros nyíl van. A célszöveg a tárgyat és a mozdulatot
nevezi meg ("Üsd meg a gongot, és verd le a bérgúnárt!").

**Az út a célig [ELDÖNTVE]** (`source/route.c`, `trail.c`, `footing.c`) A követett küldetéshez
halvány arany nyílhegyek vezetnek a földön, és a fényoszlop mindig a következő kanyarban áll,
a végén a célnál. A nyom úton és ösvényen megy, csak a célhoz legközelebbi ponton tér le, és
mindenhol járható: sziklát, kerítést, házat megkerül. A `make bake` kiszámolja, melyik mezők
közt nincs átjárás (`tools/walk.c`), és ahova csak leesve lehetne bejutni, oda nem tesz tábort.
Ha a játékos egy fennsíkon vagy
hegyoldalon áll, ahonnan sétálva nincs út, a nyom a legrövidebb lecsúszós kijáratot mutatja. Ahol egy parton vagy párkányon közel van a kiút, csak nem oda-vissza járható, ott nem kerül több száz mezőt, hanem arra visz.
A `tests/route_test.c` minden szabadtéri küldetéshez végigmegy a nyomon, ugrás nélkül.

**Az A gomb [ELDÖNTVE]** Ha a játék kiírja, hogy "A: valami", akkor az A csak azt
csinálja, és elengedésig nem lehet belőle ütés. Ha közben rád támadnak, az A üt, és
a hely azt írja: "Előbb rázd le a szörnyeket!"

**Érintős kisjátékok [KIPRÓBÁLÁS ALATT]** (`source/quest_game.c`) Egyes küldetések
végén a legyőzött ellenfél teteménél vagy egy helyszínen az alsó képernyőn kell
dolgozni. **[ELDÖNTVE]** A kisjáték mindig a küldetés történetéhez illik, és ahol
lehet, a megoldás kulcsa a felső képernyőn látszik:

| Kisjáték | Mit kell csinálni | Fent |
| --- | --- | --- |
| Gatyahalászat | Kidörgölni a gatyát a nyálkából, mielőtt visszafolyik | Átlátszik, hol van |
| Hideg szív | Kikalapálni a szívet a jégből | Dereng a helye |
| Aláírásra kész | Összerakni a csontvázat | Melyik színű csont hova való |
| Idegen poggyász | Bőrönd számzára | A kód |
| Csúszós bőr | Egyenletes tempóban lehúzni | A tetem |
| Sorompófestés | Kifesteni a sorompót | A minta |
| Alvó vendég | Kicsenni a kulcsot | Kinyitja-e a szemét |

A többi (`source/story_game.c`):

| Kisjáték | Mit kell csinálni | Fent |
| --- | --- | --- |
| Emlék | Kirakni a kilenc darabot | Az ép kép |
| Lámpás | Sötétben fénnyel keresni | Mit keresünk |
| Fantomkép | Szemet, szájat, sapkát választani | Három tanú rajza |
| Dob | Ütemre ütni | A következő ütések |
| Harmonika | Húzással behangolni | A két hullám |
| Csövek | Elforgatni, míg összeér | A nyomás |
| Tálca | Egyensúlyozni | A tálca dőlése |
| Üst | Hozzávalókat húzni, aztán körbekeverni | A recept |
| Széf | Tárcsát tekerni | A mutató, ha közel jársz |
| Rúna | Egy vonallal lerajzolni | A rúna |
| Csillagkép | Összekötni a csillagokat | A minta |
| Aláírás | Vonalon maradva aláírni | Mit ne tegyél |

A nyom követése (tollak) is küldetéstípus.

Világeseményen részt venni is lehet küldetés, lásd az Élő világ részt.
Ha a küldetés tábora kiürült, a nyíl a következő élő táborhoz vezet. A több ellenfelet
kérő dungeonküldetésekbe bent bármelyik szörny beleszámít, így egy menet elég. Ha a
dungeon már üres, a kapuban új menetet kell kérni, ezt a játék ki is írja.
A tools/robot/ robotjai az igazi gombokkal végigjátsszák az összes küldetést.

## Világ [JAVASLAT]

Végső cél 3 kontinens. Egyik a másik után készül el, nem párhuzamosan.

| Kontinens | Hangulat | Szint | Városok |
| --- | --- | --- | --- |
| Zöldhon | Erdő, falvak, bányák, délen gombadzsungel | 1–18, a dzsungel 35–42 | 4 |
| Hamuföld | Vulkán, romok, délen sivatag | 18–35 | 3 |
| Fagyperem | Hó, jég, befagyott flotta | 42–50 | 3 |

**Elrendezés [ELDÖNTVE]:** három kontinens, köztük tenger. Nyugaton Zöldhon, az Éjerdő,
az Aranyerdő és a Pöfetegdzsungel, keleten Hamuföld, a Lángtorok és a Szomjas-sivatag,
északon Fagyperem és a Feketejég. Alsókorty a nyílt tengerre néz. A tájak egymásba
olvadnak, vagy hegylánc és folyó választja el őket. Túlfüst és a Hamutál külön világ.

**Méret [ELDÖNTVE]:** a bejárható terület a korábbi hússzorosa. Egy vidéken átfutni
másfél perc, bejárni 10–15. A fák 4–6 kobold magasak, néhány óriás a tízet is eléri, a
házak kétszer akkorák. Vidékenként több névvel jelölt résztáj van, belépéskor felirat
köszönt. A messzi hegyek párás sziluettként látszanak, vidékenként más az időjárás.

**Utak [ELDÖNTVE]:** széles, lámpás főutak kötik össze a településeket, a
kereszteződésekben nyíl mutatja a két legközelebbit. Keskeny ösvények visznek a romokhoz, a
természeti csodákhoz és a mobtanyákhoz (`content/sites.def`). **Meredek hegyoldalra nem
lehet felfutni** (`source/slope.c`): visszacsúszol, az ugrás sem segít, az út felvisz. Kivétel a
gödör, ahonnan máshol nincs kiút: abból lassan ki lehet kapaszkodni. Ezeket a `make bake` keresi meg:
minden mezőről, a játék igazi mozgásával próbál kijutni (`tools/escape.c`).

**Utak és hidak [ELDÖNTVE]:** minden út és ösvény végig járható, ugrás nélkül, mindkét
irányba. A `make bake` előre kiszámolja a magasságukat (`tools/lay.c`): a hegyen bevágás, a
völgyben töltés viszi őket. A víz fölött egyenes **fahíd** áll, cölöpökön, kötélkorláttal
(`source/bridges.c`, a képe `source/bridge_draw.c`): a vége pontosan az út magasságán fekszik,
a korlátján csak ugorva lehet átlépni, alatta át lehet úszni. Ahol út érkezik egy
helyszínhez, a kerítésen rés van. A `tests/road_test.c` minden utat végigfut.

**Fogadók és repülőjárat [ELDÖNTVE]:** az utak mentén 56 fogadó áll, tűzzel, itallal és a
vidék szintjéhez illő bolttal. Minden településen reptetőmester vár: garasért elvisz egy
madár a már felfedezett településekre. Másik világba nem megy
(`source/rests.c` a szabály, `source/wayhouse.c` a játékos oldala).

**Fogadalmak [KIPRÓBÁLÁS ALATT]:** a fogadósnál és a reptetőmesternél egy önként vállalt nehezítés
választható, egyszerre egy. Amíg él, az ölésekért több XP és garas jár, a küldetések jutalma nem változik.
Száraz torok: ital és gyógyító étel nem gyógyít, +15%. Papírbőr: az élet 65%-a marad, +25%. Éjjeli műszak:
éjjel +15%, nappal a szabad ég alatt -50%. Letenni is csak fogadóban lehet, és szintenként
csak egyszer lehet esküdni (a legfelső szinten bármikor), hogy ne lehessen napszakonként váltogatni. A gazda tartatja be
(`source/vows.h`). Mérve a 12. szintről, 40% ügyességgel: az első kettő négyszer-ötször annyi halállal és
nagyjából másfél szinttel több haladással jár.

**Döntések [KIPRÓBÁLÁS ALATT]:** tíz küldetés leadása után választani kell két-három út közül. A
választás azonnal ad valamit (garas, anyag, családi bizalom, vagy semmi), és egy későbbi küldetés után
visszatér: az érintett emlékszik rá, és ékszert, anyagot vagy garast ad érte. Minden másodszor azóta a
köszönésében is felemlegeti. Van út, ami csak egy korábbi döntés után nyílik ki. A B gombbal elnapolható,
a Napló **Döntéseim** sorából később is megválaszolható, a régi mentésekben is.
- **Tíz ékszer** csak így szerezhető meg, döntésenként a kettőből az egyik. Mindegyik más játékra jó:
  ép vagy félholt ellenfélre, falkára, rajtaütésre, gurulás utáni ütésre (`source/boons.c`).
- **Jellem:** minden választás Szív, Zseb vagy Csel. Három egyforma után jár a jellem **rúnája**, amit a
  Döntéseim lapon lehet a kézben lévő fegyverre vésni. A régi rúna helyére kerül, és gyengébb
  számot ad nála, viszont hatása van. Mindhárom rúnát csak az éri el, aki tudatosan osztja el a döntéseit.
- **Hat rejtett rúna:** ha két jellemből is megvan a három döntés, a páros rúnájuk nyílik ki, hat egyforma
  döntés után pedig a végleté. Van köztük, ami a félretett garasból csinál erőt, tehát költeni vagy
  gyűjteni is döntés. Fegyverenként egy rúna fér fel, úgyhogy mindig választani kell.
  Mérve a 12. szintről: egyik rúna és ékszerpár sem változtat fél szintnél többet a haladáson.
- **A híred** (`source/repute.c`): a jellem mindenkinél visszajön, egyetlen kör szerint. A Szív népe nem bírja
  a Zsebet, a Zsebé a Cselt, a Cselé a Szívet, tehát mindenkinek tetszeni nem lehet. A fok -3-tól 3-ig tart:
  a kedvelt döntések száma mínusz az utáltaké.
  - *Vidékek:* mind a tizenhét egy jellemet tisztel. Fokonként 5 hírnévpont jár vagy vész el, és a hírnév
    a bolti árakat is viszi. A lakók is szóba hozzák, amit hallottak rólad.
  - *Családok:* a Csendes Kéz a Cselt, az Olajos Kanál a Zsebet, a Selyemzokni a Szívet bírja. Fokonként 5%-kal
    olcsóbb vagy drágább a védelem, a boríték és a béke, a munka bére is ennyivel mozdul.
  - *Eskü:* legalább 2-es fok és 50 bizalom kell hozzá, a főnöknél. Egyszer lehet, egy családnak, örökre. Jár érte a
    család pecsétje (egyedi ékszer), féláron a védelem és teli bizalom, a riválisuk viszont ellenség lesz.
    Mérve a 12. szintről: egyik pecsét sem változtat fél szintnél többet a haladáson.
- A választás előtt nem látszik, melyik jellemhez tartozik, és mi lesz a vége. A szövegek és a jutalmak:
  `source/fate_table.c`, a szabály: `source/fates.c`, az ablakok: `source/fates_ui.c`.

**Sötét tájak [KIPRÓBÁLÁS ALATT]:** Az Éjerdőben
nincs nappal, a Lángtorok vulkán, a Feketejégen befagyott flotta áll. Saját
lényeik, településük és fényük van.

**Portálvilágok [KIPRÓBÁLÁS ALATT]:** kétféle kapu, két külön világ. A Füstkapu
Túlfüstbe visz, ahová minden kifújt füst felszáll. A Parázskapu a Hamutálba,
ahol a világ összes csikkét elnyomták.

**Dél, Alvilág, Tengerfenék [KIPRÓBÁLÁS ALATT]:** az Aranyerdő, a Szomjas-sivatag
és a Pöfetegdzsungel a kontinensek távolabbi felén van. Az Alvilág minden földrész alatt
összeér, a Tengerfenék tavi és tengeri örvényeken át nyílik.

**[KIPRÓBÁLÁS ALATT]** A térkép a járható úton vezet (`source/route.c`): a céltól
visszafelé árad szét, képkockánként legfeljebb 700 mezőt. Új kaput magától megtalál.

**[ELDÖNTVE]** Minden táj és kapu nyitva van az első perctől. Aki túl korán megy valahova,
azt az ottani szörnyek beszélik le róla.

Felépítés **[ELDÖNTVE]**: folyamatos világ, menet közben számolva, mindig csak a
játékos környéke van kibontva. A kézzel rajzolt helyek (`content/pieces.def`,
`content/world.def`) a kontinenseken szétosztva állnak, köztük a vadont a gép növeszti. A dungeonök külön terek lehetnek.

Dungeonök **[ELDÖNTVE]**: elhagyott koboldbánya, izzó gombabarlang, sötét
kripta, lávás mélység.

**[ELDÖNTVE]** Fantáziadús, nagyon durva és abszurd humorú, felnőtteknek szóló
világ: a koboldok cigiznek, isznak, bordélyba járnak és tavernákban buliznak.

**Háttér: a Nagy Füst.** Ősi füst sodródik a világ fölött, minden tájon más fű nő, és mindenhol
másképp vannak elszállva. Nincs válság és nincs világmentés, ez a hétköznap.

Részletek: [vilag/VILAG.md](vilag/VILAG.md) (hangulat, helyek, szereplők,
látvány).

## Zene

- **[ELDÖNTVE]** Tiszta fantasy, visszafogott háttérzene, DS-es hangmintás modulokból
  (Maxmod). Minden dallam saját.
- **[ELDÖNTVE]** Mind a 13 tájnak, Alsókortynak, a kocsmáknak és a csarnokoknak külön,
  egymástól független zenéje van, 2-3 perces körökkel. A táj és a zene párosítása a
  `source/songs.c`-ben, a leírásuk a [vilag/VILAG.md](vilag/VILAG.md) „Hang” részében.
- **[ELDÖNTVE]** Éjjel ugyanannak a zenének egy halkabb, ritkább változata szól. Az Alvilágon
  és a Tengerfenéken nincs napszak, ott egy változat van.
- **[ELDÖNTVE]** Rendes harcnál nem vált a zene, csak a főellenségnél.

## Karakterek és mentés

- **[ELDÖNTVE]** Konzolonként hat karakter, a választó egy tábortűz: a koboldok
  körülötte ülnek, a kiválasztott feláll. Törölni a név visszaírásával lehet.
- **[ELDÖNTVE]** Új karakter 1. szintről, alap cuccal és egy képességgel indul.
  Képességpont szintenként egy jár. A 12. szint alattiak
  gyengébb ellenfelekkel harcolnak, a Bányarém a csapat legerősebbjéhez igazodik.
- **[ELDÖNTVE]** Automatikus mentés 5 percenként, kis ikonnal, mert a kártyára írás
  megakasztja a játékot. Harcban legfeljebb 10 percig vár. A Menü fülön Mentés gomb
  van, a START és a közös láda azonnal ment. Csarnokból, harcból kilépve biztonságos helyen folytatod.
  A limlomzseb és a mester küldetéssora is a mentés része.
- **[ELDÖNTVE]** Közös láda Alsókortyban, 40 tárgynak.
- Minden fájl két példányban van, felváltva íródnak, ellenőrző összeggel: ha írás
  közben elmegy az áram, az előző állás él. Sérült mentést a játék jelez, újabb
  változat mentéséhez nem nyúl.
- A mentés formátuma: `source/save.h`. A `SaveHero` csak a végén bővíthető, vagy
  növelni kell a `SAVE_VERSION`-t, és átalakítani a régit. Tárgy-, anyag- és
  készletazonosítót nem szabad átszámozni.

## Közös játék

- **[ELDÖNTVE]** Helyi vezeték nélküli kapcsolat, legfeljebb 4 játékos, internet nélkül.
- **[JAVASLAT]** Az egyik konzol a **gazda**. Ő számolja a mobokat, a sebzést
  és a dropot, a többiek a saját mozgásukat és képességeiket küldik neki.
- **[JAVASLAT]** A csoport a gazda környékén marad, mert a mobokat ő számolja.
  Dungeonbe együtt mennek. Aki mást csinálna, kilép és egyedül folytatja.
  *(A folyamatos világ miatt módosult, a hálózattal még egyeztetni kell.)*
- **[ELDÖNTVE]** A karakter mindig a saját konzol SD-kártyáján van, így
  ugyanaz a karakter játszik egyedül és közösen. Ha a kapcsolat megszakad,
  senki nem veszít haladást.
- **[ELDÖNTVE]** A szintkülönbség közös játékban nem számít, mint a WoW-ban.
- A csatlakozó a mentett állását apró darabokban küldi a válaszcsomagjaiban, a
  gazda addig nem engedi be, amíg az egész meg nem érkezett (`source/carry.h`).
- Mivel mindenki a saját mentését tárolja, csalni lehet. Barátok között ez rendben van.
- Minden rádiócsomag végén ellenőrző szám van. A félbevágott csomag olyan, mintha
  meg sem jött volna.
- Négyen úgy férnek a rádió csomagjába, hogy a gazda csak azt küldi tovább egy
  játékosról, ami a társaira is tartozik, a lassan változó adatokat (szint,
  napló, garas) pedig ritkábban (`source/wire.h`).
- Mindenkinél azonos verziójú ROM kell, a kapcsolódás ezt ellenőrzi.

Ami ebből minden kódra érvényes: a játékállapot (mob, játékos, loot) legyen
külön a kirajzolástól, és ne legyen „a játékos” globális változó, hanem
játékosok tömbje.

## Technika

- **Célgép:** DSi / DSi XL, DSi módban (16 MB memória, gyorsabb processzor).
  Ehhez olyan konzol kell, amely DSi módban indít homebrew-t.
- **Kép [ELDÖNTVE]:** harmadik személyű kamera a karakter mögött. A karakterek
  és a terep is 3D, pixeles textúrával. 3D csak a felső képernyőn van.
- **Effektek [ELDÖNTVE]:** füst, távoli köd, napszakok, eső és hó, mozgó víz,
  színes varázslatok.
- **Keret képkockánként** (a hardver határa 2048 lap és 6144 csúcspont, egy
  négyszög egy lapnak számít):

| Mi | Lap |
| --- | --- |
| Terep, víz és ég | 400 |
| Fák, házak, sziklák | 400 |
| 4 játékos | 440 |
| 4 pet és 12 mob | 480 |
| Effektek | 250 |
| Tartalék | 78 |

- **Tempó:** ami nem fér bele egy képkockába, attól a kép ritkul, de a játék nem
  lassul: a kimaradt lépést az `explore.c` rajz nélkül pótolja (`catch_up`), de csak akkor,
  ha belefér (`load_room`), különben a pótlás okozna akadozást. A sokat számoló modulok ezért ARM kódra fordulnak (`ARM_MODULES` a
  Makefile-ban), a legforróbb függvények a gyors memóriában vannak (`ITCM_CODE`).
  A `source/load.c` méri a képkockát, és ha betelik, egyszerűbbek
  a távoli alakok, aztán lassan közelebb jön a köd. Ha a kép túl is csordul (tele város,
  négy kobold), pár képkocka alatt lép vissza, és a közeli alakok apró díszei is elmaradnak (`gfx_crush`). Hosszú listát rajzolás előtt az `fx_beyond` és a `gfx_visible` szűrjön.
- **Kész listák:** a talaj, a mozdulatlan tárgyak és a távoli lakók rajza egyszer
  készül el parancslistának (`source/list.c`), utána a DMA viszi ki. Ami képkockánként
  változik, azt a `world_draw.c` `lively` függvényébe kell felvenni, különben megáll.
- **Látótávolság:** 44 mező (`GFX_FAR`), az utolsó 16 ködbe vész. Zsúfolt helyen a köd
  26 mezőig jöhet közelebb (`gfx_sight`), a hardver csúcs- és lapszámlálója szerint
  (`gfx_fullness`).
- **Semmi nem villan fel [ELDÖNTVE]:** ami kint van, az a ködig teljes méretben látszik:
  tárgy, lakó, névtábla, lelőhely, zsákmány, szörny. Új tárgynál se legyen saját, a
  `gfx_sight`-nál közelebbi határ, inkább egyszerűbb távoli alak. Az apró növények
  messziről egyetlen lapok (`flora_flat`), a lakók pár dobozból állnak (`kobold_far`).
- **Kerek térkép:** minden képkockában fordul, a processzor nélkül. A talaj az alsó
  képernyő külön rétege, a videochip forgatja (`source/minimap.c`), a jelek sprite-ok
  (`source/map_pins.c`), a felület rajza pedig ott átlátszó, ahol a színe 0. Új jelet a
  `map_pin` tegyen ki, ne a felületre rajzoljunk. Az alsó képernyő C bankja így megtelt,
  a sprite-oké az I bank.
- **Háttérmunka:** a világ betöltése, a láthatár és a kistérkép képkockánként csak egy
  adagot készít el. Új, nagy számolást is így érdemes bekötni.
- **Társak mozgása:** a helyzetek ritkábban érkeznek, mint a kép, ezért a `glide`
  egyenletesen viszi őket két helyzet között. A csomagok nem változtak.
- **Képváltás szünete:** textúrát és az alsó térkép állását csak a `source/vblank.c`
  megszakítása küldi ki. A fő ciklus egy késő kép után a képernyő közepén folytatja, ott
  írva a textúrát a 3D kép igazi gépen szemetet villantana. A megszakításban nincs DMA és
  rajzparancs. Új textúrát menet közben a `gfx_texture_send` írjon.
- **Hely a szereplőknek:** a táj legfeljebb a `gfx_room` szerinti lapig tölti a képet, a
  többi a szereplőké, a vízé és a feliratoké, hogy zsúfolt helyen se tűnjenek el.
- **Mérés konzolon:** L + R + START. A „Kép” 100% fölött csúszik ki az időből. A „csík”
  azt számolja, hány képnél nem győzte a 3D chip a sorokat az utolsó másodpercben.
- **Kapcsolat:** DSWifi helyi többjátékos mód. A könyvtár a DSi új
  wifi-chipjével ezt nem tudja, de a forrása szerint DSi módban futó
  programból is átkapcsol a DS-kompatibilis rádióra (`WIFI_LOCAL_ONLY`).
  **Igazi gépeken még nincs kipróbálva, ez a legnagyobb kockázat.**
  Az ARM7 magot is cserélni kell hozzá (`arm7_dswifi_maxmod.elf`).
- **Tartalom külön a kódtól:** mobok, tárgyak, képességek, küldetések és
  párbeszédek a `content/` mappában, adatfájlokban. Minden elemnek állandó
  azonosítója van, amit soha nem számozunk át, mert a mentés és a hálózat
  is ezt használja. A formátum leírása: `content/README.md`.

## Mérföldkövek

A sorrend fontos: a teljes világ csak kész alapokra épülhet.

### 1. Próba: látjuk egymást
Négy konzolon négy mozgó figura, valós időben. **Akkor kész, ha igazi
DSi-ken, DSi módban, 10 percig szakadás nélkül megy.** Ha nem megy, a
többi terv előtt ezt kell megoldani.

Állapot: a kód kész (`source/net.*`, `source/lobby.*`), **igazi gépeken még
nincs kipróbálva.** A teszt lépései a README-ben vannak.

### 2. Alapjáték
Bejárható 3D terep, egy kaszt (Harcos), egy mobfajta, harc, XP, loot, táska, mentés.

### 3. Első teljes szelet
Egy város, két vadászterület, egy dungeon főellenséggel, 2 kaszt, 6 mob,
20 alaptárgy, 3 pet, 10 küldetés. **Végig egyedül és négyen is játszható.**

### 4. Zöldhon
Az első teljes kontinens, 4 kaszt, 1–20. szint, 3 dungeon.

### 5. Hamuföld és Fagyperem
Főleg új tartalom, kevés új kód.

## Első feladatok, három emberre osztva

Külön modulokban vannak, így nem ütköznek.

| Terület | Első feladat | Fájlok |
| --- | --- | --- |
| **A – Hálózat** | 1. mérföldkő: gazda, csatlakozás, pozíciók | `source/net.*` |
| **B – Világ és látvány** | Kamera, 3D tesztterep, koboldmodell | `source/explore.*`, `world*`, `camera.*`, `kobold.*`, `hero.*`, `effects.*`, `sky.*`, `panel.*`, `bag.*`, `ui*`, `gfx.*`, `fx.*`, `content/pieces.def`, `content/world.def`, `graphics/`, `tools/` |
| **C – Szabályok és tartalom** | Jellemzők, XP, sebzés, loot-generálás és a `content/` formátuma | `source/stats.*`, `source/loot.*`, `source/combat.*`, `source/skills.*`, `source/rng.*`, `source/content.*`, `content/`, `tests/` |

`main.c`-t és a közös adatszerkezeteket csak előre szólva módosítsátok.

## Nyitott kérdések

- Mindenki tud DSi módban homebrew-t indítani?
- Stoner vagy cigi-pia hangulat? A „Stílus” rész stoner koboldokat és mohafüvet ír,
  a `vilag/VILAG.md` cigit, piát és másnaposságot. Gergő az utóbbit tartaná meg.
- Ki csinál zenét? (A grafika egyelőre ideiglenes, a Claude készíti.)

## Külön harci próba [JAVASLAT]

A [tesztaréna](README.md#koboldkészítő-és-aréna-3-as-protokoll) a négy alapkaszt
mellett Árnyékpengével és Rúnavárral is játszható. A fegyverválasztást a kaszt
határozza meg. A harmadik támadás fegyverenként eltérő területi hatást indít.
A garantált fegyverfejlődés csak az aréna tesztbeállítása.

## Közös 3D világpróba [JAVASLAT]

A világ egyetlen 4032×2304 mezős kültéri rács (`source/regions.h`), alatta a szobák és a
csarnokok. Rétegei:

| Modul | Feladata |
| --- | --- |
| `shape` | A földrészek és tájak alakja |
| `drawing`, `plan` | A kézi rajzok, és hogy hová kerülnek |
| `ways`, `roads` | Utak, ösvények, folyók |
| `land` | Egy mező talaja, magassága, tárgya |
| `baked` | Az előre kiszámolt `data/world.bin`: világkép, lelőhelyek, táborok, pihenőhelyek |

Egy mező kiszámolása a konzolon drága, ezért induláskor vagy képkockánként semmi nem
járhatja be a világot: ami az egészből kell, azt a `tools/bake.c` számolja ki. **Ha a
táj, a rajzok, a fajok vagy a helyszínek változnak, futtasd: `make bake`**, és commitold
a `data/world.bin`-t. A `make test` szól, ha elmaradt. A kódban a rajz mezőit a
`land_from_plan` váltja a világ mezőire.

**Minden küldetéshely, tábor és lelőhely gyalog is elérhető.** A `tests/walk_test.c` a játék
ütközésével és lejtőivel bejárja a világot (`tools/walk.c`), és megnevezi, ami kimarad.
Olyankor a küldetés helyét kell arrébb tenni.

A helyek rajza a `content/places.def`, a tájaké a
`content/world.def` és a `content/pieces.def`. A tartalmi terv marad a vilag/ alatt.

### Játékmenet és térképgombok

A Menü → Beállítások és térképgombok alatt a sor bal és jobb oldalával
válthatsz. A tempó nyugodt (85%), közepes (92%, alapérték) vagy gyors (100%).
Csapatban a gazda tempója és ellenfélerőssége számít. A gyűjtés, célzás,
harci menüváltás, kamera, zene, életív és számkijelzés saját beállítás.

A Gombok lapon mind a hat hely külön állítható. Választható a négy képesség,
a táskában kijelölt gyorsital, konkrét használható készlet vagy varázstárgy,
nyereg, társ, közös nyereg és társ, illetve üres hely. Az elrendezés a
kobolddal mentődik. A műhely a térkép alatti szalagról érhető el.

### Boltok, jelek és varázstárgyak

- **Főváros:** Alsókorty falai közt nincs szörny. Ami oda esne, a nyugati kapu
  előtti rétre kerül, a vadászfeladatok célja is.
- **Ajtók:** kilépéskor az ajtó mindig mögötted van (`source/arrive.c`).
- **Batyus Böbe** a főtéren hátizsákot árul 25, 30, 35 és 40 hellyel. A következő
  méret a többi boltban is kapható.
- **Hókusz Hubert** a főtéren varázstárgyat árul. Egyből egy elég: nem fogy el,
  csak pihen. Ritkán ládából is kijön, és bármelyik térképgombra kitehető.

| Varázstárgy | Mit tesz | Pihen |
|---|---|---|
| Ugrókő | Öt lépést ugrasz előre, falon nem visz át | 10 mp |
| Mágnespatkó | Magadhoz rántja és lelassítja a közeli szörnyeket | 25 mp |
| Kincsinga | Megjelöli a legközelebbi teli ládát | 30 mp |
| Dacos tükör | 6 mp-ig alig sebeznek | 35 mp |
| Jégóra | 3 mp-re megfagy, ami közel van | 40 mp |
| Semmiköpeny | 8 mp-ig egy szörny se lát | 45 mp |

- **Jelek:** minden boltfajtának, mesternek és helynek saját jele van, a térképen és a
  névtáblán ugyanaz (`source/marks.c`).
- **Térképkártya:** egy jelre bökve kártya nyílik: ki vagy mi ez, és mire jó. Az
  Odavezet gomb teszi ki a célt, a Ne vezess veszi le. Üres helyre bökve oda kerül
  a saját jel.
