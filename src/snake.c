#include <stdlib.h>
#include <stdint.h>


#define MIN(a, b) (a < b ? a : b)
#define MAX(a, b) (a > b ? a : b)


// Dir
enum Dir {
    dir_right,
    dir_up,
    dir_left,
    dir_down
};


// Vec2 Uint 16bit
typedef struct { uint16_t x, y; } Vec2u16;

int vec2u16_eq(Vec2u16 *a, Vec2u16 *b) {
    return (a->x == b->x) && (a->y == b->y);
}


// Snake
struct Snake {
    int len, capacity;
    Vec2u16 *pos;
    enum Dir dir, prev_dir;
};

struct Snake snake_new() {
    return (struct Snake) {
        .len = 0,
        .capacity = 64,
        .pos = malloc(64 * sizeof(Vec2u16)),
    };
}

void snake_destroy(struct Snake *self) {
    free(self->pos);
}

void snake_stretch(struct Snake *self) {
    for (int i = 1; i < self->len; i++) {
        self->pos[i] = self->pos[i - 1];
        switch (self->dir) {
            case dir_right:
                self->pos[i].x -= 1;
                break;
            case dir_up:
                self->pos[i].y += 1;
                break;
            case dir_left:
                self->pos[i].x += 1;
                break;
            case dir_down:
                self->pos[i].y -= 1;
                break;
        }
    }
}

void snake_update_dir(struct Snake *self, enum Dir dir) {
    switch (dir) {
        case dir_right:
            if (self->prev_dir != dir_left) {
                self->dir = dir_right;
            }
            break;
        case dir_down:
            if (self->prev_dir != dir_up) {
                self->dir = dir_down;
            }
            break;
        case dir_left:
            if (self->prev_dir != dir_right) {
                self->dir = dir_left;
            }
            break;
        case dir_up:
            if (self->prev_dir != dir_down) {
                self->dir = dir_up;
            }
            break;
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
        case dir_up:
            self->pos[0].y -= 1;
            break;
        case dir_left:
            self->pos[0].x -= 1;
            break;
        case dir_down:
            self->pos[0].y += 1;
            break;
    }
}

void snake_make_longer(struct Snake *self) {
    self->pos[self->len] = self->pos[self->len - 1];
    self->len += 1;
    if (self->len >= self->capacity) {
        int new_capacity = self->capacity + 64;
        self->pos = realloc(self->pos, new_capacity * sizeof(Vec2u16));
        self->capacity = new_capacity;
    }
}

int snake_is_eating_itself(const struct Snake *self) {
    for (int i = 1; i < self->len; i++) {
        if (vec2u16_eq(&self->pos[0], &self->pos[i])) {
            return 1;
        }
    }
    return 0;
}

int snake_is_eating_wall(const struct Snake *self, Vec2u16 world_size) {
    Vec2u16 head = self->pos[0];
    return head.x < 0 || head.x >= world_size.x || head.y < 0 || head.y >= world_size.y;
}


// Apple [def]
struct Apple {
    Vec2u16 pos;
    int color;
};


// Snake Game [def]
struct SnakeGame {
    struct Snake snake;
    int apple_num;
    struct Apple apples[16];
    Vec2u16 world_size;
};


// Apple [impl]
void apple_init(struct Apple *self, const struct SnakeGame *game) {
    self->color = rand() % 4;

    int is_colliding = 1;
    do {
        self->pos = (Vec2u16) { rand() % game->world_size.x, rand() % game->world_size.y };
        is_colliding = 0;
        for (int i = 0; i < game->snake.len; i++) {
            if (vec2u16_eq(&game->snake.pos[i], &self->pos)) {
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
    self->world_size = (Vec2u16) {24, 24};

    self->snake.prev_dir = self->snake.dir = dir_up;
    self->snake.len = 3;
    self->snake.pos[0].x = self->world_size.x / 2;
    self->snake.pos[0].y = self->world_size.y / 2;
    snake_stretch(&self->snake);

    self->apple_num = apple_num;
    for (int i = 0; i < apple_num; i++) {
        apple_init(&self->apples[i], self);
    }
}

int snakegame_update(struct SnakeGame *self) {
    snake_move(&self->snake);
    for (int i = 0; i < self->apple_num; i++) {
        if (vec2u16_eq(&self->snake.pos[0], &self->apples[i].pos)) {
            apple_init(&self->apples[i], self);
            snake_make_longer(&self->snake);
        }
    }
    if (snake_is_eating_itself(&self->snake) || snake_is_eating_wall(&self->snake, self->world_size)) {
        return 1;
    }
    self->snake.prev_dir = self->snake.dir;
    return 0;
}

void snakegame_destroy(struct SnakeGame *self) {
    snake_destroy(&self->snake);
}
