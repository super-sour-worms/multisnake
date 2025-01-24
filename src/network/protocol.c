#include <string.h>
#define SERVER_PORT 7413
#define PROTOCOL_VERSION 0


#include <stdint.h>
#include "socks.c"
// #include "../snake.c" // DEBUG


// Serialization
int dir_serialize(const enum Dir *src, uint8_t *dst) {
    switch (*src) {
        case dir_right:
            *dst = 0;
            break;
        case dir_up:
            *dst = 1;
            break;
        case dir_left:
            *dst = 2;
            break;
        case dir_down:
            *dst = 4;
            break;
        default:
            return 0;
    }
    return 1;
}

int dir_deserialize(const uint8_t *src, enum Dir *dst) {
    switch (*src) {
        case 0:
            *dst = dir_right;
        case 1:
            *dst = dir_up;
        case 2:
            *dst = dir_left;
        case 3:
            *dst = dir_down;
        default:
            return 0;
    }
    return 1;
}


// Client to Server
enum CtSEventType {
    cts_eventtype_invalid, // 0x??
    cts_eventtype_server_search, // 0x00
    cts_eventtype_change_dir, // 0x10
};

union CtSEventBody {
    struct {
        enum Dir dir;
        uint16_t tick;
    } change_dir;
};

struct CtSEvent {
    struct sockaddr_in address;
    enum CtSEventType type;
    union CtSEventBody body;
};


int protocol_cts_serialize_packet(const struct CtSEvent *event, struct Packet *packet) {
    packet->buf[0] = PROTOCOL_VERSION;
    switch (event->type) {
        case cts_eventtype_server_search:
            packet->buf[1] = 0x00;
            packet->buf_len = 2;
            break;
        case cts_eventtype_change_dir:
            packet->buf[1] = 0x10;
            *(uint16_t *) &packet->buf[2] = htons(event->body.change_dir.tick);
            if (dir_serialize(&event->body.change_dir.dir, &packet->buf[4]) != 1) {
                return 0;
            }
            packet->buf_len = 5;
            break;
        default:
            packet->buf_len = 0;
            return 0;
    }
    return 1;
}

int protocol_cts_deserialize_packet(const struct Packet *packet, struct CtSEvent *event) {
    event->address = packet->addr;
    if (packet->buf_len < 2 || packet->buf[0] != PROTOCOL_VERSION) {
        return 0;
    }
    switch (packet->buf[1]) {
        case 0x00: // Server Search
            event->type = cts_eventtype_server_search;
            break;
        case 0x10: // Change Direction
            event->type = cts_eventtype_change_dir;
            event->body.change_dir.tick = ntohs(*(uint16_t *) &packet->buf[2]);
            if (dir_deserialize(&packet->buf[1], &event->body.change_dir.dir) != 1) {
                event->type = cts_eventtype_invalid;
                return 0;
            }
            break;
        default: // Invalid
            event->type = cts_eventtype_invalid;
            return 0;
    }
    return 1;
}


// Server to Client
enum StCEventType {
    stc_eventtype_invalid,

    stc_eventtype_identification,

    stc_eventtype_dir_changed,
    stc_eventtype_apple_eaten,
};

union StCEventBody {
    struct {
        char name[32];
    } identification;
    struct {
        enum Dir dir;
        uint8_t snake_id;
    } dir_changed;
    struct {
        uint8_t snake_id;
        uint8_t apple_id;
        struct Apple new_apple;
    } apple_eaten;
};

struct StCEvent {
    struct sockaddr_in address;
    enum StCEventType type;
    union StCEventBody body;
};

int protocol_stc_serialize_packet(const struct StCEvent *event, struct Packet *packet) {
    packet->buf[0] = PROTOCOL_VERSION;
    switch (event->type) {
        case stc_eventtype_identification: // Identification
            packet->buf[1] = 0x00;
            memcpy(&packet->buf[2], event->body.identification.name, 32);
            packet->buf[33] = '\0';
            packet->buf_len = 34;
            break;
        case stc_eventtype_dir_changed:
            packet->buf[1] = 0x10;
            // TODO Serialize
            break;
        case stc_eventtype_apple_eaten:
            packet->buf[1] = 0x11;
            // TODO Serialize
            break;
        default:
            return 0;
    }
    return 1;
}

int protocol_stc_deserialize_packet(const struct Packet *packet, struct StCEvent *event) {
    event->address = packet->addr;
    if (packet->buf_len < 2 || packet->buf[0] != PROTOCOL_VERSION) {
        return 0;
    }
    switch (packet->buf[1]) {
        case 0x00: // Identification
            event->type = stc_eventtype_identification;
            memcpy(event->body.identification.name, &packet->buf[2], 32);
            event->body.identification.name[31] = '\0';
            break;
        case 0x10: // Dir Changed
            event->type = stc_eventtype_dir_changed;
            // TODO Deserialize
            break;
        case 0x11: // Apple Eaten
            event->type = stc_eventtype_apple_eaten;
            // TODO Deserialize
            break;
        default:
            event->type = stc_eventtype_invalid;
            return 0;
    }
    return 1;
}
