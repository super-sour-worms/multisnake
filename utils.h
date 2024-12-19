#ifndef UTILS_H_
#define UTILS_H_


#ifndef RAYLIB_H_
#define RAYLIB_H_
#include <raylib.h>
#endif


typedef struct {
    char x;
    char y;
} Pos;

typedef enum {
    right,
    down,
    left,
    up,
} Dir;


int PosEq(Pos *a, Pos *b);
Rectangle GetCellRect(Pos pos);


#endif
