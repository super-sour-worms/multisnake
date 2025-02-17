#define PROTOCOL_VERSION (int8_t) -127
#define SERVER_PORT 7413


#include <string.h>
#include <math.h>
#include <stddef.h>
#ifndef MAIN
    #define MAIN
    #include "socks.c"
    #include "../snake.c"
#endif


// Serialization
bool dir_serialize(const enum Dir src, char *dst) {
    switch (src) {
        case D_RIGHT:
            *dst = 0;
            break;
        case D_UP:
            *dst = 1;
            break;
        case D_LEFT:
            *dst = 2;
            break;
        case D_DOWN:
            *dst = 3;
            break;
        default:
            return false;
    }
    return true;
}

bool dir_deserialize(const char *src, enum Dir *dst) {
    switch (*src) {
        case 0:
            *dst = D_RIGHT;
            break;
        case 1:
            *dst = D_UP;
            break;
        case 2:
            *dst = D_LEFT;
            break;
        case 3:
            *dst = D_DOWN;
            break;
        default:
            return false;
    }
    return true;
}

void vec2i16_serialize(const Vec2i16 *src, char *dst) {
    *(int16_t *) &dst[0] = htons(src->x);
    *(int16_t *) &dst[2] = htons(src->y);
}

void vec2i16_deserialize(const char *src, Vec2i16 *dst) {
    *dst = (Vec2i16) {
        .x = ntohs(*(int16_t *) &src[0]),
        .y = ntohs(*(int16_t *) &src[2]),
    };
}

void apple_serialize(const struct Apple *src, char *dst) {
    vec2i16_serialize(&src->pos, &dst[0]);
    dst[4] = src->color;
}

void apple_deserialize(const char *src, struct Apple *dst) {
    vec2i16_deserialize(&src[0], &dst->pos);
    dst->color = src[4];
}

void time_serialize(double time, char *dest) {
    uint32_t whole_secs = floor(time);
    uint32_t nano_secs = (time - floor(time)) * 1e9;
    *(uint32_t *) &dest[0] = whole_secs;
    *(uint32_t *) &dest[4] = nano_secs;
}

void time_deserialize(const char *src, double *dest) {
    *dest = *(uint32_t *) &src[0];
    *dest += *(uint32_t *) &src[4] / 1e9;
}


// Client to Server
enum CtSEventType {
    CSET_INVALID,       // 0x??
    CSET_SERVER_SEARCH, // 0x00
    CSET_READY,         // 0x10
    CSET_TIME_SYNC_REQ, // 0x20
    CSET_CHANGE_DIR,    // 0x21
};

struct CtSEvent {
    struct sockaddr_in address;
    enum CtSEventType type;
    union {
        struct CtSEventServerSearch {
            double time;
        } server_search;
        struct CtSEventReady {
            bool ready;
        } ready;
        struct CtSEventTimeSyncRequest {
            double time;
        } time_sync_request;
        struct CtSEventChangeDir {
            enum Dir dir;
        } change_dir;
    };
};


bool protocol_cts_serialize_packet(const struct CtSEvent event, struct PacketData *data) {
    data->buf[0] = PROTOCOL_VERSION;
    data->buf_len = 0;
    switch (event.type) {
        case CSET_SERVER_SEARCH: // 0x00
            data->buf[1] = 0x00;
            time_serialize(event.server_search.time, &data->buf[2]);
            data->buf_len = 10;
            break;
        case CSET_READY: // 0x10
            if (event.ready.ready != false && event.ready.ready != true) {
                return false;
            }
            data->buf[1] = 0x10;
            data->buf[2] = event.ready.ready;
            data->buf_len = 3;
            break;
        case CSET_TIME_SYNC_REQ: // 0x20
            data->buf[1] = 0x20;
            time_serialize(event.time_sync_request.time, &data->buf[2]);
            data->buf_len = 10;
            break;
        case CSET_CHANGE_DIR: // 0x21
            data->buf[1] = 0x21;
            if (!dir_serialize(event.change_dir.dir, &data->buf[2])) {
                return false;
            }
            data->buf_len = 3;
            break;
        default: // 0x??
            data->buf_len = 0;
            return false;
    }
    return true;
}

bool protocol_cts_deserialize_packet(const struct Packet *packet, struct CtSEvent *event) {
    event->address = packet->addr;
    event->type = CSET_INVALID;
    if (packet->data.buf_len < 2 || (int8_t) packet->data.buf[0] != PROTOCOL_VERSION) {
        return false;
    }
    switch (packet->data.buf[1]) {
        case 0x00: // Server Search
            if (packet->data.buf_len < 10) {
                return false;
            }
            time_deserialize(&packet->data.buf[2], &event->server_search.time);
            event->type = CSET_SERVER_SEARCH;
            break;
        case 0x10: // Ready
            if (packet->data.buf_len < 3) {
                return false;
            }
            if (packet->data.buf[2] != false && packet->data.buf[2] != true) {
                return false;
            }
            event->ready.ready = packet->data.buf[2];
            event->type = CSET_READY;
            break;
        case 0x20: // Time Sync Request
            if (packet->data.buf_len < 10) {
                return false;
            }
            time_deserialize(&packet->data.buf[2], &event->time_sync_request.time);
            event->type = CSET_TIME_SYNC_REQ;
            break;
        case 0x21: // Change Direction
            if (packet->data.buf_len < 3) {
                return false;
            }
            if (!dir_deserialize(&packet->data.buf[2], &event->change_dir.dir)) {
                return false;
            }
            event->type = CSET_CHANGE_DIR;
            break;
        default: // Invalid
            return false;
    }
    return true;
}

bool protocol_cts_send_event(int sock, struct sockaddr_in addr, struct CtSEvent event) {
    struct Packet packet = { .addr = addr };
    if (!protocol_cts_serialize_packet(event, &packet.data)) {
        return false;
    }
    if (!socks_udp_send(sock, &packet)) {
        return false;
    }
    return true;
}

bool protocol_cts_broadcast_event(int sock, uint16_t port, struct CtSEvent event) {
    struct PacketData data;
    if (!protocol_cts_serialize_packet(event, &data)) {
        return false;
    }
    if (!socks_udp_broadcast(sock, port, data)) {
        return false;
    }
    return true;
}

bool protocol_cts_recieve_event(int sock, struct CtSEvent *event) {
    struct Packet packet;
    if (!socks_udp_recieve(sock, &packet)) {
        event->type = CSET_INVALID;
        return false;
    }
    if (!protocol_cts_deserialize_packet(&packet, event)) {
        fprintf(stderr, "protocol.c: protocol_cts_recieve_event(): invalid packet: len=%ld 0=%d 1=%d\n",
                packet.data.buf_len, packet.data.buf[0], packet.data.buf[1]);
        return false;
    }
    return true;
}


// Server to Client
enum StCEventType {
    SCET_INVALID,        // 0x??

    SCET_IDENTIFICATION, // 0x00
    SCET_ACCEPT,         // 0x01

    SCET_CONNECTED,      // 0x10
    SCET_READY,          // 0x11

    SCET_TICK_SYNC,      // 0x20
    SCET_DIR_CHANGED,    // 0x21
    SCET_APPLE_EATEN,    // 0x22
    SCET_DIED,           // 0x23
    SCET_ENDING_GAME,    // 0x24
};

struct StCEvent {
    struct sockaddr_in address;
    enum StCEventType type;
    union {
        struct StCEventIdentification {
            char name[32];
            uint32_t id;
            uint8_t players_num;
            double time;
        } identification;
        struct StCEventAccept {
            uint8_t id;
        } accept;

        struct StCEventConnected {
            char name[32];
            size_t id;
        } connected;
        struct StCEventReady {
            bool ready;
            uint8_t id;
        } ready;

        struct StCEventTimeSync {
            uint16_t tick;
            double req_time;
            double time_since_tick;
        } time_sync;
        struct StCEventDirChanged {
            enum Dir dir;
            uint8_t snake_id;
            uint16_t tick;
        } dir_changed;
        struct StCEventAppleEaten {
            uint8_t snake_id;
            uint8_t apple_id;
            uint16_t tick;
            struct Apple new_apple;
        } apple_eaten;
        struct StCEventDied {
            uint16_t tick;
            uint8_t snake_id;
        } died;
        struct StCEventEndingGame {
            uint8_t players_num;
            struct {
                uint8_t length;
                uint8_t ticks_lived;
            } players[126];
        } ending_game;
    };
};

bool protocol_stc_serialize_packet(const struct StCEvent event, struct PacketData *data) {
    data->buf[0] = PROTOCOL_VERSION;
    data->buf_len = 0;
    switch (event.type) {
        case SCET_IDENTIFICATION: // 0x00
            data->buf[1] = 0x00;
            memcpy(&data->buf[2], event.identification.name, 32);
            data->buf[33] = '\0';
            *(uint32_t *) &data->buf[34] = htonl(event.identification.id);
            time_serialize(event.identification.time, &data->buf[42]);
            data->buf[50] = event.identification.players_num;
            data->buf_len = 51;
            break;
        case SCET_ACCEPT: // 0x01
            data->buf[1] = 0x01;
            data->buf[2] = event.accept.id;
            data->buf_len = 3;
            break;
        case SCET_CONNECTED: // 0x10
            data->buf[1] = 0x10;
            memcpy(&data->buf[2], event.connected.name, 32);
            data->buf[33] = '\0';
            data->buf[34] = event.connected.id;
            data->buf_len = 35;
            break;
        case SCET_READY: // 0x11
            if (event.ready.ready != false && event.ready.ready != true) {
                return false;
            }
            data->buf[1] = 0x11;
            data->buf[2] = event.ready.ready;
            data->buf[3] = event.ready.id;
            data->buf_len = 4;
            break;
        case SCET_TICK_SYNC: // 0x20
            data->buf[1] = 0x20;
            *(uint16_t *) &data->buf[2] = htons(event.time_sync.tick);
            time_serialize(event.time_sync.req_time, &data->buf[4]);
            time_serialize(event.time_sync.time_since_tick, &data->buf[12]);
            data->buf_len = 20;
            break;
        case SCET_DIR_CHANGED: // 0x21
            data->buf[1] = 0x21;
            if (!dir_serialize(event.dir_changed.dir, &data->buf[2])) {
                return false;
            }
            data->buf[3] = event.dir_changed.snake_id;
            *(uint16_t *) &data->buf[4] = htons(event.dir_changed.tick);
            data->buf_len = 6;
            break;
        case SCET_APPLE_EATEN: // 0x22
            data->buf[1] = 0x22;
            data->buf[2] = event.apple_eaten.snake_id;
            data->buf[3] = event.apple_eaten.apple_id;
            *(uint16_t *) &data->buf[4] = htons(event.apple_eaten.tick);
            apple_serialize(&event.apple_eaten.new_apple, &data->buf[6]);
            data->buf_len = 11;
            break;
        case SCET_DIED: // 0x23
            data->buf[1] = 0x23;
            *(uint16_t *) &data->buf[2] = htons(event.died.tick);
            data->buf[4] = event.died.snake_id;
            data->buf_len = 5;
            break;
        case SCET_ENDING_GAME: // 0x24
            data->buf[1] = 0x24;
            data->buf[2] = event.ending_game.players_num;
            for (uint8_t i = 0; i < event.ending_game.players_num; i++) {
                data->buf[3 + (2 * i)] = event.ending_game.players[i].length;
                data->buf[4 + (2 * i)] = event.ending_game.players[i].ticks_lived;
            }
            data->buf_len = 3 + (2 * event.ending_game.players_num);
            break;
        default:
            return false;
    }
    return true;
}

bool protocol_stc_deserialize_packet(const struct Packet *packet, struct StCEvent *event) {
    event->address = packet->addr;
    event->type = SCET_INVALID;
    if (packet->data.buf_len < 2 || (int8_t) packet->data.buf[0] != PROTOCOL_VERSION) {
        return false;
    }
    switch (packet->data.buf[1]) {
        case 0x00: // Identification
            if (packet->data.buf_len < 51) {
                return false;
            }
            memcpy(event->identification.name, &packet->data.buf[2], 32);
            event->identification.name[31] = '\0';
            event->identification.id = htonl(*(uint32_t *) &packet->data.buf[34]);
            time_deserialize(&packet->data.buf[42], &event->identification.time);
            event->identification.players_num = packet->data.buf[50];
            event->type = SCET_IDENTIFICATION;
            break;
        case 0x01: // Accept
            if (packet->data.buf_len < 3) {
                return false;
            }
            event->accept.id = packet->data.buf[2];
            event->type = SCET_ACCEPT;
            break;
        case 0x10: // Connected
            if (packet->data.buf_len < 35) {
                return false;
            }
            memcpy(event->connected.name, &packet->data.buf[2], 32);
            event->connected.name[31] = '\0';
            event->connected.id = packet->data.buf[34];
            event->type = SCET_CONNECTED;
            break;
        case 0x11: // Ready
            if (packet->data.buf_len < 4) {
                return false;
            }
            if (packet->data.buf[2] != false && packet->data.buf[2] != true) {
                return false;
            }
            event->ready.ready = packet->data.buf[2];
            event->ready.id = packet->data.buf[3];
            event->type = SCET_READY;
            break;
        case 0x20: // Tick Sync
            if (packet->data.buf_len < 20) {
                return false;
            }
            event->time_sync.tick = htons(*(uint16_t *) &packet->data.buf[2]);
            time_deserialize(&packet->data.buf[4], &event->time_sync.req_time);
            time_deserialize(&packet->data.buf[12], &event->time_sync.time_since_tick);
            event->type = SCET_TICK_SYNC;
            break;
        case 0x21: // Dir Changed
            if (packet->data.buf_len < 6) {
                return false;
            }
            if (!dir_deserialize(&packet->data.buf[2], &event->dir_changed.dir)) {
                return false;
            }
            event->dir_changed.snake_id = packet->data.buf[3];
            event->dir_changed.tick = ntohs(*(uint16_t *) &packet->data.buf[4]);
            event->type = SCET_DIR_CHANGED;
            break;
        case 0x22: // Apple Eaten
            if (packet->data.buf_len < 11) {
                return false;
            }
            event->apple_eaten.snake_id = packet->data.buf[2];
            event->apple_eaten.apple_id = packet->data.buf[3];
            event->apple_eaten.tick = ntohs(*(uint16_t *) &packet->data.buf[4]);
            apple_deserialize(&packet->data.buf[6], &event->apple_eaten.new_apple);
            event->type = SCET_APPLE_EATEN;
            break;
        case 0x23: // Died
            if (packet->data.buf_len < 5) {
                return false;
            }
            event->died.tick = ntohs(*(uint16_t *) &packet->data.buf[2]);
            event->died.snake_id = packet->data.buf[4];
            event->type = SCET_DIED;
            break;
        case 0x24: // Ending Game
            if (packet->data.buf_len < 3) {
                return false;
            }
            event->ending_game.players_num = packet->data.buf[2];
            if (packet->data.buf_len < 3 + (2 * event->ending_game.players_num)) {
                return false;
            }
            for (uint8_t i = 0; i < event->ending_game.players_num; i++) {
                event->ending_game.players[i].length = packet->data.buf[3 + (2 * i)];
                event->ending_game.players[i].ticks_lived = packet->data.buf[4 + (2 * i)];
            }
            event->type = SCET_ENDING_GAME;
            break;
        default:
            return false;
    }
    return true;
}

bool protocol_stc_send_event(int sock, struct sockaddr_in addr, struct StCEvent event) {
    struct Packet packet = { .addr = addr };
    if (!protocol_stc_serialize_packet(event, &packet.data)) {
        return false;
    }
    if (!socks_udp_send(sock, &packet)) {
        return false;
    }
    return true;
}


bool protocol_stc_recieve_event(int sock, struct StCEvent *event) {
    struct Packet packet;
    if (!socks_udp_recieve(sock, &packet)) {
        event->type = SCET_INVALID;
        return false;
    }
    if (!protocol_stc_deserialize_packet(&packet, event)) {
        fprintf(stderr, "protocol.c: protocol_stc_recieve_event(): invalid packet: len=%ld 0=%d 1=%d\n",
                packet.data.buf_len, packet.data.buf[0], packet.data.buf[1]);
        return false;
    }
    return true;
}


struct History {
    struct SnakeGame state;
    size_t event_num, event_capacity;
    struct StCEvent *events;
};

struct History protocol_history_new() {
    return (struct History) {
        .state.snakes = malloc(0),
        .state.snake_num = 0,
        .events = malloc(0),
        .event_num = 0,
        .event_capacity = 0,
    };
}

void protocol_history_destroy(struct History *hist) {
    snakegame_destroy(&hist->state);
    free(hist->events);
}

void protocol_history_realloc(struct History *hist, size_t new_capacity) {
    struct StCEvent *new_array = malloc(new_capacity * sizeof(struct StCEvent));
    size_t new_num = 0;
    for (size_t i = 0; i < hist->event_num; i++) {
        struct StCEvent *event = &hist->events[i];
        switch (event->type) {
            case SCET_DIR_CHANGED:
                if (event->dir_changed.tick >= hist->state.tick) {
                    new_array[new_num] = *event;
                    new_num += 1;
                }
                break;
            case SCET_APPLE_EATEN:
                if (event->apple_eaten.tick >= hist->state.tick) {
                    new_array[new_num] = *event;
                    new_num += 1;
                }
                break;
            case SCET_DIED:
                if (event->died.tick >= hist->state.tick) {
                    new_array[new_num] = *event;
                    new_num += 1;
                }
                break;
            default:
                break;
        }
    }
    free(hist->events);
    hist->events = new_array;
    hist->event_num = new_num;
    hist->event_capacity = new_capacity;
}

void protocol_history_add_event(struct History *hist, struct StCEvent *event) {
    if (hist->event_num + 1 > hist->event_capacity || hist->event_num > 24) {
        protocol_history_realloc(hist, hist->event_num + 16);
    }
    hist->events[hist->event_num] = *event;
    hist->event_num += 1;
}

void protocol_history_predict_tick(struct History *hist) {
    for (size_t i = 0; i < hist->event_num; i++) {
        struct StCEvent *event = &hist->events[i];
        switch (event->type) {
            case SCET_DIR_CHANGED:
                if (hist->state.tick == event->dir_changed.tick) {
                    snake_update_dir(&hist->state.snakes[event->dir_changed.snake_id],
                                     event->dir_changed.dir);
                }
                break;
            case SCET_APPLE_EATEN:
                if (hist->state.tick == event->apple_eaten.tick) {
                    hist->state.apples[event->apple_eaten.apple_id] = event->apple_eaten.new_apple;
                    // snake_make_longer(&hist->state.snakes[hist->events[i].apple_eaten.snake_id]);
                }
                break;
            case SCET_DIED:
                if (hist->state.tick == event->died.tick) {
                    hist->state.snakes[event->died.snake_id].died_at = event->died.tick;
                }
                break;
            default:
                break;
        }
    }
    for (size_t i = 0; i < hist->state.snake_num; i++) {
        // printf("snake %zu died at %d\n", i, hist->state.snakes[i].died_at);
        if (hist->state.snakes[i].died_at != 0) {
            continue;
        }
        snake_move(&hist->state.snakes[i]);
        for (size_t j = 0; j < hist->state.apple_num; j++) {
            if (vec2i16_eq(&hist->state.snakes[i].pos[0], &hist->state.apples[j].pos)) {
                hist->state.apples[j].pos = (Vec2i16) {-1, -1};
                hist->state.apples[j].color = 0;
                snake_make_longer(&hist->state.snakes[i]);
            }
        }
        hist->state.snakes[i].prev_dir = hist->state.snakes[i].dir;
    }
    hist->state.tick += 1;
}

struct SnakeGame protocol_history_predict_untill(const struct History *hist, uint16_t tick) {
    struct History hist_copy = *hist;
    hist_copy.state.snakes = malloc(hist->state.snake_num * sizeof(struct Snake));
    memcpy(hist_copy.state.snakes, hist->state.snakes, hist->state.snake_num * sizeof(struct Snake));
    for (size_t i = 0; i < hist->state.snake_num; i++) {
        hist_copy.state.snakes[i].pos = malloc(hist->state.snakes[i].capacity * sizeof(Vec2i16));
        memcpy(hist_copy.state.snakes[i].pos, hist->state.snakes[i].pos,
               hist->state.snakes[i].capacity * sizeof(Vec2i16));
    }
    while (hist_copy.state.tick < tick) {
        protocol_history_predict_tick(&hist_copy);
    }
    return hist_copy.state;
}
