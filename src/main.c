static const double TARGET_UPDATE_FREQ = 6;
static const double TARGET_UPDATE_TIME = 1 / TARGET_UPDATE_FREQ;
static const int WORLD_WIDTH = 24;
static const int WORLD_HEIGHT = 24;
static const int SCREEN_WIDTH = 1080;
static const int SCREEN_HEIGHT = 720;


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <raylib.h>

#define RAYGUI_IMPLEMENTATION
#include "raygui.h"


#define MIN(a, b) (a < b ? a : b)
#define MAX(a, b) (a > b ? a : b)


// Gui
Rectangle gui_center_rect(Rectangle rect) {
    return (Rectangle){
        rect.x - (rect.width / 2),
        rect.y - (rect.height / 2),
        rect.width,
        rect.height,
    };
}


// Color
Color color_linterp(Color a, Color b, float perc) {
    float inv_perc = 1 - perc;
    return (Color){
        a.r * perc + b.r * inv_perc,
        a.g * perc + b.g * inv_perc,
        a.b * perc + b.b * inv_perc,
        a.a * perc + b.a * inv_perc,
    };
}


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

int vec2i_get_cell_size(const Vec2i *world_size) {
    int max_world_dim = MAX(world_size->x, world_size->y);
    int min_screen_dim = MIN(GetScreenWidth(), GetScreenHeight());
    return min_screen_dim / max_world_dim;
}

Rectangle vec2i_get_drawable_rect(const Vec2i *world_size) {
    int cell_size = vec2i_get_cell_size(world_size);
    int offset_x = (GetScreenWidth() - (cell_size * world_size->x));
    int offset_y = (GetScreenHeight() - (cell_size * world_size->y));
    return (Rectangle){
        offset_x / 2,
        offset_y / 2,
        GetScreenWidth() - offset_x,
        GetScreenHeight() - offset_y,
    };
}

Rectangle vec2i_get_rect(Vec2i *pos, const Vec2i *world_size) {
    int cell_size = vec2i_get_cell_size(world_size);
    Rectangle drawable = vec2i_get_drawable_rect(world_size);
    return (Rectangle){
        pos->x * cell_size + drawable.x,
        pos->y * cell_size + drawable.y,
        cell_size,
        cell_size,
    };
}

static const Vec2i WORLD_SIZE = {WORLD_WIDTH, WORLD_HEIGHT};


// Game state
typedef enum {
    main_menu, maingame, gameover
} GameState;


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

int snake_update_dir(Snake *snake) {
    if (snake->dir != left && IsKeyPressed(KEY_RIGHT)) {
        snake->dir = right;
        return 1;
    }
    if (snake->dir != up && IsKeyPressed(KEY_DOWN)) {
        snake->dir = down;
        return 1;
    }
    if (snake->dir != right && IsKeyPressed(KEY_LEFT)) {
        snake->dir = left;
        return 1;
    }
    if (snake->dir != down && IsKeyPressed(KEY_UP)) {
        snake->dir = up;
        return 1;
    }
    return 0;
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

int snake_is_eating_itself(Snake *snake) {
    for (int i = 1; i < snake->len; i++)
        if (vec2i_eq(&snake->pos[0], &snake->pos[i]))
            return true;
    return false;
}

int snake_is_eating_wall(Snake *snake) {
    Vec2i head = snake->pos[0];
    return head.x < 0 || head.x >= WORLD_WIDTH || head.y < 0 || head.y >= WORLD_HEIGHT;
}


// Snake Game
typedef struct {
    Snake snake;
    Vec2i apple;
} SnakeGame;

SnakeGame snakegame_new() {
    return (SnakeGame){
        snake_new(),
        (Vec2i){0, 0},
    };
}

void snakegame_draw(SnakeGame *game) {
    BeginDrawing();
        ClearBackground(DARKGRAY);
        DrawRectangleRec(vec2i_get_drawable_rect(&WORLD_SIZE), LIGHTGRAY);
        for (int x = 0; x < WORLD_WIDTH; x++)
            for (int y = 0; y < WORLD_HEIGHT; y++) {
                Vec2i pos = {x, y};
                Rectangle rect = vec2i_get_rect(&pos, &WORLD_SIZE);
                DrawRectangleRec((Rectangle){rect.x, rect.y, rect.width - 1, rect.height - 1}, RAYWHITE);
            }
        for (int i = 0; i < game->snake.len; i++) {
            float perc = (float)i / (game->snake.len - 1);
            Color seg_color = color_linterp((Color){0, 56, 168, 255}, (Color){214, 2, 112, 255}, perc);
            DrawRectangleRec(vec2i_get_rect(&game->snake.pos[i], &WORLD_SIZE), seg_color);
        }
        DrawRectangleRec(vec2i_get_rect(&game->apple, &WORLD_SIZE), RED);
    EndDrawing();
}

void snakegame_move_apple(SnakeGame *game) {
    game->apple = (Vec2i){
        rand() % WORLD_WIDTH,
        rand() % WORLD_HEIGHT,
    };
}


int main(void) {
    GameState state = main_menu;
    int rotations_allowed = 0;
    double prev_upd_time = GetTime();
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Snake");
    srand(time(NULL));

    SnakeGame game = snakegame_new();
    static const Vec2i default_pos[3] = {{2, 0}, {1, 0}, {0, 0}};
    memcpy(game.snake.pos, default_pos, sizeof(default_pos));
    snakegame_move_apple(&game);

    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_F11)) {
            ToggleBorderlessWindowed();
            snakegame_draw(&game);
        }
        int half_width = GetScreenWidth() / 2;
        int half_height = GetScreenHeight() / 2;
        switch (state) {
            case main_menu:
                BeginDrawing();
                    ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));
                    DrawText("snake", half_width - 60, 120, 50, RED);
                    DrawText("school project written in c, using raylib+raygui", half_width - 160, 180, 20, GRAY);
                    if (
                        GuiButton(gui_center_rect((Rectangle){half_width, half_height - 30, 120, 30}), "#131#start")
                        || IsKeyPressed(KEY_ENTER)
                    ) {
                        state = maingame;
                    }
                    if (GuiButton(gui_center_rect((Rectangle){half_width, half_height + 30, 120, 30}), "#159#exit")) {
                        CloseWindow();
                    }
                    GuiLabel(gui_center_rect((Rectangle){half_width, GetScreenHeight() - 60, 120, 30}), "lspvpsko game");
                EndDrawing();
                break;
            case maingame:
                if (rotations_allowed)
                    if (snake_update_dir(&game.snake))
                        rotations_allowed = false;
                if (GetTime() - prev_upd_time >= TARGET_UPDATE_TIME) {
                    snake_move(&game.snake);
                    if (vec2i_eq(&game.snake.pos[0], &game.apple)) {
                        snakegame_move_apple(&game);
                        snake_make_longer(&game.snake);
                    }
                    snakegame_draw(&game);
                    if (snake_is_eating_itself(&game.snake) || snake_is_eating_wall(&game.snake)) {
                        state = gameover;
                        game.snake.dir = right;
                        game.snake.len = 3;
                        memcpy(game.snake.pos, default_pos, sizeof(default_pos));
                        snakegame_move_apple(&game);
                    }
                    rotations_allowed = 1;
                    prev_upd_time = GetTime();
                } else {
                    PollInputEvents();
                }
                break;
            case gameover:
                BeginDrawing();
                    ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));
                    if (
                        GuiButton(gui_center_rect((Rectangle){half_width, half_height - 30, 120, 30}), "#211#restart")
                        || IsKeyPressed(KEY_ENTER)
                    ) {
                        state = maingame;
                    }
                    if (
                        GuiButton(gui_center_rect((Rectangle){half_width, half_height + 30, 120, 30}), "#100#mainmenu")
                    )
                        state = main_menu;
                EndDrawing();
                break;
        }
    }

    snake_destroy(&game.snake);
    CloseWindow();
    return 0;
}
