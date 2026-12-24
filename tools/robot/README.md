# Robotjátékosok

A saját gépen fordulnak, és az igazi gombokkal játszanak: a teljes játék fut, csak a
rajz, a hang és a wifi helyén van pótlék. Összeomlást, túlcsordulást, elveszett holmit
és kilógó vagy levágott feliratot keresnek. A módjaik a `robot.c` elején vannak leírva.

- A `build/preview` fejléceit a `tools/preview/preview.py` készíti el, ezért előbb az fusson.
- Minden `source/*.c` kell, kivéve: main, explore, disk, vblank, sfx, music, voice.
  Mellé a `tools/preview/gl.c`, a `robot.c` és a `radio.c`.
- Kapcsolók: `-std=gnu11 -w -g -O1 -fsanitize=address,undefined -Itools/robot
  -Ibuild/preview -Itests/stub -Isource -Icontent`.
- A feliratokat a robot figyeli, ezért a `ui.c`-hez kell a `-Dui_text=ui_text_real
  -Dui_text_center=ui_text_center_real -Dui_background=ui_background_real
  -Dui_fill=ui_fill_real`, a `menu_style.c`-hez a `-Dcard=card_real -Dwood=wood_real`.

Amit nem mérnek: a nehézséget (nem halnak meg igazán, és az utakat átugorják), és a
sebességet az igazi konzolon.
