static const double TARGET_UPDATE_FREQ = 6;
static const double TARGET_UPDATE_TIME = 1 / TARGET_UPDATE_FREQ;


#include <stdlib.h>
#include <stdint.h>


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
typedef struct { uint16_t x, y; } Vec2i16;

int vec2i16_eq(Vec2i16 *a, Vec2i16 *b) {
    return (a->x == b->x) && (a->y == b->y);
}


// Snake
struct Snake {
    int len, capacity;
    Vec2i16 *pos;
    enum Dir dir, prev_dir;
};

struct Snake snake_new() {
    return (struct Snake) {
        .len = 0,
        .capacity = 64,
        .pos = malloc(64 * sizeof(Vec2i16)),
    };
}

void snake_destroy(struct Snake *self) {
    free(self->pos);
}

void snake_stretch(struct Snake *self) {
    for (int i = 1; i < self->len; i++) {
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
    for (int i = self->len - 1; i > 0; i--) {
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
        int new_capacity = self->capacity + 64;
        self->pos = realloc(self->pos, new_capacity * sizeof(Vec2i16));
        self->capacity = new_capacity;
    }
}

int snake_is_eating_itself(const struct Snake *self) {
    for (int i = 1; i < self->len; i++) {
        if (vec2i16_eq(&self->pos[0], &self->pos[i])) {
            return 1;
        }
    }
    return 0;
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
    struct Snake snake;
    int apple_num;
    struct Apple apples[16];
    Vec2i16 world_size;
    uint16_t tick;
};


// Apple [impl]
void apple_init(struct Apple *self, const struct SnakeGame *game) {
    self->color = 1 + rand() % 4;

    int is_colliding = 1;
    do {
        self->pos = (Vec2i16) { rand() % game->world_size.x, rand() % game->world_size.y };
        is_colliding = 0;
        for (int i = 0; i < game->snake.len; i++) {
            if (vec2i16_eq(&game->snake.pos[i], &self->pos)) {
                is_colliding = 1;
                break;
            }
        }
    } while (is_colliding);
}

// Snake Game [impl]
struct SnakeGame snakegame_new() {
    return (struct SnakeGame){
        .snake = snake_new(),
    };
}

void snakegame_init(struct SnakeGame *self, int apple_num) {
    self->world_size = (Vec2i16) {24, 24};

    self->snake.prev_dir = self->snake.dir = D_UP;
    self->snake.len = 3;
    self->snake.pos[0].x = self->world_size.x / 2;
    self->snake.pos[0].y = self->world_size.y / 2;
    snake_stretch(&self->snake);

    self->apple_num = apple_num;
    for (int i = 0; i < apple_num; i++) {
        apple_init(&self->apples[i], self);
    }
}

void snakegame_destroy(struct SnakeGame *self) {
    snake_destroy(&self->snake);
}
