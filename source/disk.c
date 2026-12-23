#include "disk.h"

#include <fat.h>
#include <stdio.h>

#include "save.h"

bool disk_open(void)
{
    if (!fatInitDefault())
        return save_open(NULL);
    // DSi-n "sd:/", kártyáról indítva "fat:/"
    char folder[48];
    snprintf(folder, sizeof(folder), "%skoboldland", fatGetDefaultDrive());
    return save_open(folder);
}
