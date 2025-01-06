static const int SCREEN_WIDTH = 1080;
static const int SCREEN_HEIGHT = 720;


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <raylib.h>


#define MIN(a, b) (a < b ? a : b)
#define MAX(a, b) (a > b ? a : b)


// Dir
typedef enum {
    right, up, left, down
} Dir;


// Vec2 int
typedef struct {
    int x, y;
} Vec2i;

int vec2i_eq(Vec2i *a, Vec2i *b) {
    return (a->x == b->x) && (a->y == b->y);
}

Rectangle vec2i_get_rect(Vec2i *pos, Vec2i *world_size) {
    int max_world_dim = MAX(world_size->x, world_size->y);
    int min_screen_dim = MIN(GetScreenWidth(), GetScreenHeight());
    int cell_size = min_screen_dim / max_world_dim;
    return (Rectangle){
        pos->x * cell_size + 1,
        pos->y * cell_size + 1,
        cell_size - 1,
        cell_size - 1
    };
}


// Snake
typedef struct {
    int len, capacity;
    Vec2i *pos;
    Dir dir;
} Snake;

Snake snake_new() {
    return (Snake){
        3,
        4,
        (Vec2i*) malloc(4 * sizeof(Vec2i)),
        right,
    };
}

void snake_destroy(Snake *snake) {
    free(snake->pos);
}

void snake_update_dir(Snake *snake) {
    if (IsKeyPressed(KEY_RIGHT))
        snake->dir = right;
    if (IsKeyPressed(KEY_DOWN))
        snake->dir = down;
    if (IsKeyPressed(KEY_LEFT))
        snake->dir = left;
    if (IsKeyPressed(KEY_UP))
        snake->dir = up;
}

void snake_move(Snake *snake) {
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

void snake_make_longer(Snake *snake) {
    snake->pos[snake->len] = snake->pos[snake->len - 1];
    snake->len += 1;
    if (snake->len >= snake->capacity) {
        int new_capacity = snake->capacity + 64;
        void *new_pos = malloc(new_capacity * sizeof(Vec2i));
        memcpy(new_pos, snake->pos, snake->capacity * sizeof(Vec2i));
        free(snake->pos);
        snake->pos = (Vec2i*)new_pos;
        snake->capacity = new_capacity;
    }
}


// Snake Game
typedef struct {
    Snake snake;
    Vec2i world_size;
    Vec2i apple;
} SnakeGame;

SnakeGame snakegame_new() {
    return (SnakeGame){
        snake_new(),
        (Vec2i){36, 24},
        (Vec2i){0, 0},
    };
}

void snakegame_draw(SnakeGame *game) {
    for (int i = 0; i < game->snake.len; i++) {
        DrawRectangleRounded(vec2i_get_rect(&game->snake.pos[i], &game->world_size), 0.3, 6, GREEN);
    }
}

void snakegame_move_apple(SnakeGame *game) {
    game->apple = (Vec2i){
        rand() % game->world_size.x,
        rand() % game->world_size.y,
    };
}

int main(void) {
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Snake");
    SetTargetFPS(10);
    srand(time(NULL));

    SnakeGame game = snakegame_new();
    static const Vec2i default_pos[3] = {{2, 0}, {1, 0}, {0, 0}};
    memcpy(game.snake.pos, default_pos, sizeof(default_pos));
    snakegame_move_apple(&game);

    while (!WindowShouldClose()) {
        snake_update_dir(&game.snake);
        snake_move(&game.snake);
        if (vec2i_eq(&game.snake.pos[0], &game.apple)) {
            snakegame_move_apple(&game);
            snake_make_longer(&game.snake);
        }

        BeginDrawing();
            ClearBackground(RAYWHITE);
            snakegame_draw(&game);
            DrawRectangleRounded(vec2i_get_rect(&game.apple, &game.world_size), 0.3, 6, RED);
        EndDrawing();
    }

    snake_destroy(&game.snake);
    CloseWindow();
    return 0;
}
