#include "utils.h"


typedef struct {
    int len;
    int capacity;
    Pos *pos;
    Dir dir;
} Snake;


void MoveSnake(Snake *snake);
void DrawSnake(Snake *snake);
void MakeSnakeLonger(Snake *snake);

Pos generate_apple(int wid, int heig);
