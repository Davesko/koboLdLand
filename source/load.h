// Mennyire van tele a képkocka. Ha a munka nem fér bele egy hatvanad
// másodpercbe, a játék fele sebességgel megy, ezért előtte inkább a távoli
// részletekből és a háttérmunkából enged el.

#ifndef LOAD_H
#define LOAD_H

void load_begin(void); // Rögtön a képváltás után
void load_mark(void);  // Közben is kell, képkockányi időnként legalább egyszer
void load_end(void);   // Amikor kész a kép
int load_ease(void);   // 0: bőven van idő, 31: spórolni kell

#endif
