static const int WORLD_WIDTH = 48;
static const int WORLD_HEIGHT = 32;


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <raylib.h>

#include "utils.h"
#include "snake.h"


int main(void) {
    static const int screenWidth = CELL_SIZE * WORLD_WIDTH;
    static const int screenHeight = CELL_SIZE * WORLD_HEIGHT;
    InitWindow(screenWidth, screenHeight, "Snake");
    SetTargetFPS(60);
    srand(time(NULL));

    Snake snake = {3, 4, malloc(4 * sizeof(Pos)), right};
    static const Pos default_pos[3] = {{2, 0}, {1, 0}, {0, 0}};
    memcpy(snake.pos, default_pos, sizeof(default_pos));
    Pos apple = generate_apple(WORLD_WIDTH, WORLD_HEIGHT);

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
            apple = generate_apple(WORLD_WIDTH, WORLD_HEIGHT);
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
