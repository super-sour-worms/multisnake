#include "snake.h"

#include <string.h>
#include <stdlib.h>


Pos generate_apple(int wid, int heig) {
    Pos apple = {rand() % wid, rand() % heig};
    return apple;
}


void MoveSnake(Snake *snake) {
    for (int i = snake->len - 1; i > 0; i--)
        snake->pos[i] = snake->pos[i - 1];
    switch (snake->dir) {
    case right:
        snake->pos[0].x += 1;
        break;
    case down:
        snake->pos[0].y += 1;
        break;
    case left:
        snake->pos[0].x -= 1;
        break;
    case up:
        snake->pos[0].y -= 1;
        break;
    }
}

void DrawSnake(Snake *snake) {
    for (int i = 0; i < snake->len; i++) {
        DrawRectangleRounded(GetCellRect(snake->pos[i]), 0.3, 6, GREEN);
    }
}

void MakeSnakeLonger(Snake *snake) {
    snake->pos[snake->len] = snake->pos[snake->len - 1];
    snake->len += 1;
    if (snake->len >= snake->capacity) {
        int new_capacity = snake->capacity + 64;
        void *new_pos = malloc(new_capacity * sizeof(Pos));
        memcpy(new_pos, snake->pos, snake->capacity * sizeof(Pos));
        free(snake->pos);
        snake->pos = new_pos;
        snake->capacity = new_capacity;
    }
}
