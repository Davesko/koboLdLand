// Lovaglás és repülés a saját gépen: a hátas mozgása, felszállás, leszállás.

#ifndef RIDE_H
#define RIDE_H

#include "hero.h"

// Üzenet, ha most nem lehet felülni, különben NULL, és már a nyeregben van.
const char *ride_mount(Hero *hero, int mount);
void ride_leave(Hero *hero);
// A hero_update helyett fut, amíg a hátason ül.
void ride_update(Hero *hero, const Input *input, const Camera *camera);

#endif
