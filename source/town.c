#include "town.h"

#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "daily.h"
#include "content.h"
#include "craft_work.h"
#include "fates.h"
#include "fates_ui.h"
#include "folk.h"
#include "gfx.h"
#include "jobs_ui.h"
#include "prizes.h"
#include "quests.h"
#include "kobold.h"
#include "land.h"
#include "list.h"
#include "mafia_ui.h"
#include "market.h"
#include "marks.h"
#include "menu_style.h"
#include "orders.h"
#include "nameplate.h"
#include "panel.h"
#include "regions.h"
#include "repute.h"
#include "renown.h"
#include "talk.h"
#include "voice.h"
#include "world.h"

#define KOBOLD(breed, hair, skin, coat, body, head) \
    LOOK_KOBOLD, BREED_##breed, STYLE_##hair, skin, coat, body, head
#define THING LOOK_NONE, 0, 0, 0, 0, 0, 0
#define TOWNSFOLK 0, TRADE_NONE, -1

Npc npcs[] = {
    { "Bögre Mama", IN_ROOM(TAVERN, 7, 2), KOBOLD(EARED, DREADS, 2, 0, ITEM_CLOTH_BODY, 0), 1, TRADE_NONE, -1 },
    { "Öreg Csikk", IN_ROOM(TOBACCO, 7, 1), KOBOLD(SHAGGY, BEANIE, 4, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 1, TRADE_DRINK, -1 },
    { "Tiszta Vazul", IN_ROOM(OFFICE, 7, 2), KOBOLD(HORNED, BEANIE, 0, 1, ITEM_LEATHER_BODY, 0), 1, TRADE_NONE, -1 },
    { "Magányos Dezső", IN_ROOM(GUILD, 7, 1), KOBOLD(HORNED, MOHAWK, 3, 3, ITEM_PLATE_BODY, 0), 1, TRADE_NONE, -1 },
    { "Madame Puszedli", IN_ROOM(VELVET, 11, 7), KOBOLD(EARED, DREADS, 5, 3, ITEM_CLOTH_BODY, 0), 1, TRADE_NONE, -1 },
    { "Kormos Ilka", IN_ROOM(SMITHY, 8, 4), KOBOLD(SHAGGY, MOHAWK, 1, 2, ITEM_LEATHER_BODY, 0), 0, TRADE_SMITH, -1 },
    { "Kampó", 66, 47, LOOK_GOOSE, 0, 0, 0, 0, 0, 0, 1, TRADE_NONE, -1 },

    // A Lángoszlop körül mindig áll valaki, akinek épp kialudt.
    { "Rekedt Tódor", 71, 44, KOBOLD(SHAGGY, BEANIE, 3, 1, ITEM_LEATHER_BODY, 0), TOWNSFOLK },
    { "Füstös Mariska", 72, 43, KOBOLD(EARED, MOHAWK, 2, 0, ITEM_CLOTH_BODY, 0), TOWNSFOLK },
    { "Álmos Benő", 66, 35, KOBOLD(HORNED, BEANIE, 5, 1, ITEM_MAIL_BODY, ITEM_PLATE_HEAD), TOWNSFOLK },
    { "Szotyis Terka", 63, 44, KOBOLD(EARED, BEANIE, 4, 2, ITEM_LEATHER_BODY, 0), TOWNSFOLK },

    // A mesterek a műhelyük mellett, lásd nodes.c.
    { "Süket Kázmér", 71, 58, KOBOLD(HORNED, MOHAWK, 1, 0, ITEM_LEATHER_BODY, 0), 0, TRADE_MASTER + PROF_SMITH, -1 },
    { "Nyolcujjú Edit", 75, 58, KOBOLD(EARED, MOHAWK, 4, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_MASTER + PROF_TINKER, -1 },
    { "Csillogó Barna", 79, 58, KOBOLD(SHAGGY, DREADS, 5, 1, ITEM_CLOTH_BODY, 0), 0, TRADE_MASTER + PROF_JEWELER, -1 },
    { "Öltés Rozi", 84, 58, KOBOLD(EARED, DREADS, 2, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_MASTER + PROF_TAILOR, -1 },
    { "Doktor Bugyborék", 69, 55, KOBOLD(HORNED, DREADS, 0, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_MASTER + PROF_ALCHEMIST, -1 },
    { "Véső Ödön", 78, 55, KOBOLD(SHAGGY, BEANIE, 3, 0, ITEM_CLOTH_BODY, 0), 0, TRADE_MASTER + PROF_RUNECARVER, -1 },
    { "Pacás Pista", 88, 57, KOBOLD(SHAGGY, BEANIE, 5, 1, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_PAINT, -1 },
    { "Zaftos Gizi", 62, 54, KOBOLD(SHAGGY, MOHAWK, 1, 2, ITEM_LEATHER_BODY, 0), 0, TRADE_MASTER + PROF_COOK, -1 },

    // A negyedek, a belső terek és a távoli települések lakói
    { "Révész Rezső", 90, 46, KOBOLD(SHAGGY, BEANIE, 3, 2, ITEM_LEATHER_BODY, 0), TOWNSFOLK },
    { "Kapitány Manci", IN_ROOM(SHIPBAR, 6, 1), KOBOLD(EARED, MOHAWK, 1, 3, ITEM_CLOTH_BODY, 0), TOWNSFOLK },
    { "Harangozó Piri", IN_ROOM(CATHEDRAL, 14, 4), KOBOLD(HORNED, DREADS, 4, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_SHOP + SHOP_CATHEDRAL, -1 },
    { "Részletes Lajos", 48, 81, KOBOLD(SHAGGY, DREADS, 5, 1, ITEM_CLOTH_BODY, 0), TOWNSFOLK },
    { "Iktató Olga", IN_ROOM(ARCHIVE, 12, 8), KOBOLD(EARED, BEANIE, 0, 2, ITEM_LEATHER_BODY, 0), TOWNSFOLK },
    { "Vak Vilmos", IN_ROOM(SEWER, 4, 13), KOBOLD(SHAGGY, BEANIE, 2, 3, ITEM_LEATHER_BODY, 0), TOWNSFOLK },
    { "Krupié Kornél", IN_ROOM(CASINO, 10, 3), KOBOLD(HORNED, MOHAWK, 1, 1, ITEM_LEATHER_BODY, 0), TOWNSFOLK },
    { "Táncos Tihamér", IN_ROOM(BALLROOM, 9, 6), KOBOLD(EARED, MOHAWK, 3, 0, ITEM_CLOTH_BODY, 0), TOWNSFOLK },
    { "Néma Gizi", 49, 237, KOBOLD(SHAGGY, DREADS, 0, 1, ITEM_CLOTH_BODY, 0), TOWNSFOLK },
    { "Fagyos Berci", 235, 226, KOBOLD(HORNED, BEANIE, 5, 2, ITEM_MAIL_BODY, ITEM_PLATE_HEAD), TOWNSFOLK },
    { "Kifújt Etus", 345, 83, KOBOLD(EARED, DREADS, 5, 0, ITEM_CLOTH_BODY, 0), TOWNSFOLK },
    { "Csikkszedő Géza", 345, 243, KOBOLD(SHAGGY, MOHAWK, 1, 1, ITEM_LEATHER_BODY, 0), TOWNSFOLK },

    // A kontinensek boltosai, papjai és kocsmárosai a pultjuk mögött.
    { "Nyihaha Ubul", 79, 47, KOBOLD(SHAGGY, DREADS, 1, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_PETS, -1 },
    { "Rozsdás Rudi", IN_ROOM(SMITHY, 11, 8), KOBOLD(SHAGGY, BEANIE, 3, 0, ITEM_PLATE_BODY, 0), 0, TRADE_SHOP + SHOP_SMITHY, -1 },
    { "Cérna Tivadar", IN_ROOM(TAILOR, 7, 4), KOBOLD(EARED, BEANIE, 0, 3, ITEM_CLOTH_BODY, 0), 0, TRADE_SHOP + SHOP_TAILOR, -1 },
    { "Félszemű Janka", IN_ROOM(BOWYER, 7, 4), KOBOLD(HORNED, MOHAWK, 4, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_SHOP + SHOP_BOWYER, -1 },
    { "Szikra Aladár", IN_ROOM(MAGIC, 7, 4), KOBOLD(EARED, DREADS, 5, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_SHOP + SHOP_MAGIC, -1 },
    { "Karátos Gréta", IN_ROOM(JEWELER, 7, 4), KOBOLD(HORNED, DREADS, 2, 0, ITEM_CLOTH_BODY, 0), 0, TRADE_SHOP + SHOP_JEWELER, -1 },
    { "Lángos Atya", IN_ROOM(FIRE_TEMPLE, 14, 5), KOBOLD(HORNED, BEANIE, 1, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_SHOP + SHOP_FIRE_TEMPLE, -1 },
    { "Üllő Bandi", IN_ROOM(FIRE_SMITH, 7, 4), KOBOLD(SHAGGY, MOHAWK, 5, 0, ITEM_PLATE_BODY, 0), 0, TRADE_SHOP + SHOP_FIRE_SMITH, -1 },
    { "Vegyes Vilma", IN_ROOM(FIRE_GOODS, 7, 4), KOBOLD(EARED, MOHAWK, 3, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_SHOP + SHOP_FIRE_GOODS, -1 },
    { "Halk Emánuel", IN_ROOM(ICE_TEMPLE, 14, 5), KOBOLD(SHAGGY, DREADS, 0, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_SHOP + SHOP_ICE_TEMPLE, -1 },
    { "Dermedt Dénes", IN_ROOM(ICE_SMITH, 7, 4), KOBOLD(HORNED, MOHAWK, 2, 1, ITEM_MAIL_BODY, ITEM_MAIL_HEAD), 0, TRADE_SHOP + SHOP_ICE_SMITH, -1 },
    { "Prémes Piroska", IN_ROOM(FURRIER, 7, 4), KOBOLD(SHAGGY, BEANIE, 4, 3, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_SHOP + SHOP_FURRIER, -1 },
    { "Zúzmara Zita", IN_ROOM(HUT, 7, 4), KOBOLD(EARED, DREADS, 1, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_SHOP + SHOP_HUT, -1 },
    { "Bibircsók Böske", IN_ROOM(WITCH, 7, 4), KOBOLD(HORNED, DREADS, 3, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_SHOP + SHOP_WITCH, -1 },
    { "Salak Samu", IN_ROOM(LAVA_SMITH, 7, 4), KOBOLD(SHAGGY, MOHAWK, 2, 3, ITEM_PLATE_BODY, ITEM_PLATE_HEAD), 0, TRADE_SHOP + SHOP_LAVA_SMITH, -1 },
    { "Nyílhegy Nelli", IN_ROOM(GOLD_BOWS, 7, 4), KOBOLD(EARED, MOHAWK, 0, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_SHOP + SHOP_GOLD_BOWS, -1 },
    { "Aranykezű Ottó", IN_ROOM(GOLD_SMITH, 7, 4), KOBOLD(HORNED, BEANIE, 4, 2, ITEM_MAIL_BODY, 0), 0, TRADE_SHOP + SHOP_GOLD_SMITH, -1 },
    { "Pergő Pongrác", IN_ROOM(SAND_SMITH, 7, 4), KOBOLD(SHAGGY, DREADS, 1, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_SHOP + SHOP_SAND_SMITH, -1 },
    { "Szikkadt Szerafin", IN_ROOM(SAND_TEMPLE, 14, 5), KOBOLD(EARED, BEANIE, 5, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_SHOP + SHOP_SAND_TEMPLE, -1 },
    { "Alkudozó Ali", IN_ROOM(BAZAAR, 8, 6), KOBOLD(HORNED, MOHAWK, 0, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_SHOP + SHOP_BAZAAR, -1 },
    { "Csepp Csongor", IN_ROOM(DEEP_SMITH, 7, 4), KOBOLD(EARED, DREADS, 2, 2, ITEM_PLATE_BODY, ITEM_PLATE_HEAD), 0, TRADE_SHOP + SHOP_DEEP_SMITH, -1 },
    { "Spórás Sára", IN_ROOM(JUNGLE_SHOP, 7, 4), KOBOLD(SHAGGY, DREADS, 4, 0, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_SHOP + SHOP_JUNGLE_SHOP, -1 },
    { "Emlék Elemér", IN_ROOM(SMOKE_SHOP, 7, 4), KOBOLD(HORNED, DREADS, 5, 3, ITEM_CLOTH_BODY, 0), 0, TRADE_SHOP + SHOP_SMOKE_SHOP, -1 },
    { "Hamvas Hedvig", IN_ROOM(EMBER_SHOP, 7, 4), KOBOLD(SHAGGY, BEANIE, 1, 2, ITEM_MAIL_BODY, 0), 0, TRADE_SHOP + SHOP_EMBER_SHOP, -1 },
    { "Kormos Kata", IN_ROOM(FIRE_INN, 8, 2), KOBOLD(EARED, MOHAWK, 4, 2, ITEM_CLOTH_BODY, 0), 0, TRADE_DRINK, -1 },
    { "Jégcsap Jenő", IN_ROOM(ICE_INN, 17, 2), KOBOLD(HORNED, BEANIE, 3, 1, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_DRINK, -1 },
    { "Mókus Mihály", IN_ROOM(GOLD_INN, 11, 2), KOBOLD(SHAGGY, DREADS, 0, 0, ITEM_LEATHER_BODY, 0), 0, TRADE_DRINK, -1 },
    { "Száraz Szilvi", IN_ROOM(SAND_INN, 7, 2), KOBOLD(EARED, BEANIE, 2, 3, ITEM_CLOTH_BODY, 0), 0, TRADE_DRINK, -1 },
    { "Nyirkos Nándor", IN_ROOM(DEEP_INN, 16, 2), KOBOLD(HORNED, DREADS, 1, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_DRINK, -1 },
    { "Kovász Karcsi", IN_ROOM(BAKERY, 7, 4), KOBOLD(SHAGGY, BEANIE, 5, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Gőzös Gedeon", IN_ROOM(BATH, 12, 11), KOBOLD(HORNED, MOHAWK, 2, 0, 0, 0), 0, TRADE_NONE, -1 },
    { "Szomjas Szultán", IN_ROOM(PALACE, 12, 3), KOBOLD(EARED, DREADS, 3, 2, ITEM_CLOTH_BODY, ITEM_PLATE_HEAD), 0, TRADE_NONE, -1 },
    { "Ezeréves Eugénia", IN_ROOM(OLD_TREE, 12, 7), KOBOLD(SHAGGY, DREADS, 4, 1, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1 },

    { "Pernye Bódog", IN_ROOM(TAVERN, 4, 10), KOBOLD(SHAGGY, BEANIE, 5, 2, ITEM_LEATHER_BODY, 0), TOWNSFOLK },
    { "Koldus", 66, 44, KOBOLD(SHAGGY, BEANIE, 2, 2, 0, 0), TOWNSFOLK },
    { "Kidobó", 79, 43, KOBOLD(HORNED, MOHAWK, 0, 0, ITEM_PLATE_BODY, 0), TOWNSFOLK },

    { "Sztrájkoló Sanyi", IN_ROOM(FORGE, 7, 5), KOBOLD(HORNED, MOHAWK, 1, 2, ITEM_LEATHER_BODY, ITEM_PLATE_HEAD), TOWNSFOLK },
    { "Hívő Huba", IN_ROOM(LOST_TEMPLE, 15, 14), KOBOLD(SHAGGY, BEANIE, 0, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), TOWNSFOLK },

    // A panel.c külön képernyőt nyit hozzá, lásd chest.h
    { "Közös láda", 64, 51, LOOK_CHEST, 0, 0, 0, 0, 0, 0, 0, TRADE_CHEST, -1 },

    // Titkok
    { "A kecske", IN_ROOM(TAVERN, 14, 11), LOOK_GOAT, 0, 0, 0, 0, 0, 0, 0, TRADE_NONE, 0 },
    { "Nedves harmonika", IN_ROOM(TAVERN, 19, 7), LOOK_HARMONICA, 0, 0, 0, 0, 0, 0, 0, TRADE_NONE, 1 },
    { "Feri, a gyakorlóbábu", 55, 46, THING, 0, TRADE_NONE, 2 },
    { "Lángoszlop", 70, 43, THING, 0, TRADE_NONE, 3 },
    { "A második zongora", 81, 46, THING, 0, TRADE_NONE, 4 },
    { "Budi", 70, 3, THING, 0, TRADE_NONE, 5 },
    { "Hirdetőtábla", 67, 41, THING, 0, TRADE_BOARD, 6 },
    { "Etelka", IN_ROOM(OFFICE, 1, 2), THING, 0, TRADE_NONE, 7 },
    { "Réz Rudi", IN_ROOM(BELLS, 7, 3), KOBOLD(HORNED, MOHAWK, 3, 3, ITEM_PLATE_BODY, 0), TOWNSFOLK },
    { "Sós Lili", IN_ROOM(SALTS, 7, 3), KOBOLD(EARED, DREADS, 2, 0, ITEM_CLOTH_BODY, 0), TOWNSFOLK },
    { "Fényes Pál", IN_ROOM(PRISMS, 7, 3), KOBOLD(SHAGGY, BEANIE, 4, 2, ITEM_CLOTH_BODY, 0), TOWNSFOLK },
    { "Hatszoros Hugó", IN_ROOM(GUILD, 11, 6), KOBOLD(SHAGGY, MOHAWK, 5, 1, ITEM_MAIL_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Zseton Zita", IN_ROOM(GOLDBUTT, 12, 1), KOBOLD(EARED, DREADS, 3, 3, ITEM_CLOTH_BODY, 0), TOWNSFOLK },
    { "Pörgő Pali", IN_ROOM(GOLDBUTT, 14, 6), KOBOLD(HORNED, MOHAWK, 1, 2, ITEM_LEATHER_BODY, 0), TOWNSFOLK },
    { "Másnapos Manci", IN_ROOM(GOLDBUTT, 3, 6), KOBOLD(SHAGGY, DREADS, 4, 0, ITEM_CLOTH_BODY, 0), TOWNSFOLK },
    { "Blöff Bianka", IN_ROOM(GOLDBUTT, 21, 6), KOBOLD(EARED, MOHAWK, 5, 1, ITEM_LEATHER_BODY, 0), TOWNSFOLK },

    // Zsebváros, a három család közös városa.
    { "Suttogó Szilárd", 86, 117, KOBOLD(HORNED, BEANIE, 0, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_FAMILY + FAMILY_HAND, -1 },
    { "Kanalas Keresztély", 84, 130, KOBOLD(SHAGGY, MOHAWK, 1, 2, ITEM_LEATHER_BODY, 0), 0, TRADE_FAMILY + FAMILY_SPOON, -1 },
    { "Selyem Szidónia", 97, 117, KOBOLD(EARED, DREADS, 5, 3, ITEM_CLOTH_BODY, 0), 0, TRADE_FAMILY + FAMILY_SOCK, -1 },
    { "Ponyva Pongrác", 97, 130, KOBOLD(HORNED, DREADS, 3, 1, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_SHOP + SHOP_BLACK, -1 },
    { "Vaksi Tanú", 90, 121, KOBOLD(SHAGGY, BEANIE, 4, 2, ITEM_CLOTH_BODY, 0), TOWNSFOLK },
    // Alsókorty főterén, a Lángoszloptól délre
    { "Batyus Böbe", 71, 49, KOBOLD(EARED, DREADS, 3, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_BAGS, -1 },
    { "Hókusz Hubert", 65, 50, KOBOLD(HORNED, BEANIE, 5, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_TOOLS, -1 },

    // Szarvasliget: itt mindenki beszél a fákkal, és a fák vissza.
    { "Motyogó Matild", 107, 170, KOBOLD(HORNED, DREADS, 3, 1, ITEM_CLOTH_BODY, 0), 1, TRADE_NONE, -1 },
    { "Agancs Aurél", 101, 174, KOBOLD(HORNED, MOHAWK, 1, 0, ITEM_LEATHER_BODY, 0), 1, TRADE_NONE, -1 },
    { "Kérges Kelemen", 97, 173, KOBOLD(HORNED, BEANIE, 5, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 1, TRADE_NONE, -1 },
    { "Dühöngő Dorka", 111, 177, KOBOLD(HORNED, MOHAWK, 2, 3, ITEM_LEATHER_BODY, 0), 1, TRADE_NONE, -1 },
    { "Zuzmó Zsófi", 109, 173, KOBOLD(HORNED, DREADS, 4, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1 },
    { "Makk Marci", 113, 178, KOBOLD(HORNED, BEANIE, 0, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_DRINK, -1 },
    { "Tompa Titusz", 102, 178, KOBOLD(HORNED, MOHAWK, 3, 0, ITEM_LEATHER_BODY, 0), 0, TRADE_SHOP + SHOP_HART, -1 },
    { "Révész Rémusz", 93, 173, KOBOLD(HORNED, BEANIE, 5, 3, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1 },
    { "Hirdetőtábla", 102, 174, THING, 0, TRADE_BOARD, -1 },

    // Dérfalva: a füst mindent lelassít.
    { "Lassú Lőrinc", 253, 119, KOBOLD(SHAGGY, DREADS, 2, 1, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 1, TRADE_NONE, -1 },
    { "Répa Rezső", 247, 119, KOBOLD(SHAGGY, BEANIE, 0, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 1, TRADE_NONE, -1 },
    { "Bunda Berta", 255, 113, KOBOLD(SHAGGY, MOHAWK, 4, 2, ITEM_LEATHER_BODY, 0), 0, TRADE_DRINK, -1 },
    { "Ásító Ági", 246, 113, KOBOLD(SHAGGY, DREADS, 5, 3, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1 },
    { "Jégtörő Jákób", 258, 121, KOBOLD(SHAGGY, BEANIE, 1, 2, ITEM_LEATHER_BODY, 0), 0, TRADE_NONE, -1 },
    { "Hirdetőtábla", 254, 116, THING, 0, TRADE_BOARD, -1 },

    // Éjerdő, Lidércfalva: mindenki fél mindenkitől
    { "Rezzenő Regő", 56, 228, KOBOLD(EARED, DREADS, 2, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Kukucs Kálmán", 46, 237, KOBOLD(HORNED, BEANIE, 4, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_NONE, -1 },
    { "Sírásó Simon", 60, 246, KOBOLD(SHAGGY, BEANIE, 5, 3, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1 },
    { "Rettegő Renáta", 49, 243, KOBOLD(EARED, MOHAWK, 3, 2, ITEM_CLOTH_BODY, 0), 0, TRADE_DRINK, -1 },
    { "Hirdetőtábla", 55, 239, THING, 0, TRADE_BOARD, -1 },

    // Aranyág: mindenki éhes
    { "Dagadt Dömötör", 46, 367, KOBOLD(SHAGGY, BEANIE, 1, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Hordós Hortenzia", 57, 384, KOBOLD(HORNED, DREADS, 3, 2, ITEM_LEATHER_BODY, 0), 0, TRADE_NONE, -1 },
    { "Makkos Márió", 44, 376, KOBOLD(EARED, BEANIE, 0, 1, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1 },
    { "Vadkörte Vali", 56, 358, KOBOLD(SHAGGY, DREADS, 4, 0, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1 },
    { "Hirdetőtábla", 49, 363, THING, 0, TRADE_BOARD, -1 },

    // Zsebváros többi lakója
    { "Kopó Kornél", 85, 121, KOBOLD(HORNED, BEANIE, 5, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1 },
    { "Pletyi Panna", 94, 130, KOBOLD(EARED, DREADS, 1, 3, ITEM_CLOTH_BODY, 0), 0, TRADE_DRINK, -1 },
    { "Zálogos Zénó", 86, 132, KOBOLD(SHAGGY, MOHAWK, 2, 1, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1 },
    { "Hirdetőtábla", 95, 121, THING, 0, TRADE_BOARD, -1 },

    // Üstváros feltalálói: senki nem alszik
    { "Pörgő Pepita", 149, 57, KOBOLD(EARED, MOHAWK, 3, 1, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1 },
    { "Csavar Csenge", 143, 36, KOBOLD(HORNED, DREADS, 1, 3, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1 },
    { "Tikkadt Tibor", 155, 44, KOBOLD(SHAGGY, BEANIE, 4, 2, ITEM_MAIL_BODY, 0), 0, TRADE_NONE, -1 },
    { "Hirdetőtábla", 151, 41, THING, 0, TRADE_BOARD, -1 },

    // Cseppfalva gondolkodói
    { "Fejjel Lefelé Frigyes", 401, 406, KOBOLD(EARED, DREADS, 5, 0, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1 },
    { "Barlangi Benedek", 396, 410, KOBOLD(SHAGGY, DREADS, 0, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Irattári Irma", 408, 415, KOBOLD(HORNED, BEANIE, 2, 3, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1 },
    { "Spóra Soma", 397, 419, KOBOLD(SHAGGY, MOHAWK, 4, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_NONE, -1 },
    { "Hirdetőtábla", 401, 413, THING, 0, TRADE_BOARD, -1 },

    // Borostyánlépcső és Vihartű: rossz az idő, minden értelemben
    { "Tegnapi Tódor", 106, 243, KOBOLD(SHAGGY, BEANIE, 3, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Jövendő Julis", 114, 239, KOBOLD(EARED, DREADS, 2, 1, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1 },
    { "Hirdetőtábla", 111, 243, THING, 0, TRADE_BOARD, -1 },
    { "Villám Vilmos", 111, 286, KOBOLD(HORNED, MOHAWK, 4, 3, ITEM_MAIL_BODY, ITEM_PLATE_HEAD), 0, TRADE_NONE, -1 },
    { "Viharvert Vanda", 105, 282, KOBOLD(SHAGGY, DREADS, 1, 2, ITEM_LEATHER_BODY, 0), 0, TRADE_NONE, -1 },

    // Szomjas-sivatag: aki lát valamit, az biztosan nincs ott
    { "Délibáb Dezső", 157, 374, KOBOLD(SHAGGY, DREADS, 3, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Csali Csilla", 187, 370, KOBOLD(EARED, MOHAWK, 1, 3, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1 },
    { "Teve Teodóra", 161, 380, KOBOLD(HORNED, DREADS, 2, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_NONE, -1 },
    { "Vizes Vendel", 185, 377, KOBOLD(HORNED, BEANIE, 4, 0, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1 },
    { "Hirdetőtábla", 176, 376, THING, 0, TRADE_BOARD, -1 },

    // Lángtorok: mindenki biztos a dolgában, és mindenkinek ég a haja
    { "Zuhanó Zoli", 166, 230, KOBOLD(SHAGGY, MOHAWK, 5, 3, ITEM_LEATHER_BODY, ITEM_MAIL_HEAD), 0, TRADE_NONE, -1 },
    { "Perzselt Petra", 175, 232, KOBOLD(HORNED, DREADS, 1, 2, ITEM_MAIL_BODY, 0), 0, TRADE_NONE, -1 },
    { "Randizó Rudolf", 161, 234, KOBOLD(EARED, BEANIE, 3, 1, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1 },
    { "Olvadt Olivér", 174, 239, KOBOLD(SHAGGY, DREADS, 0, 0, ITEM_LEATHER_BODY, 0), 0, TRADE_DRINK, -1 },
    { "Hirdetőtábla", 170, 233, THING, 0, TRADE_BOARD, -1 },

    // Túlfüst: amit elengedtek, és amit elfelejtettek
    { "Elfelejtett Elek", 342, 73, KOBOLD(SHAGGY, BEANIE, 4, 2, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1 },
    { "Zongorás Zsuzsa", 350, 70, KOBOLD(EARED, DREADS, 2, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Álomcsősz Ábel", 352, 82, KOBOLD(HORNED, BEANIE, 0, 1, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Hirdetőtábla", 345, 77, THING, 0, TRADE_BOARD, -1 },

    // Pöfetegdzsungel: egy expedíció, egy kommuna, egy közös fejfájás
    { "Expedíció Ede", 266, 456, KOBOLD(HORNED, MOHAWK, 3, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1 },
    { "Mi Mónika", 272, 455, KOBOLD(SHAGGY, DREADS, 5, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Micélium Misi", 262, 444, KOBOLD(EARED, BEANIE, 4, 1, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1 },
    { "Térkép Tamara", 271, 447, KOBOLD(HORNED, DREADS, 1, 3, ITEM_LEATHER_BODY, 0), 0, TRADE_NONE, -1 },
    { "Hirdetőtábla", 265, 449, THING, 0, TRADE_BOARD, -1 },

    // Tengerfenék: itt minden rímel, az is, ami fáj
    { "Buborék Barnabás", 566, 81, KOBOLD(SHAGGY, MOHAWK, 2, 1, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Kagyló Klára", 560, 81, KOBOLD(EARED, DREADS, 5, 3, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1 },
    { "Felügyelő Fülöp", 574, 82, KOBOLD(HORNED, BEANIE, 0, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1 },
    { "Süllyedt Szabolcs", 579, 82, KOBOLD(SHAGGY, BEANIE, 1, 0, ITEM_MAIL_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Hirdetőtábla", 569, 82, THING, 0, TRADE_BOARD, -1 },

    // Fagyperem: a csillagászok várnak, a többiek hallgatnak
    { "Csillagász Csaba", 240, 42, KOBOLD(EARED, DREADS, 0, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Unott Ursula", 248, 42, KOBOLD(HORNED, BEANIE, 3, 0, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1 },
    { "Hallgatag Hedda", 242, 48, KOBOLD(SHAGGY, BEANIE, 5, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Hirdetőtábla", 241, 44, THING, 0, TRADE_BOARD, -1 },

    // Feketejég: a buli nem áll meg, a vendégek meg nem élnek
    { "Házibuli Henrik", 241, 223, KOBOLD(HORNED, MOHAWK, 4, 3, ITEM_LEATHER_BODY, 0), 0, TRADE_DRINK, -1 },
    { "Kísértet Kornélia", 244, 219, KOBOLD(SHAGGY, DREADS, 0, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Matróz Manó", 236, 222, KOBOLD(EARED, BEANIE, 1, 1, ITEM_LEATHER_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Hirdetőtábla", 238, 226, THING, 0, TRADE_BOARD, -1 },

    // Hamutál: kiégett istenek és egy nagyon nagy csikk
    { "Kiégett Kronosz", 343, 239, KOBOLD(HORNED, DREADS, 5, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Nihil Natasa", 353, 238, KOBOLD(EARED, BEANIE, 0, 0, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1 },
    { "Csikkmérő Márk", 342, 230, KOBOLD(SHAGGY, MOHAWK, 2, 3, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1 },
    { "Hirdetőtábla", 345, 237, THING, 0, TRADE_BOARD, -1 },

    // A kasztok mesterei Alsókortyban
    { "Pofon Piusz", 59, 41, KOBOLD(HORNED, BEANIE, 1, 3, ITEM_PLATE_BODY, 0), 0, TRADE_NONE, -1 },
    { "Céltalan Celeszta", 84, 41, KOBOLD(EARED, DREADS, 4, 0, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1 },
    { "Láng Leopold", 61, 52, KOBOLD(SHAGGY, MOHAWK, 5, 1, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1 },
    { "Dobos Dorottya", 82, 52, KOBOLD(SHAGGY, DREADS, 2, 2, ITEM_LEATHER_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1 },
    { "Senki Szabolcs", 58, 48, KOBOLD(EARED, BEANIE, 0, 2, ITEM_CLOTH_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1 },
    { "Gránit Gréta", 85, 48, KOBOLD(HORNED, DREADS, 3, 2, ITEM_PLATE_BODY, ITEM_PLATE_HEAD), 0, TRADE_NONE, -1 },

    // Városi mesterek: naponta egy megrendelés minden mesterséghez
    { "Kovakő Kunó", 58, 239, KOBOLD(HORNED, MOHAWK, 2, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_ORDERS, -1 },
    { "Mázas Margit", 53, 359, KOBOLD(SHAGGY, BEANIE, 4, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_ORDERS, -1 },
    { "Fogaskerék Frici", 155, 45, KOBOLD(EARED, MOHAWK, 1, 0, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_ORDERS, -1 },
    { "Fércelt Ferenc", 98, 126, KOBOLD(HORNED, BEANIE, 5, 2, ITEM_CLOTH_BODY, 0), 0, TRADE_ORDERS, -1 },
    { "Homokóra Hajna", 163, 380, KOBOLD(EARED, DREADS, 3, 1, ITEM_LEATHER_BODY, ITEM_CLOTH_HEAD), 0, TRADE_ORDERS, -1 },
    { "Izzó Izidor", 166, 240, KOBOLD(SHAGGY, MOHAWK, 0, 3, ITEM_MAIL_BODY, 0), 0, TRADE_ORDERS, -1 },
    { "Zúzmara Zelma", 246, 38, KOBOLD(HORNED, DREADS, 4, 2, ITEM_MAIL_BODY, ITEM_CLOTH_HEAD), 0, TRADE_ORDERS, -1 },
    { "Kalapos Kelemen", 260, 455, KOBOLD(EARED, BEANIE, 2, 3, ITEM_CLOTH_BODY, ITEM_LEATHER_HEAD), 0, TRADE_ORDERS, -1 },
};
const int town_count = sizeof(npcs) / sizeof(npcs[0]);

static bool folk_near(int x, int z, int reach)
{
    for (int i = 0; i < town_count; i++)
    {
        int dx = npcs[i].x - x, dz = npcs[i].z - z;
        if (npcs[i].name[0] && dx * dx + dz * dz < reach * reach)
            return true;
    }
    return false;
}

void town_init(void)
{
    journal_folk(folk_near);
    static bool ready;
    for (int i = 0; i < town_count && !ready; i++)
        LAND_FIX(npcs[i]);
    ready = true;
}

enum { SECRETS = 8 };

static bool master(int trade) { return trade > TRADE_MASTER && trade < TRADE_MASTER + PROF_COUNT; }
static bool seller(int trade) { return trade == TRADE_PETS || trade == TRADE_PAINT || trade == TRADE_BAGS || trade == TRADE_TOOLS || trade >= TRADE_SHOP; }

static bool family_boss(int trade) { return trade >= TRADE_FAMILY && trade < TRADE_FAMILY + FAMILIES; }

static const Npc *open;
static uint8_t secrets;
static uint8_t visits[sizeof(npcs) / sizeof(npcs[0])];

static const NetReward *reward(int local)
{
    return &net_party()->rewards[local];
}

// A szöveg csak DSi módban van a memóriában. DS módban mindenki szűkszavú.
const char *const (*town_talk(const Npc *npc))[2]
{
    static const char *const shy[3][2] = { { "Szevasz.", "" }, { "Na?", "" }, { "Jól van, jól.", "" } };
    static const char *const honk[3][2] = { { "Gá.", "" }, { "Gá, gá.", "" }, { "Gá?", "" } };
    return isDSiMode() ? town_lines[npc - npcs].talk : npc->shape == LOOK_GOOSE ? honk : shy;
}

// Bírja-e a jellemünket. Aki küldetést ad, az úgy gondolja, ahogy a vidéke, a többi vegyesen.
static bool warm_to_us(const Npc *npc)
{
    static const Npc *last;
    static int land;
    if (last != npc)
    {
        last = npc;
        land = -1;
        for (int i = 0; i < quest_count && land < 0; i++)
            if (!strcmp(quest_at(i)->giver, npc->name))
                land = renown_land(quest_at(i)->id);
    }
    return land < 0 || !repute_land(land) ? (npc - npcs) & 1 : repute_land(land) > 0;
}

// Amit a lakók a népünkről mondanak, minden negyedik köszönéskor. Soronként: idegentől, sajáttól.
static const char *const *greeting(const Npc *npc)
{
    static const char *const jokes[BREED_COUNT][6][2] = {
        [BREED_HORNED] = {
            { "Szép agancs! Rátehetem a kalapom?", "Köszi. Meg a kabátom is." },
            { "Vigyázz az ajtóval, szarvas!", "A múltkor vitted a keretet is." },
            { "Fogja az a szarv az adást?", "Mert nálam sehol nincs térerő." },
            { "Szia, tesó! Vakarjuk össze?", "Csak a szarvunkat. Haverok közt." },
            { "Hallottad, mit mondott a tölgy?", "Semmit. De ahogy mondta!" },
            { "Agancstestvér! Neked olcsóbb.", "A fáknak drágább, tudják, miért." },
        },
        [BREED_SHAGGY] = {
            { "Szia! Vagy ez a hátad?", "Fordulj meg, ha szemből állsz." },
            { "Ne a szőnyegre ülj, bozontos!", "Múltkor kiporoltunk." },
            { "Van egy kis süti a bundádban.", "Meg egy kanál. Az az enyém." },
            { "Tesó! Cseréljünk bolhát!", "Az enyém már tud integetni." },
            { "Fázol? Én sem. Soha.", "Néha azért panaszkodom, udvariasságból." },
            { "Bozontos a bozontosnak bolhája.", "Vagyis ölelj meg, te állat!" },
        },
        [BREED_EARED] = {
            { "Nem kiabálok, jó? Látom a füled.", "SZIA! Bocs, megszokás." },
            { "Ha fúj a szél, te hova érsz?", "Kérdem, mert hoznál dohányt." },
            { "Hallottad, mit mondtam rólad?", "Persze hogy hallottad. Bocsánat." },
            { "Pszt! Hallod? Én is. Mi volt az?", "Ja, csak a gyomrom." },
            { "Fülestárs! Suttogok, úgyis érted:", "a sör ma langyos." },
            { "Te is hallod a szomszédot?", "Harminc éve ugyanazt a viccet meséli." },
        },
    };
    int at = npc - npcs, seen = visits[at], mine = reward(net_local_slot())->breed;
    const char *const *grudge = fate_greet(npc->name);
    if (grudge && seen % 2) // Akit a döntésünk érintett, az minden másodszor felemlegeti
        return grudge;
    if (seen >= 2 && (seen + at) % 4 == 2) // Elterjed, milyen vagy
    {
        const char *const *talk = repute_gossip(warm_to_us(npc), seen / 4 + at);
        if (talk)
            return talk;
    }
    if (seen < 2 || (seen + at) % 4 || mine >= BREED_COUNT)
        return town_talk(npc)[(seen + 2) % 3];
    return jokes[mine][(npc->breed == mine ? 3 : 0) + (seen / 4 + at) % 3];
}

const Npc *town_find(const char *name)
{
    for (int i = 0; i < town_count; i++)
        if (!strcmp(npcs[i].name, name))
            return &npcs[i];
    return NULL;
}

// Kinél kezdődik és kinél ér véget: a nevek összevetése drága, ezért egyszer fut.
static uint8_t givers[QUEST_MAX], takers[QUEST_MAX];
_Static_assert(sizeof(npcs) / sizeof(npcs[0]) < 255, "A lakók sorszáma egy bájt");

static void find_hosts(void)
{
    static bool ready;
    for (int i = 0; i < quest_count && !ready; i++)
    {
        const Quest *q = quest_at(i);
        const Npc *giver = town_find(q->giver), *taker = town_find(q->taker);
        givers[q->id] = giver ? giver - npcs + 1 : 0;
        takers[q->id] = taker ? taker - npcs + 1 : 0;
    }
    ready = true;
}

static int my_level(void) { return reward(net_local_slot())->progress.level; }

static int host_of(int slot)
{
    int id = journal_mine.log[slot].id;
    return (journal_mine.log[slot].state & LOG_FAILED ? givers : takers)[id] - 1;
}

// Képkockánként egyszer elég megnézni, változott-e valami. Amíg senki nem jelez, mindig megnézi.
static enum { ALWAYS, LOOK, LOOKED } looked;
void town_tick(void) { looked = LOOK; }

// Lakónként a legfontosabb teendő. Csak akkor számolja újra, ha a napló vagy a szint változott.
static const uint8_t *tasks(void)
{
    static uint8_t found[sizeof(npcs) / sizeof(npcs[0])];
    static uint32_t seen;
    if (looked == LOOKED)
        return found; // Ebben a képkockában már megnézte
    looked = looked == LOOK ? LOOKED : looked;
    uint32_t sum = 2166136261u ^ my_level();
    for (unsigned i = 0; i < sizeof(Journal) / 4; i++)
        sum = (sum ^ ((const uint32_t *)&journal_mine)[i]) * 16777619u;
    int cls = reward(net_local_slot())->progress.class_id;
    sum = (sum ^ cls) * 16777619u;
    for (int land = 0; land < REALMS; land++)
        sum = (sum ^ renown_today(land)) * 16777619u;
    journal_be(cls);
    if (sum == seen)
        return found;
    seen = sum;
    find_hosts();
    memset(found, 0, sizeof(found));
    for (int i = 0; i < quest_count; i++)
    {
        int id = quest_at(i)->id;
        if (givers[id] && journal_offered(&journal_mine, id, my_level()))
            found[givers[id] - 1] = TASK_OFFERED;
    }
    for (int slot = 0; slot < LOG_ROOM; slot++)
    {
        const Quest *q = journal_at(&journal_mine, slot);
        int host = q ? host_of(slot) : -1, now = journal_ready(&journal_mine, slot) ? TASK_READY : TASK_WAITING;
        if (host >= 0 && found[host] < now)
            found[host] = now;
    }
    return found;
}

int town_task(const Npc *npc) { return npc >= npcs && npc < npcs + town_count ? tasks()[npc - npcs] : 0; }

const char *town_role(const Npc *npc)
{
    int task = town_task(npc);
    if (task == TASK_READY)
        return "? Jutalom";
    if (task == TASK_OFFERED)
        return "! Küldetés";
    const char *job = folk_job(npc->name);
    return job ? job : "Beszéd";
}

bool town_here(const Npc *npc) { return !quests_away(npc->name); }

const Npc *town_near(int x, int z)
{
    const Npc *best = NULL;
    int distance = 5; // Két mezőnél közelebb
    for (int i = 0; i < town_count; i++)
    {
        int dx = npcs[i].x - x, dz = npcs[i].z - z;
        if (dx < -2 || dx > 2)
            continue;
        if (dx * dx + dz * dz < distance && npcs[i].name[0] && town_here(&npcs[i]))
        {
            distance = dx * dx + dz * dz;
            best = &npcs[i];
        }
    }
    return best;
}

bool town_goal(int slot, int x, int z, int *to_x, int *to_z)
{
    const Quest *q = journal_at(&journal_mine, slot);
    const Npc *host = NULL;
    if (q && !journal_ready(&journal_mine, slot) && !(journal_mine.log[slot].state & LOG_FAILED))
    {
        if (quests_goal(slot, to_x, to_z))
            return true;
        if (q->kind != Q_ESCORT)
            return false; // Most nincs hova menni: bent van a csarnokban, vagy nincs esemény
        host = town_find(q->giver); // Kísérni innen kell
    }
    else if (q)
        host = town_find(journal_host(&journal_mine, slot));
    else if (!journal_used(&journal_mine))
    {
        // Üres naplóval a legközelebbi felkiáltójel a cél, ugyanazon a földrészen.
        const uint8_t *task = tasks();
        int best = 1 << 30;
        for (int i = 0; i < town_count; i++)
        {
            int a = npcs[i].x, b = npcs[i].z;
            if (task[i] != TASK_OFFERED)
                continue;
            if (indoor(b) && inner_gate(a, b) != inner_gate(x, z))
            {
                const Passage *gate = &gates[inner_gate(a, b)];
                a = gate->x;
                b = gate->z;
            }
            int far = (a - x) * (a - x) + (b - z) * (b - z);
            if (far < best && far < 400 * 400)
            {
                best = far;
                host = &npcs[i];
            }
        }
    }
    if (!host)
        return false;
    *to_x = host->x;
    *to_z = host->z;
    return true;
}

int town_secrets(void)
{
    return __builtin_popcount(secrets);
}

uint8_t town_memory(void) { return secrets; }

void town_remember(uint8_t found)
{
    secrets = found & ((1 << SECRETS) - 1);
}

int town_secret_count(void)
{
    return SECRETS;
}

// --- Párbeszéd -------------------------------------------------------------

// Ami a nála álló kobolddal elintézhető: előbb a jutalmak, aztán az újak, végül ami még
// folyamatban van. A végén jön a boltja.
static uint16_t pages[LOG_ROOM * 2];
static int page_count, page, pick;
static uint32_t heard[2][QUEST_MAX / 32]; // Ezt a párbeszédet már láttuk, kikapcsolásig

static int shown_quest(void) { return page < page_count ? pages[page] : 0; }
static int shown_slot(void) { return journal_slot(&journal_mine, shown_quest()); }

static void add_page(int id)
{
    if (page_count < (int)(sizeof(pages) / sizeof(pages[0])))
        pages[page_count++] = id;
}

static void find_pages(void)
{
    int me = open - npcs;
    page_count = page = pick = 0;
    find_hosts();
    if (open < npcs || me >= town_count)
        return;
    for (int slot = 0; slot < LOG_ROOM; slot++)
        if (journal_ready(&journal_mine, slot) && host_of(slot) == me)
            add_page(journal_mine.log[slot].id);
    for (int i = 0; i < quest_count; i++)
        if (givers[quest_at(i)->id] == me + 1 && journal_offered(&journal_mine, quest_at(i)->id, my_level()))
            add_page(quest_at(i)->id);
    // Akinek boltja is van, annál a folyamatban lévő feladat nem takarja el az árut.
    for (int slot = 0; slot < LOG_ROOM && (open->trade == TRADE_NONE || open->trade == TRADE_DRINK); slot++)
        if (journal_mine.log[slot].id && !journal_ready(&journal_mine, slot) && host_of(slot) == me)
            add_page(journal_mine.log[slot].id);
}

// A lakó hangján, amit épp mond: a jelenet sora, vagy a köszöntése.
static void speak(void)
{
    if (talk_active())
    {
        const DialogLine *said = talk_line();
        if (said && said->speaker)
            voice_say(said->speaker, said->text);
        return;
    }
    if (open)
        voice_say(open->name, greeting(open)[0]);
}

// A lap párbeszéde, ha még nem hallottuk.
static void open_page(void)
{
    int id = shown_quest(), slot = shown_slot();
    bool done = journal_ready(&journal_mine, slot);
    pick = 0;
    if (!id || journal_daily(&journal_mine, id) || (slot >= 0 && !done) || heard[done][id >> 5] >> (id & 31) & 1)
        return;
    heard[done][id >> 5] |= 1u << (id & 31);
    dialog_listen(reward(net_local_slot())->breed);
    if (talk_start(id, done))
        speak();
}

void town_open(const Npc *npc)
{
    open = npc;
    visits[npc - npcs]++;
    if (npc->secret >= 0)
        secrets |= 1 << npc->secret;
    find_pages();
    open_page();
    if (!talk_active())
        speak();
    else if (!talk_line()->speaker)
        voice_say(npc->name, "Hm."); // Leírással kezdődik a jelenete, de felfigyel rád
}

bool town_talking(void)
{
    return open;
}

bool town_close(void)
{
    bool was = open;
    market_close();
    open = NULL;
    craft_master_leave();
    talk_end();
    return was;
}

bool town_skip(void)
{
    if (talk_active())
    {
        talk_end();
        return true;
    }
    // Amit most nem kér, átlapozza. Az utolsó után a boltja jön, ha van neki.
    if (!open || page >= page_count || (page + 1 == page_count && open->trade == TRADE_NONE))
        return false;
    page++;
    open_page();
    return true;
}

void town_turn(int step)
{
    int slot = shown_slot();
    if (!talk_active() && open && journal_ready(&journal_mine, slot) && journal_at(&journal_mine, slot)->prize == PRIZE_CHOICE)
        pick = (pick + step + PRIZE_ITEMS) % PRIZE_ITEMS;
}

// Az ablak nyitva marad: jön a következő dolga.
static void next_task(void)
{
    find_pages();
    if (page_count && shown_slot() < 0)
        open_page();
    else if (page_count && journal_ready(&journal_mine, shown_slot()))
        open_page();
    else
        open = NULL;
}

// Hányadik városi mester: ennyiedik bit a napi leadások közt.
static int city_of(const Npc *npc)
{
    int city = 0;
    for (const Npc *n = npcs; n < npc; n++)
        city += n->trade == TRADE_ORDERS;
    return city;
}

static void order_talk(void)
{
    int city = city_of(open), day = daily_today(), skill = craft_mine.skill;
    if (!order_ready(city, day, &craft_mine))
        open = NULL;
    else if (!net_craft_busy() && order_finish(city, day, &craft_mine))
    {
        net_craft_action(ORDER, skill / 10, 0);
        panel_changed();
    }
}

int town_confirm(void)
{
    if (!open)
        return -1;
    if (talk_active())
    {
        if (!talk_next())
            town_skip(); // Vége: jön a feladat vagy a bolt
        speak();
        return -1;
    }
    int id = shown_quest(), slot = shown_slot();
    if (id && journal_ready(&journal_mine, slot))
    {
        bool daily = journal_daily(&journal_mine, id);
        if (quests_claim(slot, pick))
        {
            next_task();
            if (!daily)
                fates_ui_claimed(id);
        }
        return -1;
    }
    if (id && slot < 0)
    {
        int taken = quests_take(id);
        if (taken >= 0)
        {
            panel_track(taken);
            next_task();
        }
        return -1;
    }
    if (id && journal_mine.log[slot].state & LOG_FAILED)
    {
        journal_again(&journal_mine, slot);
        panel_track(slot);
        open = NULL;
        return -1;
    }
    if (id && open->trade == TRADE_NONE)
    {
        panel_track(slot);
        open = NULL;
        return -1;
    }
    if (open->trade == TRADE_BOARD)
    {
        open = NULL;
        jobs_ui_board();
        return -1;
    }
    if (open->trade == TRADE_SMITH)
        return UPGRADE;
    if (seller(open->trade))
    {
        market_open(open->trade == TRADE_PETS ? MARKET_PETS : open->trade == TRADE_PAINT ? MARKET_PAINT
                    : open->trade == TRADE_BAGS ? MARKET_BAGS : open->trade == TRADE_TOOLS ? MARKET_TOOLS
                    : open->trade - TRADE_SHOP);
        return -1;
    }
    if (family_boss(open->trade))
    {
        int family = open->trade - TRADE_FAMILY;
        open = NULL;
        mafia_ui_open(family, true);
        return -1;
    }
    if (open->trade == TRADE_ORDERS)
    {
        order_talk();
        return -1;
    }
    if (master(open->trade))
    {
        craft_master_accept(open->trade - TRADE_MASTER);
        return -1;
    }
    open = NULL;
    return -1;
}

int town_touch(int x, int y)
{
    if (talk_active() && (y < 119 || x >= 85))
        return town_confirm();
    if (talk_active())
    {
        town_skip();
        return -1;
    }
    if (y < 119)
    {
        // A felkínált tárgyak sorai.
        if (y >= 78 && y < 78 + PRIZE_ITEMS * 13)
            town_turn((y - 78) / 13 - pick);
        return -1;
    }
    if (x >= 85)
        return town_confirm();
    if (open->trade == TRADE_DRINK)
        return BUY_DRINK;
    if (!town_skip())
        open = NULL;
    return -1;
}

// Egy választható jutalom sora: neve, helye, a kasztnak valónál csillag.
static void draw_prize(int y, const Item *item, bool chosen, bool mine)
{
    static const char *const slots[SLOT_COUNT] = { [SLOT_WEAPON] = "fegyver", [SLOT_HEAD] = "fej", [SLOT_BODY] = "test", [SLOT_LEGS] = "láb",
                                                   [SLOT_HANDS] = "kéz", [SLOT_OFFHAND] = "bal kéz", [SLOT_RING] = "gyűrű", [SLOT_AMULET] = "nyaklánc" };
    const ItemDef *def = content_item(item->base_id);
    const char *slot = slots[def->slot] ? slots[def->slot] : "";
    ui_fill(8, y - 1, 240, 12, chosen ? DEEP : INK);
    if (chosen)
        ui_outline(8, y - 1, 240, 12, GOLD);
    label(12, y, item->rarity >= RARITY_HEROIC ? PLUM : BLUE, ui_name(def->name));
    char text[32];
    snprintf(text, sizeof(text), mine ? "neked való, %s" : "%s", slot);
    label(244 - ui_text_width(text), y, mine ? MINT : MUTE, text);
}

// Ha naponta újra kéri: elfelejtette, hogy egyszer már megcsináltuk.
static const char *const *again(int id, bool taken)
{
    static const char *const ask[][2] = {
        { "Szia! Ismerjük egymást? Mindegy.", "Volna egy vadonatúj problémám." },
        { "Képzeld, megint az van, ami tegnap.", "Mi volt tegnap? Na, az." },
        { "Ezt már kértem tőled? Biztos?", "Akkor tudod is, hogy kell." },
        { "Elszívtam a listát, amin rajta volt,", "hogy ez már kész. Újra!" },
        { "Tegnap megoldottad. Olyan jó volt,", "hogy visszacsináltam." },
    };
    static const char *const thank[2] = { "Várj, te ki vagy? Ja! Te vagy az!", "Holnap se fogok emlékezni rá." };
    return taken ? thank : ask[(id + daily_today()) % (sizeof(ask) / sizeof(ask[0]))];
}

void town_panel(int local)
{
    if (!open)
        return;
    if (talk_active())
    {
        talk_draw(open->name);
        return;
    }
    const NetReward *r = reward(local);
    int slot = shown_slot();
    const Quest *quest = quest_def(shown_quest());
    bool full = false; // Nincs hely a naplóban vagy a táskában: a szalag üzenete innen nem látszik
    bool taken = slot >= 0, ready = journal_ready(&journal_mine, slot), late = taken && journal_mine.log[slot].state & LOG_FAILED;
    const char *const *talk = greeting(open);
    const char *button = "Na, szevasz";
    bool daily = quest && journal_daily(&journal_mine, quest->id);
    if (daily)
        talk = again(quest->id, taken);
    char text[64], first[64], second[64], offer[64];

    wood(0, 156);
    label(10, 10, GOLD, open->name);
    snprintf(text, sizeof(text), "%d garas", r->garas);
    label(246 - ui_text_width(text), 10, MUTE, text);
    card(4, 25, 248, 34, SLATE);
    label(12, 30, PAPER, talk[0]);
    label(12, 43, PAPER, talk[1]);
    card(4, 62, 248, 54, INK);
    if (quest)
    {
        label(12, 66, GOLD, quest->title);
        int part, whole;
        journal_part(quest->id, &part, &whole);
        int n = snprintf(text, sizeof(text), "%s%d. szint%s", daily ? "napi, " : "", quest->level, quest->group ? ", csapat" : "");
        if (whole > 1 && !daily)
            snprintf(text + n, sizeof(text) - n, "  %d/%d", part, whole);
        label(244 - ui_text_width(text), 66, quest->level > r->progress.level + 2 ? ROSE : MUTE, text);
        Item item;
        if (ready && prize_item(quest, r->progress.class_id, 0, &item))
        {
            for (int i = 0; i < PRIZE_ITEMS && prize_item(quest, r->progress.class_id, i, &item); i++)
                draw_prize(78 + i * 13, &item, i == pick, i == 0);
            full = !craft_bag_room;
            button = full ? "Tele a táskád, üríts!" : "A   Ezt kérem";
        }
        else
        {
            label(12, 78, MUTE, quest->story);
            label(12, 90, late ? ROSE : MINT, late ? "Lejárt az idő. Még egyszer?" : quest->goal);
            if (taken && !ready && journal_need(quest))
                snprintf(text, sizeof(text), "%d / %d", journal_mine.log[slot].count, quest->count);
            else
                quests_reward(quest, text, sizeof(text));
            full = !taken && journal_used(&journal_mine) >= LOG_ROOM;
            label(12, 102, full ? ROSE : GOLD, full ? "Tele a naplód. Adj le vagy dobj el valamit!" : text);
            button = full ? "Tele a napló" : ready ? "A   Jutalom átvétele" : late ? "A   Újra!" : taken ? "A   Megyek már" : "A   Elvállalom";
        }
    }
    else if (open->trade == TRADE_SMITH)
    {
        label(12, 66, GOLD, "Fegyver nemesítése");
        label(12, 78, MUTE, "Egy fokkal ritkább és erősebb lesz.");
        if (r->rarity >= RARITY_LEGENDARY)
            label(12, 96, MINT, "Ennél jobb már nem lesz.");
        else
        {
            snprintf(text, sizeof(text), "Ára: %d garas", UPGRADE_PRICE(r->rarity));
            label(12, 96, r->garas >= UPGRADE_PRICE(r->rarity) ? MINT : ROSE, text);
            button = "A   Kalapáld";
        }
    }
    else if (seller(open->trade))
    {
        bool pets = open->trade == TRADE_PETS, paint = open->trade == TRADE_PAINT, bags = open->trade == TRADE_BAGS, tools = open->trade == TRADE_TOOLS;
        label(12, 66, GOLD, pets ? "Hátasok és kísérők" : paint ? "Festékek tégelyben" : bags ? "Hátizsákok" : tools ? "Varázstárgyak" : shop_name(open->trade - TRADE_SHOP));
        label(12, 82, MUTE, pets ? "Földön járók, repülők, hasznos társak."
              : paint ? "Páncélra, sisakra, csizmára, pajzsra."
              : bags ? "Nagyobb táska: több hely a zsákmánynak." : tools ? "Nem fogynak el, csak pihennek egy kicsit." : "Tíz tárgy, mindegyik szinthez kötve.");
        label(12, 98, MINT, pets ? "A gyorsabb hátas drágább."
              : paint ? "Festeni a Táska lapon, a babára bökve."
              : bags ? "Ami a régiben van, átkerül az újba." : tools ? "Tedd valamelyik gombra a térkép mellett!" : "A szám a tárgy szintje, alatta az ára.");
        button = "A   Mutasd az árut";
    }
    else if (family_boss(open->trade))
    {
        int family = open->trade - TRADE_FAMILY, trust = ties_mine.trust[family];
        label(12, 66, GOLD, family_name(family));
        snprintf(text, sizeof(text), "Neked: %s, bizalom: %+d", family_rank(trust), trust);
        label(12, 82, trust <= TRUST_FEUD ? ROSE : MINT, text);
        int opinion = repute_family(family);
        label(12, 98, opinion > 0 ? MINT : opinion < 0 ? ROSE : MUTE,
              repute_sworn() == family ? "Közéjük tartozol. Örökre."
              : trust <= TRUST_FEUD ? "Nála lehet békét venni."
              : opinion > 0 ? "Bírják a fajtádat: olcsóbb, jobb bér." : opinion < 0 ? "Nem bírják a fajtádat: neked drágább."
              : "Munka, védelem, feketepiac.");
        button = "A   Üzletről lenne szó";
    }
    else if (open->trade == TRADE_ORDERS)
    {
        int city = city_of(open), day = daily_today();
        Order order = order_at(city, day, &craft_mine);
        label(12, 66, GOLD, "A mai megrendelés");
        if (!craft_mine.prof)
        {
            label(12, 82, PAPER, "Előbb tanulj ki egy mesterséget!");
            label(12, 98, MUTE, "Alsókortyban hét mester is tanít.");
        }
        else if (order_done(city, day) || !order.count)
        {
            label(12, 82, MINT, "Mára ennyi volt, kösz!");
            label(12, 98, MUTE, "Holnap megint kell valami.");
        }
        else
        {
            int have = craft_have(&craft_mine, order.kind);
            bool done = have >= order.count;
            snprintf(text, sizeof(text), "%d / %d  %s", have > order.count ? order.count : have, order.count, ui_name(craft_kind_name(order.kind)));
            label(12, 82, done ? MINT : PAPER, text);
            snprintf(text, sizeof(text), "+%d garas  XP  +1 szint", order_garas(craft_mine.skill));
            label(12, 98, GOLD, text);
            button = done ? "A   Tessék, itt van" : "A   Szerzek";
        }
    }
    else if (master(open->trade))
    {
        craft_master_offer(open->trade - TRADE_MASTER, first, second, offer, sizeof(offer));
        if (craft_master_duty(open->trade - TRADE_MASTER))
        {
            const DutyDef *duty = duty_def(craft_mine.prof, duty_mine.step);
            snprintf(text, sizeof(text), "%d / %d", duty_mine.step + 1, DUTY_STEPS);
            card(4, 25, 248, 34, SLATE); // A mester a küldetésről beszél
            label(12, 30, PAPER, duty->story[0]);
            label(12, 43, PAPER, duty->story[1]);
            label(12, 66, GOLD, duty->title);
            label(244 - ui_text_width(text), 66, MUTE, text);
            label(12, 82, MINT, first);
            label(12, 98, GOLD, second);
        }
        else
        {
            label(12, 70, GOLD, first);
            label(12, 86, MINT, second);
        }
        button = offer;
    }
    else if (open->secret >= 0 && open->trade == TRADE_NONE)
    {
        label(12, 70, PLUM, "Titok");
        snprintf(text, sizeof(text), "%d / %d megvan", town_secrets(), SECRETS);
        label(12, 86, MINT, town_secrets() == SECRETS ? "Mind megvan. A kecske bólintott." : text);
    }
    else if (open->trade == TRADE_BOARD)
    {
        label(12, 66, GOLD, "Hirdetőtábla");
        label(12, 82, MUTE, "A környék apró bajai, cetlikre írva.");
        label(12, 98, MINT, "Mindig akad rajta új.");
        button = "A   Elolvasom";
    }
    else
        label(12, 82, MUTE, "Ennyit tudott mondani.");

    card(7, 119, 72, 31, SLATE);
    if (open->trade == TRADE_DRINK)
    {
        snprintf(text, sizeof(text), "Ital: %d", DRINK_PRICE);
        ui_text_center(43, 124, text, r->garas >= DRINK_PRICE && r->potions < DRINK_MAX ? PAPER : MUTE, false);
        snprintf(text, sizeof(text), "%d / %d", r->potions, DRINK_MAX);
        ui_text_center(43, 136, text, MUTE, false);
    }
    else
        ui_text_center(43, 129, page + 1 < page_count || (quest && open->trade != TRADE_NONE) ? "B   Más" : "B   Vissza", PAPER, false);
    card(85, 119, 164, 31, full ? SLATE : GOLD);
    ui_text_center(167, 129, button, full ? MUTE : NIGHT, false);
}

// --- Rajz ------------------------------------------------------------------

static void part(int x, int y, int z, int w, int h, int d, int top, int tile, rgb color)
{
    gfx_box(&(Box){ x, y, z, w, h, d, top, tile, tile, tile }, color);
}

static void draw_goose(int frame)
{
    rgb beak = RGB15(31, 16, 3);
    int nod = sinLerp(frame * 200 & 32767) / FX_ONE;
    part(-3, 0, 0, 2, 7, 3, 26, TILE_PLAIN, beak);
    part(3, 0, 0, 2, 7, 3, 26, TILE_PLAIN, beak);
    part(0, 6, -1, 7, 11, 11, 22, TILE_SNOW, WHITE);
    part(0, 14, 8, 2, 17, 2, 28, TILE_SNOW, WHITE);
    part(0, 29 + nod, 10, 4, 6, 5, 24, TILE_SNOW, WHITE);
    part(0, 30 + nod, 16, 2, 2, 4, 20, TILE_PLAIN, beak);
    part(9, 8, 2, 2, 9, 7, 30, TILE_LEATHER, RGB15(18, 10, 5)); // Aktatáska
}

static void draw_goat(void)
{
    rgb coat = RGB15(27, 26, 23), horn = RGB15(14, 12, 10);
    for (int x = -1; x <= 1; x += 2)
        for (int z = -1; z <= 1; z += 2)
            part(x * 5, 0, z * 9, 2, 11, 2, 30, TILE_HAIR, coat);
    part(0, 10, 0, 7, 11, 13, 29, TILE_HAIR, coat);
    part(0, 18, 14, 4, 12, 6, 24, TILE_HAIR, coat);
    part(0, 13, 19, 1, 6, 1, 10, TILE_HAIR, WHITE);
    for (int x = -1; x <= 1; x += 2)
    {
        part(x * 3, 29, 12, 1, 9, 2, 10, TILE_ROCK, horn);
        part(x * 4, 24, 18, 1, 2, 2, 32, TILE_PLAIN, RGB15(31, 25, 4)); // Néz
    }
}

// A pult majdnem akkora, mint egy kobold: aki mögötte áll, sámlin áll.
static int32_t floor_of(const Npc *npc, int32_t x, int32_t z)
{
    return world_height(x, z) + (world_prop(npc->x, npc->z + 1) == PROP_BAR ? FX(0.5) : 0);
}

static void draw_chest(void)
{
    rgb iron = RGB15(16, 16, 19);
    part(0, 0, 0, 14, 11, 9, 32, TILE_PLANKS, RGB15(27, 18, 10));
    part(0, 11, 0, 15, 7, 10, 22, TILE_PLANKS, RGB15(31, 21, 12));
    part(-9, 0, 0, 2, 18, 10, 24, TILE_PLATE, iron);
    part(9, 0, 0, 2, 18, 10, 24, TILE_PLATE, iron);
    part(0, 7, 10, 3, 6, 1, 32, TILE_PLATE, RGB15(31, 24, 6));
}

// A lakók előre elkészített alakjai: egy mozdulatlan, és messzire pár doboz.
#define LIVE  FX(5)
#define STILL FX(13)
typedef struct { GfxList still, far; } Shape;
static Shape shapes[sizeof(npcs) / sizeof(npcs[0])];

static bool outdated(const GfxList *list) { return !list_ready(list) || list->light != gfx_light(); }

static void draw_npc(const Npc *npc, int32_t x, int32_t z, int32_t face_x, int32_t face_z, int frame)
{
    int32_t y = floor_of(npc, x, z);
    int16_t yaw = npc->shape == LOOK_CHEST ? 0 : fx_heading(face_x - x, face_z - z);
    if (npc->shape == LOOK_KOBOLD)
    {
        int number = npc >= npcs && npc < npcs + town_count ? npc - npcs : 7;
        KoboldLook look = look_folk(npc->breed, npc->hair, npc->skin, number + npc->coat);
        Item worn[SLOT_COUNT] = { 0 };
        worn[SLOT_BODY] = (Item){ .base_id = npc->body, .rarity = npc->fame ? RARITY_HEROIC : 0 };
        worn[SLOT_HEAD].base_id = npc->head;
        if (npc->trade == TRADE_SMITH)
            worn[SLOT_WEAPON].base_id = ITEM_HAMMER;
        if (master(npc->trade))
            worn[SLOT_BODY].rarity = RARITY_RARE;
        for (int i = 0; i < SLOT_COUNT; i++)
            if (worn[i].base_id)
                item_set_seed(&worn[i], number * 13 + i);
        // Közelről mozog, távolabb egy mozdulatlan, előre elkészített alak áll helyette.
        int32_t away = fx_length(face_x - x, face_z - z);
        bool known = npc >= npcs && npc < npcs + town_count && list_works();
        if (away < LIVE || (!known && away < STILL))
        {
            kobold_draw(&look, worn, &(KoboldPose){ 0 }, x, y, z, yaw, frame + npc->x * 37);
            return;
        }
        // Egy képben egy részletes készül el. Amíg nincs kész, a messzi alakja áll ott.
        static int made;
        Shape *shape = &shapes[number];
        if (known && away < STILL && outdated(&shape->still) && made != frame)
        {
            made = frame;
            list_begin();
            kobold_draw(&look, worn, &(KoboldPose){ 0 }, gfx_origin[0], gfx_origin[1], gfx_origin[2], 0, npc->x * 37);
            list_end(&shape->still);
        }
        bool fine = known && away < STILL && list_ready(&shape->still);
        if (known && !fine && outdated(&shape->far))
        {
            list_begin();
            kobold_far(&look, worn);
            list_end(&shape->far);
        }
        glPushMatrix();
        gfx_translate(x, y, z);
        glRotateYi(yaw);
        if (known)
            list_draw(fine ? &shape->still : &shape->far);
        else
            kobold_far(&look, worn);
        glPopMatrix(1);
        return;
    }
    glPushMatrix();
    gfx_translate(x, y, z);
    glRotateYi(yaw);
    if (npc->shape == LOOK_GOOSE)
        draw_goose(frame);
    else if (npc->shape == LOOK_GOAT)
        draw_goat();
    else if (npc->shape == LOOK_CHEST)
        draw_chest();
    else
        part(0, 1, 0, 8, 4, 3, 32, TILE_PLATE, RGB15(20, 27, 31));
    glPopMatrix(1);
}

void town_push_out(int32_t *x, int32_t *z)
{
    for (int i = 0; i < town_count; i++)
    {
        if (npcs[i].shape == LOOK_NONE || npcs[i].shape == LOOK_HARMONICA)
            continue;
        int32_t dx = *x - npcs[i].x * FX_ONE - FX_ONE / 2, dz = *z - npcs[i].z * FX_ONE - FX_ONE / 2;
        if (dx > FX(1) || dx < -FX(1) || dz > FX(1) || dz < -FX(1))
            continue;
        int32_t distance = fx_length(dx, dz), limit = FX(0.65);
        if (distance >= limit || !town_here(&npcs[i]))
            continue;
        if (distance == 0)
            dz = distance = 1;
        *x += dx * (limit - distance) / distance;
        *z += dz * (limit - distance) / distance;
    }
}

void town_draw_one(const Npc *npc, int32_t x, int32_t z, int32_t face_x, int32_t face_z, int frame)
{
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(6) | POLY_FOG);
    draw_npc(npc, x, z, face_x, face_z, frame);
}

void town_draw(int32_t x, int32_t z, int frame)
{
    // Mindenki kint van, akit a köd nem takar. A névtáblát a nameplate rajzolja a végén.
    const Npc *talkable = town_near(x >> 12, z >> 12);
    int room = area_at(x >> 12, z >> 12).x;
    for (int i = 0; i < town_count; i++)
    {
        const Npc *next = &npcs[i];
        int32_t nx = next->x * FX_ONE + FX_ONE / 2, nz = next->z * FX_ONE + FX_ONE / 2;
        // A szobák egymás mellett vannak: a szomszédban lévő nem látszik át.
        if (next->shape == LOOK_NONE || fx_beyond(nx - x, nz - z, gfx_sight) || !gfx_visible(nx, nz, FX(2))
            || (indoor(next->z) && area_at(next->x, next->z).x != room) || !town_here(next))
            continue;
        glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(6) | POLY_FOG);
        draw_npc(next, nx, nz, x, z, frame);
        if (!next->name[0])
            continue;
        char role = town_role(next)[0];
        int icon = role == '!' ? ICON_OFFER : role == '?' ? ICON_REWARD : next->trade != TRADE_NONE ? PLATE_MARK + mark_trade(next->trade) : 0;
        int32_t head = next->shape == LOOK_CHEST ? FX(0.8) : next->shape == LOOK_HARMONICA ? FX(0.5) : FX(1.65);
        nameplate_add(next->name, folk_job(next->name), nx, floor_of(next, nx, nz) + head, nz, RGB15(31, 30, 25),
                      next->fame || role == '!' || role == '?' ? RGB15(31, 22, 10) : next->trade != TRADE_NONE ? RGB15(14, 27, 31) : RGB15(22, 24, 22),
                      icon, next == talkable);
    }
}
