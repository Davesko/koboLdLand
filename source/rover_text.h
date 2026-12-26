// Amit a kalandorok mondanak. A szövegük a DSi többletmemóriájában van (rover_text.twl.c).

#ifndef ROVER_TEXT_H
#define ROVER_TEXT_H

typedef struct { const char *line[2]; } RoverSaid;

typedef enum { TONE_NEW, TONE_FRIEND, TONE_FOE, TONES } RoverTone;

#define ROVER_NEWS 10
// Csak DSi módban szabad hívni.
const RoverSaid *rover_greets(int who, RoverTone tone);
const RoverSaid *rover_recalls(int deed, int n); // Amit az utolsó közös emlékről mond. n: változat. NULL, ha semmit
const char *rover_busy(int act, int n);          // Félmondat a feje fölé
const RoverSaid *rover_news(int n);              // Az első sorban a %s egy másik kalandor neve

#endif
