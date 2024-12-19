#include "utils.h"


static const int CELL_SIZE = 24;


int PosEq(Pos *a, Pos *b) {
    return (a->x == b->x) && (a->y == b->y);
}

Rectangle GetCellRect(Pos pos) {
    return (Rectangle) {
        pos.x * CELL_SIZE + 1,
        pos.y * CELL_SIZE + 1,
        CELL_SIZE - 1,
        CELL_SIZE - 1
    };
}
