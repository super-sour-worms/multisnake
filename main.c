#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

const int CELL_SIZE = 24;
const int WORLD_WIDTH = 48;
const int WORLD_HEIGHT = 32;

typedef enum {
    right,
    down,
    left,
    up,
} Dir;

typedef struct {
    char x;
    char y;
} Pos;

typedef struct {
    int len;
    int capacity;
    Pos *pos;
    Dir dir;
} Snake;

Rectangle GetCellRect(Pos pos) {
    return (Rectangle) {
        pos.x * CELL_SIZE + 1,
        pos.y * CELL_SIZE + 1,
        CELL_SIZE - 1,
        CELL_SIZE - 1
    };
}

int PosEq(Pos *a, Pos *b) {
    return (a->x == b->x) && (a->y == b->y);
}

Pos generate_apple() {
    Pos apple = {rand() % WORLD_WIDTH, rand() % WORLD_HEIGHT};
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

int main(void) {
    const int screenWidth = CELL_SIZE * WORLD_WIDTH;
    const int screenHeight = CELL_SIZE * WORLD_HEIGHT;
    InitWindow(screenWidth, screenHeight, "Snake");
    SetTargetFPS(6);
    srand(time(NULL));

    Snake snake = {3, 4, malloc(4 * sizeof(Pos)), right};
    static const Pos default_pos[3] = {{2, 0}, {1, 0}, {0, 0}};
    memcpy(snake.pos, default_pos, sizeof(default_pos));
    Pos apple = generate_apple();

    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_RIGHT))
            snake.dir = right;
        if (IsKeyPressed(KEY_DOWN))
            snake.dir = down;
        if (IsKeyPressed(KEY_LEFT))
            snake.dir = left;
        if (IsKeyPressed(KEY_UP))
            snake.dir = up;
        MoveSnake(&snake);
        if (PosEq(&snake.pos[0], &apple)) {
            MakeSnakeLonger(&snake);
            apple = generate_apple();
        }

        BeginDrawing();
            ClearBackground(RAYWHITE);
            DrawSnake(&snake);
            DrawRectangleRounded(GetCellRect(apple), 0.3, 6, RED);
        EndDrawing();
    }

    free(snake.pos);
    CloseWindow();
    return 0;
}
