static const double TARGET_FPS = 60;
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
#include "../include/raygui.h"


#define MIN(a, b) (a < b ? a : b)
#define MAX(a, b) (a > b ? a : b)


// Gui
Rectangle gui_center_rect(Rectangle rect) {
    return (Rectangle) {
        rect.x - (rect.width / 2),
        rect.y - (rect.height / 2),
        rect.width,
        rect.height,
    };
}

void gui_draw_centred_text(char *text, int x, int y, int size, Color color) {
    Font font = GuiGetFont();
    Vector2 text_size = MeasureTextEx(font, text, size, (float)size / 10);
    x -= text_size.x / 2;
    y -= text_size.y / 2;
    DrawTextEx(font, text, (Vector2){x, y}, size, (float)size / 10, color);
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
enum Dir {
    dir_right,
    dir_up,
    dir_left,
    dir_down
};


// Vec2 int
typedef struct { int x, y; } Vec2i;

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
        (int)(offset_x / 2),
        (int)(offset_y / 2),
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


// Snake
struct Snake {
    int len, capacity;
    Vec2i *pos;
    enum Dir dir, prev_dir;
};

struct Snake snake_new() {
    return (struct Snake) {
        .len = 0,
        .capacity = 4,
        .pos = malloc(4 * sizeof(Vec2i)),
    };
}

void snake_init(struct Snake *self) {
    self->prev_dir = self->dir = dir_up;
    self->len = 3;
    int half_world_width = WORLD_WIDTH / 2, half_world_height = WORLD_HEIGHT / 2;
    Vec2i default_pos[3] = {
        {half_world_width, half_world_height - 1},
        {half_world_width, half_world_height},
         {half_world_width, half_world_height + 1}
     };
    memcpy(self->pos, default_pos, sizeof(default_pos));
}

void snake_destroy(struct Snake *self) {
    free(self->pos);
}

void snake_update_dir(struct Snake *self) {
    int key;
    while ((key = GetKeyPressed()) != 0) {
        switch (key) {
            case KEY_RIGHT:
                if (self->prev_dir != dir_left) {
                    self->dir = dir_right;
                }
                break;
            case KEY_DOWN:
                if (self->prev_dir != dir_up) {
                    self->dir = dir_down;
                }
                break;
            case KEY_LEFT:
                if (self->prev_dir != dir_right) {
                    self->dir = dir_left;
                }
                break;
            case KEY_UP:
                if (self->prev_dir != dir_down) {
                    self->dir = dir_up;
                }
                break;
        }
    }
}

void snake_move(struct Snake *self) {
    for (int i = self->len - 1; i > 0; i--) {
        self->pos[i] = self->pos[i - 1];
    }
    switch (self->dir) {
        case dir_right:
            self->pos[0].x += 1;
            break;
        case dir_down:
            self->pos[0].y += 1;
            break;
        case dir_left:
            self->pos[0].x -= 1;
            break;
        case dir_up:
            self->pos[0].y -= 1;
            break;
    }
}

void snake_make_longer(struct Snake *self) {
    self->pos[self->len] = self->pos[self->len - 1];
    self->len += 1;
    if (self->len >= self->capacity) {
        int new_capacity = self->capacity + 64;
        self->pos = realloc(self->pos, new_capacity);
        self->capacity = new_capacity;
    }
}

int snake_is_eating_itself(struct Snake *self) {
    for (int i = 1; i < self->len; i++)
        if (vec2i_eq(&self->pos[0], &self->pos[i]))
            return true;
    return false;
}

int snake_is_eating_wall(struct Snake *self) {
    Vec2i head = self->pos[0];
    return head.x < 0 || head.x >= WORLD_WIDTH || head.y < 0 || head.y >= WORLD_HEIGHT;
}


// Apple [def]
struct Apple {
    Vec2i pos;
    Color color;
};


// Snake Game [def]
struct SnakeGame {
    struct Snake snake;
    int apple_num;
    struct Apple apples[16];
};


// Apple [impl]
void apple_init(struct Apple *self, struct SnakeGame *game) {
    switch (rand() % 4) {
        case 0:
            self->color = RED;
            break;
        case 1:
            self->color = GREEN;
            break;
        case 2:
            self->color = DARKBLUE;
            break;
        case 3:
            self->color = VIOLET;
            break;
    }

    int is_colliding = 1;
    do {
        self->pos = (Vec2i) { rand() % WORLD_WIDTH, rand() % WORLD_HEIGHT };
        is_colliding = 0;
        for (int i = 0; i < game->snake.len; i++) {
            if (vec2i_eq(&game->snake.pos[i], &self->pos)) {
                is_colliding = 1;
                break;
            }
        }
    } while (is_colliding);
}


// Snake Game [impl]
struct SnakeGame snakegame_new() {
    return (struct SnakeGame){snake_new(), 0};
}

void snakegame_init(struct SnakeGame *self, int apple_num) {
    snake_init(&self->snake);
    self->apple_num = apple_num;
    for (int i = 0; i < apple_num; i++) {
        apple_init(&self->apples[i], self);
    }
}

void snakegame_destroy(struct SnakeGame *self) {
    snake_destroy(&self->snake);
}

int snakegame_update(struct SnakeGame *self) {
    snake_move(&self->snake);
    for (int i = 0; i < self->apple_num; i++) {
        if (vec2i_eq(&self->snake.pos[0], &self->apples[i].pos)) {
            apple_init(&self->apples[i], self);
            snake_make_longer(&self->snake);
        }
    }
    if (snake_is_eating_itself(&self->snake) || snake_is_eating_wall(&self->snake)) {
        return 1;
    }
    self->snake.prev_dir = self->snake.dir;
    return 0;
}

void snakegame_draw(struct SnakeGame *self) {
    BeginDrawing();
        ClearBackground(DARKGRAY);
        DrawRectangleRec(vec2i_get_drawable_rect(&WORLD_SIZE), LIGHTGRAY);
        for (int x = 0; x < WORLD_WIDTH; x++)
            for (int y = 0; y < WORLD_HEIGHT; y++) {
                Vec2i pos = {x, y};
                Rectangle rect = vec2i_get_rect(&pos, &WORLD_SIZE);
                DrawRectangleRec((Rectangle){rect.x, rect.y, rect.width - 1, rect.height - 1}, RAYWHITE);
            }
        for (int i = 0; i < self->snake.len; i++) {
            float perc = (float)i / (self->snake.len - 1);
            Color seg_color = color_linterp((Color){0, 56, 168, 255}, (Color){214, 2, 112, 255}, perc);
            DrawRectangleRec(vec2i_get_rect(&self->snake.pos[i], &WORLD_SIZE), seg_color);
        }
        for (int i = 0; i < self->apple_num; i++) {
            DrawRectangleRec(vec2i_get_rect(&self->apples[i].pos, &WORLD_SIZE), self->apples[i].color);
        }
    EndDrawing();
}


// App state
enum AppState {
    appstate_main_menu,
    appstate_game,
    appstate_gameover,
    appstate_exit,
};


// App
struct App {
    enum AppState state;
    struct SnakeGame game;
} ;

struct App app_new() {
    return (struct App) {
        .state = appstate_main_menu,
        .game  = snakegame_new()
    };
}

void app_destroy(struct App *self) {
    snakegame_destroy(&self->game);
}

void app_mainmenu(struct App *self) {
    int half_width = GetScreenWidth() / 2;
    int half_height = GetScreenHeight() / 2;
    BeginDrawing();
        ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));
        gui_draw_centred_text("SNAKE", half_width, (half_height - 45) / 3, 50, RED);
        gui_draw_centred_text("school project written in c, using raylib+raygui",
                              half_width, (half_height - 45) * 2 / 3, 20, GRAY);
        if (
            GuiButton(gui_center_rect((Rectangle){half_width, half_height - 30, 120, 30}), "#131#start")
            || IsKeyPressed(KEY_ENTER)
        ) {
            snakegame_init(&self->game, 3);
            self->state = appstate_game;
        }
        if (GuiButton(gui_center_rect((Rectangle){half_width, half_height + 30, 120, 30}), "#159#exit")) {
            self->state = appstate_exit;
        }
        gui_draw_centred_text("lspvpsko game", half_width, GetScreenHeight() - 60, 10, LIGHTGRAY);
    EndDrawing();
}

void app_gameover(struct App *self) {
    int half_width = GetScreenWidth() / 2;
    int half_height = GetScreenHeight() / 2;
    BeginDrawing();
        ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));
        if (GuiButton(gui_center_rect((Rectangle){half_width, half_height - 30, 120, 30}), "#211#restart")
            || IsKeyPressed(KEY_ENTER)) {
            snakegame_init(&self->game, 3);
            self->state = appstate_game;
        }
        if (GuiButton(gui_center_rect((Rectangle){half_width, half_height + 30, 120, 30}), "#100#mainmenu"))
            self->state = appstate_main_menu;
    EndDrawing();
}
