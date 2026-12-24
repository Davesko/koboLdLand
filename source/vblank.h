// A képváltás szünetében végzett munka, megszakításból. A cothread_yield_irq egy késő kép
// után azonnal visszatér, akár a képernyő közepén. Ha ott íródna a textúra, a 3D chip addig
// nem érné el a memóriáját, és szemét villanna; a kerek térkép pedig kép közben ugrana.

#ifndef VBLANK_H
#define VBLANK_H

void vblank_init(void);
// Az alsó térkép új állása a hold és a release közt készül: félkészen nem kerül ki.
void vblank_hold(void);
void vblank_release(void);

#endif
