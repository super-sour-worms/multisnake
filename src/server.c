#define SERVER_BACKLOG 16
#define TARGET_SYNC_FREQUENCY 4.
#define TARGET_SYNC_TIME 1 / TARGET_SYNC_FREQUENCY

#include <time.h>
#include <stdbool.h>
#include "snake.c"
#include "network/protocol.c"


struct Client {
    struct TCPBuffer client_tcp_buffer;
    struct sockaddr_in client_udp_addr;
};

struct ServerSideGame {
    struct SnakeGame game;
    double update_time, sync_time;
    bool is_game_going;
};

struct Server {
    char name[32];
    int tcp_socket, udp_socket;
    size_t client_num;
    struct Client *clients;
    struct ServerSideGame server_game;
};

double get_time() {
    struct timespec spec;
    clock_gettime(CLOCK_MONOTONIC, &spec);
    return spec.tv_sec + (spec.tv_nsec / 1.e9);
}

ssize_t match_udp_to_id(const struct Server *server, const struct sockaddr_in *addr) {
    for (size_t i = 0; i < server->client_num; i++) {
        struct sockaddr_in serv_addr = server->clients[i].client_udp_addr;
        if (serv_addr.sin_family == addr->sin_family && serv_addr.sin_addr.s_addr == addr->sin_addr.s_addr
            && serv_addr.sin_port == addr->sin_port) {
            return i;
        }
    }
    return -1;
}

ssize_t match_tcp_to_id(const struct Server *server, int sock) {
    for (size_t i = 0; i < server->client_num; i++) {
        if (server->clients[i].client_tcp_buffer.sock == sock) {
            return i;
        }
    }
    return -1;
}

bool server_send_gamestate(struct SnakeGame *game, int tcp_socket) {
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
        fprintf(stderr, "server.c: server_send_gamestate(): client disconnected\n");
        return false;
    }
    if (result != 1) {
        fprintf(stderr, "server.c: server_send_gamestate(): failed to send buffer\n");
    }
    return true;
}

bool server_accept_connection(struct Server *server, struct Connection *conn) {
    socks_set_nonblocking(conn->handle);
    struct Client client = {
        .client_tcp_buffer = protocol_tcp_buffer_new(conn->handle),
        .client_udp_addr = conn->addr,
    };
    char *message;
    for (int i = 0; i < 20; i++) {
        if ((message = protocol_tcp_buffer_get_message(&client.client_tcp_buffer)) != NULL) {
            sscanf(message, "udp_port=%hu\n", &client.client_udp_addr.sin_port);
            client.client_udp_addr.sin_port = htons(client.client_udp_addr.sin_port);
            server->client_num += 1;
            server->clients = realloc(server->clients, server->client_num * sizeof(struct Client));
            server->clients[server->client_num - 1] = client;
            return true;
        } else {
            usleep(1000);
        }
    }
    return false;
}

bool server_disconnect(struct Server *server, size_t id) {
    if (id >= server->client_num) {
        return false;
    }
    server->client_num -= 1;
    protocol_tcp_buffer_destroy(&server->clients[id].client_tcp_buffer);
    for (size_t i = id; i < server->client_num; i++) {
        server->clients[i] = server->clients[i + 1];
    }
    server->clients = realloc(server->clients, server->client_num * sizeof(struct Client));
    return true;
}

void server_start_game(struct Server *server) {
    server->server_game.game = snakegame_init(server->client_num, 3);
    server->server_game.sync_time = server->server_game.update_time = get_time();
    server->server_game.is_game_going = true;
    for (size_t i = 0; i < server->client_num; i++) {
        server_send_gamestate(&server->server_game.game, server->clients[i].client_tcp_buffer.sock);
    }
}

void server_update_game(struct Server *server) {
    struct SnakeGame *game = &server->server_game.game;
    for (size_t i = 0; i < game->snake_num; i++) {
        snake_move(&game->snakes[i]);
        for (size_t j = 0; j < game->apple_num; j++) {
            if (vec2i16_eq(&game->snakes[i].pos[0], &game->apples[j].pos)) {
                apple_init(&game->apples[j], game);
                snake_make_longer(&game->snakes[i]);
                struct StCEvent event = {
                    .type = SCET_APPLE_EATEN,
                    .apple_eaten.snake_id = i,
                    .apple_eaten.apple_id = j,
                    .apple_eaten.new_apple = game->apples[j],
                };
                for (size_t i = 0; i < server->client_num; i++) {
                    protocol_stc_send_event(server->udp_socket, server->clients[i].client_udp_addr, event);
                }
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
        .client_num = 0,
        .clients = malloc(0),
        .tcp_socket = socks_tcp_server_new(SERVER_PORT, SERVER_BACKLOG),
        .udp_socket = socks_udp_new(SERVER_PORT),
        .server_game.is_game_going = false,
    };
    if (server.tcp_socket == -1) {
        fprintf(stderr, "failed to open tcp socket, exiting\n");
        return 1;
    }
    if (server.udp_socket == -1) {
        fprintf(stderr, "failed to open udp socket, exiting\n");
        return 1;
    }
    socks_set_nonblocking(server.udp_socket);
    socks_set_nonblocking(server.tcp_socket);
    socks_udp_allow_broadcast(server.udp_socket);
    while (1) {
        // TCP socket
        struct Connection conn;
        conn.handle = socks_tcp_server_accept(server.tcp_socket, &conn.addr);
        if (conn.handle >= 0) {
            server_accept_connection(&server, &conn);
        }
        if (!server.server_game.is_game_going && (server.client_num == 1)) {
            server_start_game(&server);
        }
        // TCP connections
        for (size_t i = 0; i < server.client_num; i++) {
            char *message;
            if ((message = protocol_tcp_buffer_get_message(&server.clients[i].client_tcp_buffer)) != NULL) {
                printf("message: \"%s\n\"", message);
            }
        }
        // UDP
        struct CtSEvent event;
        if (protocol_cts_recieve_event(server.udp_socket, &event) == 1) {
            size_t id = match_udp_to_id(&server, &event.address);
            switch (event.type) {
                case CSET_SERVER_SEARCH: {
                    struct StCEvent resp_event = { .type = SCET_IDENTIFICATION };
                    strcpy(resp_event.identification.name, server.name);
                    protocol_stc_send_event(server.udp_socket, event.address, resp_event);
                    break;
                }
                case CSET_CHANGE_DIR: {
                    if (id > 0) {
                        server.server_game.game.snakes[id].dir = event.change_dir.dir;
                        struct StCEvent resp_event = {
                            .type = SCET_DIR_CHANGED,
                            .dir_changed = {
                                .dir = event.change_dir.dir,
                                .tick = server.server_game.game.tick,
                                .snake_id = id,
                            },
                        };
                        for (size_t i = 0; i < server.client_num; i++) { // maybe do not send it to sender?
                            protocol_stc_send_event(server.udp_socket, server.clients[i].client_udp_addr, resp_event);
                        }
                    }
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
            for (size_t i = 0; i < server.client_num; i++) {
                if (!server_send_gamestate(&server.server_game.game, server.clients[i].client_tcp_buffer.sock)) {
                    server_disconnect(&server, i);
                }
            }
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
