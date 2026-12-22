#ifndef REGIONS_H
#define REGIONS_H
#include <stdbool.h>
#include <stdint.h>
enum { OUTDOOR_DEPTH=96, REGION_WIDTH=288, ROOM_Z=148 };
typedef struct {
    int x,z,tx,tz;
    const char *label;
} Passage;
extern const Passage gates[];
extern const int gate_count;
const Passage *near_gate(int x,int z);
int room_center(int x);
const char *waypoint(int x,int z,int *tx,int *tz);
int room_gate(int x);
int dungeon(int area);
int habitat(int x,int z);
int resident(int area,int slot);
bool sanctuary(int area);
#endif
