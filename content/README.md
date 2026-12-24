# Tartalom

Itt vannak a játék adatai, a kódtól külön. Minden sor egy elem, az oszlopok
jelentése a fájl elején áll. A fordító olvassa be őket, külön eszköz nem kell.

| Fájl | Tartalom |
| --- | --- |
| `classes.def` | Kasztok |
| `items.def` | Tárgy-alaptípusok |
| `affixes.def` | Véletlen tulajdonságok |
| `rarities.def` | Ritkaságok és esélyeik |
| `mobs.def` | Mobok |
| `loot.def` | Melyik mob mit dob, hány százalékkal. A Guide is ebből dolgozik |
| `junk.def` | Limlom és az ára, legfeljebb 31 féle |
| `skills.def` | Képességek |
| `talents.def` | A képességfa passzív helyei |
| `materials.def` | Mesterségek anyagai |
| `goods.def` | Készíthető italok, ételek, bombák, eszközök, rúnák, kövek |
| `recipes.def` | Receptek mesterség és szint szerint |
| `duties.def` | A mesterek küldetéssora, mesterségenként nyolc lépés |
| `callings.def` | A kasztok küldetéssora Hatszoros Hugónál, kasztonként hat lépés |
| `bestiary.def` | A Szörnykönyv leírásai, legfeljebb 90 betű |
| `pieces.def` | A világ 8x8 mezős darabjai, betűkkel kirajzolva |
| `world.def` | A világ térképe a darabokból |
| `sites.def` | A vadon helyszínei: fogadók, tanyák, romok, természeti csodák. Utána `make bake` |
| `places.def` | Városok, szobák és csarnokok nagy rajzai, a jelkulccsal együtt |
| `quests/*.def` | Küldetések vidékenként, a párbeszédeikkel. A formátum: `quests/all.def` |
| `shops.def` | Boltok: árufajta és szinthatárok |
| `pets.def` | Hátasok és kísérők, árral és szinttel |
| `tame.def` | Szelídíthető szörnyek és a képességük |
| `powers.def` | A legendás fegyverek képességei |


## Szabályok

- Az **azonosító** (első oszlop) végleges: a mentés és a hálózat is ezt
  használja. Ne számozd át, és törölt elem számát ne oszd ki újra.
  Az új elem a következő szabad számot kapja. A 0 foglalt: „nincs”.
- Két azonos azonosítóval a játék nem fordul le.
- A `rarities.def` kivétel: ott a sorrend is számít, a gyengébbtől az erősebbig.
- A nevekben egyelőre nincs ékezet, mert a beépített betűtípus csak ASCII.
- Az értékek az 1. szintre szólnak. Magasabb szinten a kód szorozza fel őket
  (`scale_by_level`): az 50. szinten kb. 10,8-szoros.
- Új mobnak kell sor a `loot.def`-ben és a `bestiary.def`-ben, és ha a világban él, hely a `source/packs.c`-ben.
  Utána `make bake`, mert a táborok előre készülnek.
  A 41–61. számú mobok a ritkák, a sorrendjüket a `packs.c` használja.
- Módosítás után futtasd: `make test`. Ez az egyensúlyt is ellenőrzi.
- A küldetések párbeszédei lehetnek ékezetesek, mert az alsó képernyő betűi
  ismerik a magyar betűket. A `make test` szól, ha egy szöveg 90 karakternél
  hosszabb, ismeretlen jel van benne, a jelenet lakója nem létezik, egy azonosító
  kétszer szerepel, vagy Tiszta Vazul káromkodik.
