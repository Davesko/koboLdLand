#ifndef BREATH_H
#define BREATH_H

struct NetParty;

// Fellélegzés: harcon kívül magától visszajön a kobold élete. A gazda számolja.
#define BREATH_WAIT 240 // Ennyi nyugodt képkocka után kezdődik
#define BREATH_PCT  4   // Másodpercenként az élete ennyi százaléka

void breath_tick(struct NetParty *party);

#endif
