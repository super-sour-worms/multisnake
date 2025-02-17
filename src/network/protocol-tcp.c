#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <stdbool.h>
#ifndef MAIN
    #define MAIN
    #include "socks.c"
    #include "../snake.c"
#endif


struct TCPBuffer {
    int sock;
    bool dead;
    char *start, *read_pos, *write_pos;
    size_t capacity;
};

struct TCPBuffer protocol_tcp_buffer_new(int sock) {
    struct TCPBuffer buf;
    buf.sock = sock;
    buf.dead = false;
    buf.capacity = 0;
    buf.start = buf.read_pos = buf.write_pos = malloc(buf.capacity);
    return buf;
}

void protocol_tcp_buffer_destroy(struct TCPBuffer *buf) {
    if (!buf->dead) {
        buf->dead = true;
        printf("protocol_tcp_buffer_destroy(): freeing %p\n", buf->start);
        free(buf->start);
        socks_tcp_destroy(buf->sock);
    }
}

void protocol_tcp_buffer_realloc(struct TCPBuffer *buf, size_t size) {
    ptrdiff_t write_advance = (intptr_t) buf->write_pos - (intptr_t) buf->read_pos;
    char *new_start = malloc(size);
    printf("protocol_tcp_buffer_realloc(): allocating %p\n", new_start);
    memcpy(new_start, buf->read_pos, write_advance);
    printf("protocol_tcp_buffer_realloc(): freeing %p\n", buf->start);
    free(buf->start);
    *buf = (struct TCPBuffer) {
        .sock = buf->sock,
        .dead = false,
        .capacity = size,
        .start = new_start,
        .read_pos = new_start,
        .write_pos = (char *) ((intptr_t) new_start + write_advance),
    };
    buf->start = new_start;
}

void protocol_tcp_buffer_write(struct TCPBuffer *buf, void *data, size_t data_len) {
    if (buf->capacity < (buf->write_pos - buf->start) + data_len) {
        protocol_tcp_buffer_realloc(buf, (buf->write_pos - buf->start) + data_len + 4096);
    }
    memcpy(buf->write_pos, data, data_len);
    buf->write_pos += data_len;
}

bool protocol_tcp_buffer_recieve_data(struct TCPBuffer *buf) {
    char temp_buf[2048];
    ssize_t bytes_read;
    while ((bytes_read = socks_tcp_recieve(buf->sock, temp_buf, sizeof(temp_buf))) > 0) {
        protocol_tcp_buffer_write(buf, temp_buf, bytes_read);
    }
    if (bytes_read == -2) {
        fprintf(stderr, "protocol-tcp.c: peer disconnected, destroying buffer\n");
        protocol_tcp_buffer_destroy(buf);
        return false;
    }
    if (bytes_read == -1) {
        fprintf(stderr, "protocol-tcp.c: protocol_tcp_buffer_recieve_data(): failed to update buffer data\n");
        return false;
    } else {
        return true;
    }
}

char *protocol_tcp_buffer_get_message(struct TCPBuffer *buf) {
    protocol_tcp_buffer_recieve_data(buf);
    for (char *pos = buf->read_pos; pos < buf->write_pos; pos++) {
        if (*pos == '\0') {
            char *old_read_pos = buf->read_pos;
            buf->read_pos += strlen(buf->read_pos) + 1;
            return old_read_pos;
        }
    }
    return NULL;
}

// ServerClient structure here

struct ServerClient {
    struct TCPBuffer client_tcp_buffer;
    struct sockaddr_in client_udp_addr;
    bool ready;
};

bool protocol_send_lobby_state(size_t client_num, const struct ServerClient *clients, int tcp_socket) {
    char buffer[2048];
    sprintf(buffer, "lobby_sync:\nclients_num=%zu\nclient_names=[\n", client_num);
    for (size_t i = 0; i < client_num; i++) {
        sprintf(buffer + strlen(buffer), "%s\n", "player name placeholder");
    }
    sprintf(buffer + strlen(buffer), "]\nclients_ready=[\n");
    for (size_t i = 0; i < client_num; i++) {
        sprintf(buffer + strlen(buffer), "%d\n", clients[i].ready);
    }
    sprintf(buffer + strlen(buffer), "]\n");
    int result = socks_tcp_send(tcp_socket, buffer, strlen(buffer) + 1);
    if (result == -1) {
        fprintf(stderr, "protocol-tcp.c: server_send_gamestate(): client disconnected\n");
        return false;
    }
    if (result != 1) {
        fprintf(stderr, "protocol-tcp.c: server_send_gamestate(): failed to send buffer\n");
    }
    return true;
}

bool protocol_send_state(const struct SnakeGame *game, int tcp_socket) {
    char buffer[2048];
    sprintf(buffer, "sync:\ntick=%u\nworldsize=(%u %u)\nsnake_num=%zu\nsnakes=[\n", game->tick, game->world_size.x,
            game->world_size.y, game->snake_num);
    for (size_t i = 0; i < game->snake_num; i++) {
        sprintf(buffer + strlen(buffer), "snake_len=%zu\nsnake_prev_dir=%u\nsnake_dir=%u\nsnake_pos=[",
                game->snakes[i].len, game->snakes[i].prev_dir, game->snakes[i].dir);
        for (size_t j = 0; j < game->snakes[i].len; j++) {
            sprintf(buffer + strlen(buffer), "(%d %d), ", game->snakes[i].pos[j].x, game->snakes[i].pos[j].y);
        }
        sprintf(buffer + strlen(buffer), "]\n");
    }
    sprintf(buffer + strlen(buffer), "]\napple_num=%zu\napple_pos=[", game->apple_num);
    for (size_t i = 0; i < game->apple_num; i++) {
        sprintf(buffer + strlen(buffer), "(%d %d), ", game->apples[i].pos.x, game->apples[i].pos.y);
    }
    sprintf(buffer + strlen(buffer), "]\napple_colors=[");
    for (size_t i = 0; i < game->apple_num; i++) {
        sprintf(buffer + strlen(buffer), "%u, ", game->apples[i].color);
    }
    sprintf(buffer + strlen(buffer), "]\n");
    int result = socks_tcp_send(tcp_socket, buffer, strlen(buffer) + 1);
    if (result == -1) {
        fprintf(stderr, "protocol-tcp.c: server_send_gamestate(): client disconnected\n");
        return false;
    }
    if (result != 1) {
        fprintf(stderr, "protocol-tcp.c: server_send_gamestate(): failed to send buffer\n");
    }
    return true;
}

bool protocol_recieve_state(const char *buffer, struct SnakeGame *game) {
    const char *bufpos = buffer;
    int buf_advance;
    size_t buf_snake_num;
    if (sscanf(bufpos, "sync:\ntick=%hu\nworldsize=(%hu %hu)\nsnake_num=%zu\nsnakes=[\n%n", &game->tick,
               &game->world_size.x, &game->world_size.y, &buf_snake_num, &buf_advance) != 4) {
        return false;
    }
    bufpos += buf_advance;
    if (buf_snake_num > game->snake_num) {
        game->snakes = realloc(game->snakes, buf_snake_num * sizeof(struct Snake));
        for (size_t i = game->snake_num; i < buf_snake_num; i++) {
            game->snakes[i] = snake_new();
        }
    }
    game->snake_num = buf_snake_num;
    for (size_t i = 0; i < game->snake_num; i++) {
        if (sscanf(bufpos, "snake_len=%zu\nsnake_prev_dir=%u\nsnake_dir=%u\nsnake_pos=[%n", &game->snakes[i].len,
               &game->snakes[i].prev_dir, &game->snakes[i].dir, &buf_advance) != 3) {
            return false;
        }
        bufpos += buf_advance;
        while (game->snakes[i].len > game->snakes[i].capacity) {
            game->snakes[i].capacity += 64;
            game->snakes[i].pos = realloc(game->snakes[i].pos, game->snakes[i].capacity * sizeof(Vec2i16));
        }
        for (size_t j = 0; j < game->snakes[i].len; j++) {
            if (sscanf(bufpos, "(%hd %hd), %n", &game->snakes[i].pos[j].x, &game->snakes[i].pos[j].y,
                       &buf_advance) != 2) {
                return false;
            }
            bufpos += buf_advance;
        }
        sscanf(bufpos, "]\n%n", &buf_advance);
        bufpos += buf_advance;
    }
    if (sscanf(bufpos, "]\napple_num=%zu\napple_pos=[%n", &game->apple_num, &buf_advance) != 1) {
        return false;
    }
    bufpos += buf_advance;
    for (size_t i = 0; i < game->apple_num; i++) {
        if (sscanf(bufpos, "(%hd %hd), %n", &game->apples[i].pos.x, &game->apples[i].pos.y, &buf_advance) != 2) {
            return false;
        }
        bufpos += buf_advance;
    }
    sscanf(bufpos, "]\napple_colors=[%n", &buf_advance);
    bufpos += buf_advance;
    for (size_t i = 0; i < game->apple_num; i++) {
        if (sscanf(bufpos, "%hhu, %n", &game->apples[i].color, &buf_advance) != 1) {
            return false;
        }
        bufpos += buf_advance;
    }
    sscanf(bufpos, "]\n");
    return true;
}
