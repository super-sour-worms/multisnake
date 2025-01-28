#define SERVER_BACKLOG 16

#include <bits/time.h>
#include <time.h>
#include <sys/poll.h>
#include "snake.c"
#include "network/protocol.c"


struct ServerSideGame {
    struct SnakeGame game;
    int is_game_going;
    double update_time;
    int client_tcp_connection;
    struct TCPBuffer client_tcp_buffer;
    struct sockaddr_in client_udp_addr;
};

struct Server {
    char name[32];
    int tcp_socket;
    int udp_socket;
    struct ServerSideGame server_game;
};

double get_time() {
    struct timespec spec;
    clock_gettime(CLOCK_MONOTONIC, &spec);
    return spec.tv_sec + (spec.tv_nsec / 1.e9);
}

void server_accept_connection(struct Server *serv, struct Connection *conn) {
    socks_set_nonblocking(conn->handle);
    serv->server_game.client_udp_addr = conn->addr;
    serv->server_game.client_tcp_buffer = protocol_tcp_buffer_new(conn->handle);
    char *message;
    if ((message = protocol_tcp_buffer_get_message(&serv->server_game.client_tcp_buffer)) != NULL) {
        sscanf(message, "udp_port=%hd\n", &serv->server_game.client_udp_addr.sin_port);
        serv->server_game.client_udp_addr.sin_port = htons(serv->server_game.client_udp_addr.sin_port);
    }
}

void start_server_game(struct ServerSideGame *server_game) {
    snakegame_init(&server_game->game, 3);
    server_game->update_time = get_time();
    server_game->is_game_going = 1;
}

void server_update_game(struct Server *server) {
    struct SnakeGame *game = &server->server_game.game;
    snake_move(&game->snake);
    for (int i = 0; i < game->apple_num; i++) {
        if (vec2u16_eq(&game->snake.pos[0], &game->apples[i].pos)) {
            apple_init(&game->apples[i], game);
            snake_make_longer(&game->snake);
            struct StCEvent event = {
                .type = SCET_APPLE_EATEN,
                .apple_eaten.snake_id = 0, // TODO: multiple snakes
                .apple_eaten.apple_id = i,
                .apple_eaten.new_apple = game->apples[i],
            };
            char char_buf[32];
            protocol_stc_send_event(server->udp_socket, server->server_game.client_udp_addr, event);
        }
    }
    // TODO gameover
    game->snake.prev_dir = game->snake.dir;
    game->tick += 1;
    printf("snakehead pos: %d %d --- apple 0 pos: %d %d\n", game->snake.pos[0].x, game->snake.pos[0].y,
           game->apples[0].pos.x, game->apples[0].pos.y);
}


int main() {
    struct Server server = {
        .name = "the server of good",
        .tcp_socket = socks_tcp_server_new(SERVER_PORT, SERVER_BACKLOG),
        .udp_socket = socks_udp_new(SERVER_PORT),
        .server_game.game = snakegame_new(),
        .server_game.is_game_going = 0,
    };
    socks_set_nonblocking(server.udp_socket);
    socks_set_nonblocking(server.tcp_socket);
    socks_udp_allow_broadcast(server.udp_socket);
    while (1) {
        // TCP socket
        struct Connection conn;
        if (socks_tcp_server_accept(server.tcp_socket, &conn) == 1) {
            server_accept_connection(&server, &conn);
            start_server_game(&server.server_game);
        }
        // TCP connections
        if (server.server_game.is_game_going) {
            char *message;
            if ((message = protocol_tcp_buffer_get_message(&server.server_game.client_tcp_buffer)) != NULL) {
                printf("message: \"%s\n\"", message);
            }
        }
        // UDP
        struct CtSEvent event;
        if (protocol_cts_recieve_event(server.udp_socket, &event) == 1) {
            switch (event.type) {
                case CSET_SERVER_SEARCH: {
                    struct StCEvent resp_event = { .type = SCET_IDENTIFICATION };
                    strcpy(resp_event.identification.name, server.name);
                    protocol_stc_send_event(server.udp_socket, event.address, resp_event);
                    break;
                }
                case CSET_CHANGE_DIR: {
                    server.server_game.game.snake.dir = event.change_dir.dir;
                    // TODO tick history
                    break;
                }
                default: {
                    break;
                }
            }
        }
        // Update game state
        if (server.server_game.is_game_going && get_time() - server.server_game.update_time >= TARGET_UPDATE_TIME) {
            server_update_game(&server);
            server.server_game.update_time = get_time();
        }
        if (server.server_game.is_game_going) {
            usleep(8 * 1000);
        } else {
            usleep(500 * 1000);
        }
    }
    socks_udp_destroy(server.udp_socket);
    socks_tcp_destroy(server.tcp_socket);
}
