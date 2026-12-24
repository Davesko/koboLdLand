// A küldetésnapló: vidékenként rövid küldetésláncok és magányos küldetések, amiket a
// lakók fölötti felkiáltójel jelez. Egyszerre LOG_ROOM lehet nálunk. A játékos gépe
// vezeti, a mentés része, a jutalmat a gazda fizeti (prizes.h). A szövegük:
// content/quests, a párbeszédeik: dialog.h.

#ifndef JOURNAL_H
#define JOURNAL_H
#include <stdbool.h>
#include <stdint.h>

#define LOG_ROOM  16
#define QUEST_MAX 512 // A sorszámok 1-511
#define QUEST_BLOCK 24 // Egy vidék ennyi sorszámot kap, lásd quest_region
#define QUEST_HALLS 409 // Innen a dungeonöké
#define QUEST_GROUPS 433 // Innen a kemény csapatküldetések, soronként GROUP_STEPS
#define GROUP_STEPS 3
#define QUEST_CLASSES 445 // Innen a kasztoké, sorban CLASS_STEPS darab mindegyiké
#define CLASS_STEPS 9

typedef enum
{
    Q_VISIT,  // El kell jutni a helyre
    Q_TRAIL,  // Nyomkövetés: count pont sorban
    Q_KILL,   // count szörny
    Q_DROP,   // count holmi, a mob fajából esik, nem mindig
    Q_SKIN,   // count szörny, aztán az utolsó tetemen egy kisjáték
    Q_PICK,   // count szétszórt holmi a hely körül
    Q_PLAY,   // Érintős kisjáték a helyen
    Q_TALK,   // Csak át kell vinni valamit a másik lakónak
    Q_RUSH,   // Ugyanaz, count tíz másodperc alatt
    Q_ESCORT, // A megbízót el kell kísérni a helyre, félúton rajtaütnek
    Q_DEFEND, // A helyen count támadót kell visszaverni, hullámokban
    Q_SUMMON, // A helyen elő kell hívni egy elit szörnyet
    Q_EVENT,  // Megnyert világesemény. Innentől nincs helye, bárhol megy
    Q_CAST,   // count képesség ellenfél közelében
    Q_COMBO,
    Q_DODGE,  // Kitérés egy ütés elől
    Q_BREAK,  // Félbeszakított nagy ütés
    Q_KINDS,
} QuestKind;

// Érintős kisjáték, a küldetés történetéhez szabva: quest_game.c, story_game.c
enum { TASK_NONE, TASK_SCRUB, TASK_ICE, TASK_BONES, TASK_LOCK, TASK_PEEL, TASK_PAINT, TASK_SNEAK,
       TASK_PUZZLE, TASK_LAMP, TASK_FACE, TASK_DRUM, TASK_TUNE, TASK_PIPES, TASK_BALANCE, TASK_MIX, TASK_CRACK,
       TASK_RUNE, TASK_STARS, TASK_SIGN, TASK_COUNT };

enum { PRIZE_COINS, PRIZE_DRINKS, PRIZE_CHOICE, PRIZE_GIFT }; // Garas, garas és ital, három tárgyból egy, a kaszt saját tárgya
enum { SHAPE_SACK, SHAPE_BOTTLE, SHAPE_ROUND, SHAPE_PAPER, SHAPE_HERB, SHAPE_CRATE }; // A szétszórt holmi alakja

typedef struct
{
    uint16_t id, after;  // after: ezt előbb le kell adni, 0: semmi sem kell
    uint8_t level;       // Ajánlott szint
    uint8_t kind, count, prize;
    uint8_t mob, game, shape;
    uint8_t hall;        // Dungeonküldetés: a csarnok sorszáma + 1
    bool group;          // Társakkal ajánlott
    bool placed;         // A hely már a világ mezőin van, lásd quest_spot
    int16_t x, z;
    const int16_t (*trail)[2];
    const char *giver, *taker;
    const char *title, *story, *goal;
    const char *thing;   // Amit gyűjteni, vinni kell
} Quest;

enum { LOG_FAILED = 1, LOG_BUSY = 2, LOG_DAILY = 4 }; // Lejárt az ideje. Elindult: kíséret, védekezés. Napi, már egyszer megvolt
typedef struct
{
    uint16_t id; // 0: üres hely
    uint8_t count, state;
    uint16_t left; // Q_RUSH: másodperc. Q_PICK: a már felvett holmik bitjei
} LogEntry;

typedef struct
{
    LogEntry log[LOG_ROOM];
    uint32_t done[QUEST_MAX / 32];
} Journal;
_Static_assert(sizeof(Journal) == 160, "A napló mérete a mentés része");

extern Journal journal_mine;

extern const int quest_count;
const Quest *quest_at(int index);     // Sorban mind
const Quest *quest_def(int id);       // NULL: nincs ilyen
int quest_region(int id);             // REGIO_
int quest_class(int id);              // CLASS_, amelyiké, vagy 0
const char *region_title(int region); // A naplóban
enum { REGIO_GREEN, REGIO_HART, REGIO_FROST, REGIO_NIGHT, REGIO_GOLD, REGIO_POCKET, REGIO_ASH, REGIO_DEEP,
       REGIO_AMBER, REGIO_DESERT, REGIO_LAVA, REGIO_SMOKE, REGIO_JUNGLE, REGIO_ABYSS, REGIO_ICE, REGIO_BLACK,
       REGIO_ASHTRAY, REGIO_HALLS, REGIO_GROUP, REGIO_CLASS, REGIOS };
void quest_spot(const Quest *q, int step, int *x, int *z); // Mező. A szörnyeknél a legközelebbi táboruk
void quest_item_spot(const Quest *q, int k, int *x, int *z); // A k. szétszórt holmi helye
#define PICK_SPOTS(q) ((q)->count + 3) // Ennyi van belőle szétszórva

const Quest *journal_at(const Journal *j, int slot); // NULL: üres
int journal_slot(const Journal *j, int id);          // -1: nincs nálunk
int journal_used(const Journal *j);
bool journal_done(const Journal *j, int id);
void journal_be(int class_id);                       // Kié a napló. 0: mindegyik kaszté
void journal_repeat(const uint16_t *ids, int count);  // A mai napi küldetések vidékenként, lásd renown.h
bool journal_daily(const Journal *j, int id);        // Ma újra elvállalható, vagy napiként van nálam
int journal_calling(const Journal *j, int class_id); // A kaszt történetének soron lévő része, vagy 0
bool journal_offered(const Journal *j, int id, int level); // Most elvállalható
int journal_need(const Quest *q);
bool journal_ready(const Journal *j, int slot);
int journal_head(int id, int breed);                 // Ennyivel indul az, akinek a népe ért hozzá
int journal_take(Journal *j, int id, int level);     // Az új helye, vagy -1: nem lehet, vagy tele a napló
void journal_drop(Journal *j, int slot);
const Quest *journal_claim(Journal *j, int slot);    // Leadja. NULL, ha még nincs kész
// Akihez most menni kell vele: leadni, vagy lejárt idő után újrakezdeni.
const char *journal_host(const Journal *j, int slot);
void journal_again(Journal *j, int slot);            // A lejárt küldetés újraindul

// Mi történt. A visszaadott bitek: melyik helyen nőtt a számláló.
int journal_kill(Journal *j, int kind, uint32_t dice);
int journal_visit(Journal *j, int x, int z);         // Mező
int journal_note(Journal *j, int kind);              // Q_EVENT vagy utána következő
int journal_second(Journal *j);                      // Másodpercenként. A bitek: most járt le
bool journal_add(Journal *j, int slot, int n);       // Kíséret, védekezés, gyűjtés
int journal_game(const Journal *j, int slot);        // Ha már csak a kisjáték van hátra: TASK_
bool journal_solve(Journal *j, int slot);
void journal_clean(Journal *j);                      // Sérült vagy régi mentés után is érvényes legyen
#endif
