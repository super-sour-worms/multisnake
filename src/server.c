#define SERVER_BACKLOG 16
#define TARGET_SYNC_FREQUENCY 4.
#define TARGET_SYNC_TIME 1 / TARGET_SYNC_FREQUENCY

#include <time.h>
#include "snake.c"
#include "network/protocol.c"


struct ServerSideGame {
    struct SnakeGame game;
    int is_game_going;
    double update_time, sync_time;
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

void server_send_gamestate(struct SnakeGame *game, int tcp_socket) {
    char buffer[2048];
    sprintf(buffer, "sync:\ntick=%u\nworldsize=(%u %u)\nsnake_num=%u\nsnakes=[\n", game->tick, game->world_size.x,
            game->world_size.y, game->snake_num);
    for (int i = 0; i < game->snake_num; i++) {
        sprintf(buffer + strlen(buffer), "snake_len=%u\nsnake_prev_dir=%u\nsnake_dir=%u\nsnake_pos=[",
                game->snakes[i].len, game->snakes[i].prev_dir, game->snakes[i].dir);
        for (int j = 0; j < game->snakes[i].len; j++) {
            sprintf(buffer + strlen(buffer), "(%d %d), ", game->snakes[i].pos[j].x, game->snakes[i].pos[j].y);
        }
        sprintf(buffer + strlen(buffer), "]\n");
    }
    sprintf(buffer + strlen(buffer), "]\napple_num=%u\napple_pos=[", game->apple_num);
    for (int i = 0; i < game->apple_num; i++) {
        sprintf(buffer + strlen(buffer), "(%d %d), ", game->apples[i].pos.x, game->apples[i].pos.y);
    }
    sprintf(buffer + strlen(buffer), "]\napple_colors=[");
    for (int i = 0; i < game->apple_num; i++) {
        sprintf(buffer + strlen(buffer), "%u, ", game->apples[i].color);
    }
    sprintf(buffer + strlen(buffer), "]\n");
    if (socks_tcp_send(tcp_socket, buffer, strlen(buffer) + 1) != 1) {
        fprintf(stderr, "server.c: server_send_gamestate(): failed to send buffer\n");
    }
}

void server_accept_connection(struct Server *serv, struct Connection *conn) {
    socks_set_nonblocking(conn->handle);
    serv->server_game.client_udp_addr = conn->addr;
    serv->server_game.client_tcp_buffer = protocol_tcp_buffer_new(conn->handle);
    char *message;
    for (int i = 0; i < 20; i++) {
        if ((message = protocol_tcp_buffer_get_message(&serv->server_game.client_tcp_buffer)) != NULL) {
            sscanf(message, "udp_port=%hu\n", &serv->server_game.client_udp_addr.sin_port);
            serv->server_game.client_udp_addr.sin_port = htons(serv->server_game.client_udp_addr.sin_port);
            break;
        } else {
            usleep(1 * 1000);
        }
    }
}

void start_server_game(struct ServerSideGame *server_game) {
    snakegame_init(&server_game->game, 3);
    server_game->sync_time = server_game->update_time = get_time();
    server_game->is_game_going = 1;
    server_send_gamestate(&server_game->game, server_game->client_tcp_buffer.sock);
}

void server_update_game(struct Server *server) {
    struct SnakeGame *game = &server->server_game.game;
    for (int i = 0; i < game->snake_num; i++) {
        snake_move(&game->snakes[i]);
        for (int j = 0; j < game->apple_num; j++) {
            if (vec2i16_eq(&game->snakes[i].pos[0], &game->apples[j].pos)) {
                apple_init(&game->apples[j], game);
                snake_make_longer(&game->snakes[i]);
                struct StCEvent event = {
                    .type = SCET_APPLE_EATEN,
                    .apple_eaten.snake_id = 0, // TODO: multiple snakes
                    .apple_eaten.apple_id = j,
                    .apple_eaten.new_apple = game->apples[j],
                };
                protocol_stc_send_event(server->udp_socket, server->server_game.client_udp_addr, event);
            }
        }
        game->snakes[i].prev_dir = game->snakes[i].dir;
    }
    // TODO gameover
    game->tick += 1;
}


int main() {
    socks_init();
    struct Server server = {
        .name = "the server of good",
        .tcp_socket = socks_tcp_server_new(SERVER_PORT, SERVER_BACKLOG),
        .udp_socket = socks_udp_new(SERVER_PORT),
        .server_game.game = snakegame_new(1), // TODO make snake num dynamic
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
                    server.server_game.game.snakes[0].dir = event.change_dir.dir; // TODO match addr with id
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
            if (server.server_game.game.tick % 5 == 0) {
                printf("server tick: %d\n", server.server_game.game.tick);
            }
            server.server_game.update_time = get_time();
        }
        if (server.server_game.is_game_going && get_time() - server.server_game.sync_time >= TARGET_SYNC_TIME) {
            server_send_gamestate(&server.server_game.game, server.server_game.client_tcp_buffer.sock);
            server.server_game.sync_time = get_time();
        }
        if (server.server_game.is_game_going) {
            usleep(5 * 1000);
        } else {
            usleep(100 * 1000);
        }
    }
    socks_udp_destroy(server.udp_socket);
    socks_tcp_destroy(server.tcp_socket);
    socks_destroy();
}
