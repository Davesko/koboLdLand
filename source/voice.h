// A lakók hangja. Nincs hozzá hangfájl: a kimondott szöveg betűiből számolja ki a
// mormogást, mindenkinek a saját torkával (folk.h). Csak a helyi játékos hallja.

#ifndef VOICE_H
#define VOICE_H

void voice_say(const char *who, const char *text); // Az előzőt félbeszakítja
void voice_hush(void);
void voice_update(void); // Képkockánként: a következő rész kiszámolása

#endif
