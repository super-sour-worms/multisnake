static const double TARGET_UPDATE_FREQ = 4;
static const double TARGET_UPDATE_TIME = 1 / TARGET_UPDATE_FREQ;


#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>


#define MIN(a, b) (a < b ? a : b)
#define MAX(a, b) (a > b ? a : b)


// Dir
enum Dir {
    D_RIGHT,
    D_UP,
    D_LEFT,
    D_DOWN
};


// Vec2 int 16bit
typedef struct { int16_t x, y; } Vec2i16;

int vec2i16_eq(Vec2i16 *a, Vec2i16 *b) {
    return (a->x == b->x) && (a->y == b->y);
}


// Snake
struct Snake {
    size_t len, capacity;
    uint16_t died_at;
    Vec2i16 *pos;
    enum Dir dir, prev_dir;
};

struct Snake snake_new() {
    return (struct Snake) {
        .len = 0,
        .capacity = 64,
        .died_at = 0,
        .pos = malloc(64 * sizeof(Vec2i16)),
    };
}

void snake_destroy(struct Snake *self) {
    free(self->pos);
}

void snake_stretch(struct Snake *self) {
    for (size_t i = 1; i < self->len; i++) {
        self->pos[i] = self->pos[i - 1];
        switch (self->dir) {
            case D_RIGHT:
                self->pos[i].x -= 1;
                break;
            case D_UP:
                self->pos[i].y += 1;
                break;
            case D_LEFT:
                self->pos[i].x += 1;
                break;
            case D_DOWN:
                self->pos[i].y -= 1;
                break;
        }
    }
}

int snake_update_dir(struct Snake *self, enum Dir dir) {
    switch (dir) {
        case D_RIGHT:
            if (self->prev_dir != D_LEFT && self->dir != D_RIGHT) {
                self->dir = D_RIGHT;
                return 1;
            }
            break;
        case D_DOWN:
            if (self->prev_dir != D_UP && self->dir != D_DOWN) {
                self->dir = D_DOWN;
                return 1;
            }
            break;
        case D_LEFT:
            if (self->prev_dir != D_RIGHT && self->dir != D_LEFT) {
                self->dir = D_LEFT;
                return 1;
            }
            break;
        case D_UP:
            if (self->prev_dir != D_DOWN && self->dir != D_UP) {
                self->dir = D_UP;
                return 1;
            }
            break;
    }
    return 0;
}

void snake_move(struct Snake *self) {
    for (size_t i = self->len - 1; i > 0; i--) {
        self->pos[i] = self->pos[i - 1];
    }
    switch (self->dir) {
        case D_RIGHT:
            self->pos[0].x += 1;
            break;
        case D_UP:
            self->pos[0].y -= 1;
            break;
        case D_LEFT:
            self->pos[0].x -= 1;
            break;
        case D_DOWN:
            self->pos[0].y += 1;
            break;
    }
}

void snake_make_longer(struct Snake *self) {
    self->pos[self->len] = self->pos[self->len - 1];
    self->len += 1;
    if (self->len >= self->capacity) {
        size_t new_capacity = self->capacity + 64;
        self->pos = realloc(self->pos, new_capacity * sizeof(Vec2i16));
        self->capacity = new_capacity;
    }
}

bool snake_is_eating_snake(size_t id, const struct Snake *snakes, size_t snakes_num) {
    for (size_t i = 0; i < snakes_num; i++) {
        if (i == id) {
            for (size_t j = 1; j < snakes[i].len; j++) {
                if (vec2i16_eq(&snakes[id].pos[0], &snakes[i].pos[j])) {
                    return true;
                }
            }
        } else {
            for (size_t j = 0; j < snakes[i].len; j++) {
                if (vec2i16_eq(&snakes[id].pos[0], &snakes[i].pos[j])) {
                    return true;
                }
            }
        }
    }
    return false;
}

int snake_is_eating_wall(const struct Snake *self, Vec2i16 world_size) {
    Vec2i16 head = self->pos[0];
    return head.x < 0 || head.x >= world_size.x || head.y < 0 || head.y >= world_size.y;
}


// Apple [def]
struct Apple {
    Vec2i16 pos;
    uint8_t color;
};


// Snake Game [def]
struct SnakeGame {
    size_t snake_num, apple_num;
    struct Snake *snakes;
    struct Apple apples[16];
    Vec2i16 world_size;
    uint16_t tick;
};


// Apple [impl]
void apple_init(struct Apple *self, const struct SnakeGame *game) {
    self->color = 1 + rand() % 4;

    next:
    self->pos = (Vec2i16) { rand() % game->world_size.x, rand() % game->world_size.y };
    for (size_t i = 0; i < game->snake_num; i++) {
        for (size_t j = 0; j < game->snakes[i].len; j++) {
            if (vec2i16_eq(&game->snakes[i].pos[j], &self->pos)) {
                goto next;
            }
        }
    }
}

// Snake Game [impl]
struct SnakeGame snakegame_init(size_t snake_num, size_t apple_num) {
    struct SnakeGame game = {
        .snake_num = snake_num,
        .apple_num = apple_num,
        .snakes = malloc(snake_num * sizeof(struct Snake)),
        .world_size = (Vec2i16) {24, 24},
    };
    for (size_t i = 0; i < snake_num; i++) {
        game.snakes[i] = snake_new();
    }
    for (size_t i = 0; i < game.snake_num; i++) {
        game.snakes[i].prev_dir = game.snakes[i].dir = (i % 2 == 0) ? D_UP : D_DOWN;
        game.snakes[i].len = 3;
        game.snakes[i].pos[0].x = game.world_size.x * (i + 1) / (snake_num + 1);
        game.snakes[i].pos[0].y = game.world_size.y / 2;
        snake_stretch(&game.snakes[i]);
    }
    for (size_t i = 0; i < apple_num; i++) {
        apple_init(&game.apples[i], &game);
    }
    return game;
}

void snakegame_destroy(struct SnakeGame *self) {
    for (size_t i = 0; i < self->snake_num; i++) {
        snake_destroy(&self->snakes[i]);
    }
    free(self->snakes);
}
