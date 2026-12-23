# Feladatok az alpháig

**[JAVASLAT]** Összeállítva 2026. december 23-án, a `main` `e446e4b` állapotából. Írjátok át nyugodtan.

**Így használd:** írd a neved a „Ki” oszlopba, és told fel a saját ágadon, mielőtt elkezded.
Ha kész, ugyanabban a pull requestben töröld a sort. A területek (A hálózat, B világ és
látvány, C szabályok és tartalom) a [játéktervből](JATEKTERV.md) valók. A méret becslés:
**K** kicsi, egy ülés; **M** néhány ülés; **N** nagy, érdemes szétbontani.

## Mikor kész az alpha?

1. Egy új kobold L + R + SELECT nélkül, zárt kapukkal végigviszi a főszálat, egyedül.
2. Három igazi DSi-n tíz percig megy a közös játék szakadás nélkül.
3. Aki most látja először, segítség nélkül eljut az első szintlépésig.
4. Kikapcsolás után minden megmarad, a beállítások is.
5. A zöld Build a teszteket is lefuttatta, és a ROM-on látszik a verziója.

## Enélkül nincs alpha

| # | Feladat | Miért | Hol | Kész, ha | Terület | Méret | Ki |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | **Közös játék igazi DSi-ken** | A terv szerint ez a legnagyobb kockázat, és még senki nem próbálta. A kapcsolat mérőszámai (`net_stats`) megvannak, de sehol nem látszanak. | `net.c`, `lobby.c`, a lépések a README-ben | A mérőszámok a Csapat fülön látszanak, a teszt eredménye a játéktervben | A | M | |
| 2 | **Sebesség mérése DSi-n** | A mozgás és a harc a képkockákhoz kötött: ha a gép nem bírja, az egész játék lassul, és közös játékban a gépek széttarthatnak. | `load.c`, `explore.c` | Megvan a mért érték a főtéren, a kocsmában, csarnokban és hárman. Ha lassú, van döntés, mi legyen vele | B | M | |
| 3 | **A Build futtassa a teszteket** | Most csak fordít, a `make test` csak akkor fut, ha valaki eszébe jut. | `.github/workflows/build.yml`, külön feladatként (job) | Hibás tesztnél piros a pull request | A | K | |
| 4 | **Próbamód alapból kikapcsolva** | Most minden kapu nyitva van, a hátasokhoz nem kell szint, és 60 000 garassal indulsz. | `story.c` (`everything`), `carry.h` (`START_GARAS`) | Új kobold zárt világban, kevés garassal indul. Az L + R + SELECT megmarad tesztelésre | C | K | |
| 5 | **Végigjátszás és egyensúly** | Nincs nyoma, hogy zárt kapukkal bárki végigment volna. A gyanús pontok lent, a „Mért számok” résznél. | `journal.c`, `mobs.def`, `shops.def`, `pets.def` | Valaki végigért, és a kiugró helyek javítva. Előbb a 4. kell | C | N | |
| 6 | **Szintplafon** | A terv 50 szintet ír, de a rendes ellenfelek legfeljebb 32-es, a Csikkgólem 34-es szintűek. A 42. szinttől csak A Záróra ad XP-t. | `stats.h` (`LEVEL_MAX`), `mobs.def` | Döntés: alphában alacsonyabb plafon, vagy magasabb szintű ellenfelek | C | K–M | |
| 7 | **Az első tíz perc** | Az új játékos egyetlen szöveges oldalt kap. A töltött ütést, a gurulást és a befogást csak a README magyarázza el. | `explore.c` (`draw_intro`), `dialogs.def`, Feri, a gyakorlóbábu | Egy külsős segítség nélkül eljut az első szintlépésig | C, B | M | |
| 8 | **Befejezés** | A Záróra után a világ nem változik: a Lángoszlop továbbra is „Hideg”. | `town.c`, `world_draw.c`, `effects.c` | A főszál végén ég a Lángoszlop, más a szövege, és van záróképernyő a készítőkkel | C, B | M | |
| 9 | **Beállítások mentése** | A zene hangereje és a kamera iránya csak a memóriában él, minden indításkor visszaáll. | `title.c`, `save.c` (külön kis fájl, a karakterhez ne nyúlj) | Újraindítás után megmarad | B | K | |
| 10 | **Verziószám** | A kapcsolódás csak a hálózati protokoll számát nézi. Két eltérő ROM azonos számmal összeenged, és a hibajelentésből sem derül ki, melyik ROM volt. | `Makefile`, `title.c`, `lobby.c` | A főmenüben látszik, a csapatkereső eltérő ROM-nál szól | A | K | |

## Sokat javít rajta

| # | Feladat | Miért | Hol | Terület | Méret | Ki |
| --- | --- | --- | --- | --- | --- | --- |
| 11 | **Látszódjon a társ mozdulata** | A társ gurulása és úszása nem látszik a többieknél, csak a futása, a magassága és az ütése. | `explore.c`, `kobold.c`, `net_party.h`. A `NET_PROTOCOL_VERSION` nőjön | A, B | M | |
| 12 | **Elterült kobold** | Nulla életnél a kobold állva marad, csak a felirat szól. A társ nem látja, kit kell felsegíteni. | `kobold.c`, `explore.c` | B | K | |
| 13 | **Égessen a láva** | Az égető kód megvan, de semmi nem hívja (`hero_update_body`). A sebzést a gazdának kell számolnia. | `net_party.c`, a régi kód törölhető a `hero.c`-ből | C | K | |
| 14 | **Tábortűz ellenfél mellett** | A felirat „A: Tábortűz”, de ha közel az ellenfél, az A üt. | `explore.c` (`talk`), `panel.c` | C | K | |
| 15 | **Hangok** | Tizenkét harci hang van. A menünek, a garasnak és a lépésnek nincs, és a hangok hangereje nem állítható. | `sfx.c`, `title.c` | B | M | |
| 16 | **Hétköznapi mellékszálak** | Az Aranyerdőben, a sivatagban, a dzsungelben, az Alvilágon és a Tengerfenéken nincs küldetés. Előbb a meglévő szálak végére érdemes tenni: új szál a mentést és a hálózatot is érinti. | `journal.c`, `dialogs.def` | C | M | |
| 17 | **Főellenségek szövege** | A `vilag/VILAG.md`-ben megírt párbeszédek (Spóraanya, Üllőkirály, Dérkántor) nincsenek a játékban. | `dialogs.def`, `hall.c` | C | M | |
| 18 | **Nem hívott kód** | `gfx_exit`, `hero_drink`, `route_gate`, `route_stop`, `craft_rank_name`: törölhető, vagy be kell kötni. Előbb nézzétek meg, teszt használja-e. | `source/` | bárki | K | |

## A kiadáshoz

| # | Feladat | Miért | Terület | Méret | Ki |
| --- | --- | --- | --- | --- | --- |
| 19 | **Saját ikon és cím** | Az `icon.gif` a BlocksDS mintája, az alcím „Built with BlocksDS”. | B | K | |
| 20 | **Licenc és készítők** | Nincs licencfájl. Ha mások is megkapják a ROM-ot, dönteni kell, mit szabad vele, és fel kell sorolni a használt könyvtárakat. | mindenki | K | |
| 21 | **Leírások frissítése** | A README három küldetésszálat ír, a játékban hat van. A játékterv a zenét és a tizenöt szobát még a régi állapot szerint írja. | bárki | K | |
| 22 | **Kiadási lap** | Kell egy oldal a tesztelőknek: indítás, irányítás, ismert hibák, hova írjanak. | C | K | |

## Döntést kér

- **Vazul:** jó, hogy a végén meg lehet vele egyezni? A játékban most így van.
- **Hangulat:** stoner és mohafű, vagy cigi, pia és másnaposság? A két leírás mást mond.
- **Lassú gép:** ha DSi-n sem megy 60 képkocka, legyen stabil 30, vagy kevesebb látvány?

## Mért számok az 5. és 6. feladathoz

A `content/` és a szabályok kódjából számolva, nem végigjátszva.

- **Csak a főszállal** a 19. szinten van vége. Mellékszálakkal, külön farmolás nélkül is
  kb. a 25. szintig lehet jutni.
- **Két meredek pont:** a Vad zongorához 8. szinten érsz, de legalább 14-es. A Dérkántorhoz
  11. szinten, és legalább 16-os. Itt kell a mellékszál vagy a farmolás.
- **Garas:** az összes egyszemélyes küldetés együtt 9 525-öt ad, ebből 3 412 egyetlen
  libafeladaté. A sárkány 48 000. Az ellenfelek garasa ebben nincs benne.
- **Szintlépés:** a 20. szinten 24, a 35.-en 42 rendes ellenfél kell hozzá.

## Az alpha utánra

Ivás, tánc és kocsmai verekedés, szelídíthető petek szintlépéssel, a fegyvertípusok
előnyei, a Bányarém harmadik szakasza, a lakók saját napirendje. A leírásuk a
[játéktervben](JATEKTERV.md), a [világleírásban](vilag/VILAG.md) és a
[felfedezés tervében](FELFEDEZES.md) van.

## Mi ütközhet?

- A 7., 8., 11., 12. és 14. is hozzányúl az `explore.c`-hez: ezeket ne egyszerre csináljátok.
- A 9., 10. és 15. a `title.c`-t írja, jó, ha egy ember viszi.
- A 3., 4., 6., 13., 19. és 20. bármikor, bármi mellett elkezdhető.
