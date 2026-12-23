// Mennyire van tele a képkocka. Ha a munka nem fér bele egy hatvanad
// másodpercbe, a játék fele sebességgel megy, ezért előtte inkább a távoli
// részletekből és a háttérmunkából enged el.

#ifndef LOAD_H
#define LOAD_H

#include <stdbool.h>

void load_begin(void); // Rögtön a képváltás után
void load_mark(void);  // Közben is kell, képkockányi időnként legalább egyszer
void load_end(void);   // Amikor kész a kép
int load_line(void);           // A mostani képsor, a háttérmunka méréséhez
int load_since(int line);      // Azóta eltelt képsorok
bool load_late(void);          // Igaz, ha ez a kép már kicsúszott a hatvanad másodpercből
bool load_room(int lines);     // Kicsúszott, de ennyi munka még befér a következő képváltásig
int load_spent(void);          // A legutóbbi kép képsorokban
int load_ease(void);   // 0: bőven van idő, 31: spórolni kell

#endif
