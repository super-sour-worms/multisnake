#include <time.h>

#define MAIN
#include "network/socks.c"
#include "snake.c"
#include "network/protocol-udp.c"
#include "network/protocol-tcp.c"


#define SERVER_BACKLOG 16
#define TARGET_LOBBY_SYNC_TIME 0.5
#define TARGET_SYNC_TIME 0.25



struct ServerSideGame {
    struct SnakeGame game;
    double update_time, sync_time;
    bool is_game_going;
};

struct Server {
    char name[32];
    uint32_t id;
    int tcp_socket, udp_socket;
    double lobby_update_time;
    size_t client_num;
    struct ServerClient *clients;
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

bool server_accept_connection(struct Server *server, struct Connection *conn) {
    socks_set_nonblocking(conn->handle);
    struct ServerClient client = {
        .client_tcp_buffer = protocol_tcp_buffer_new(conn->handle),
        .client_udp_addr = conn->addr,
        .ready = false,
    };
    char *message;
    for (int i = 0; i < 50; i++) {
        if ((message = protocol_tcp_buffer_get_message(&client.client_tcp_buffer)) != NULL) {
            int buf_advance;
            if (sscanf(message, "udp_port=%hu\nname=%n", &client.client_udp_addr.sin_port, &buf_advance) != 1) {
                fprintf(stderr, "server_accept_connection(): failed to parse connection request\n");
                return false;
            }
            client.client_udp_addr.sin_port = htons(client.client_udp_addr.sin_port);
            char *name_end = strstr(message + buf_advance, "\n");
            if (name_end - (message + buf_advance) > 31) {
                fprintf(stderr, "server_accept_connection: client name is too long\n");
                return false;
            }
            memcpy(client.name, message + buf_advance, 32);
            client.name[name_end - (message + buf_advance)] = '\0';
            printf("client_name: %s\n", client.name);
            struct StCEvent accept_event = {
                .type = SCET_ACCEPT,
                .accept.id = server->client_num,
            };
            if (protocol_stc_send_event(server->udp_socket, client.client_udp_addr, accept_event)) {
                struct StCEvent connected_event = {
                    .type = SCET_CONNECTED,
                    .connected.id = accept_event.accept.id,
                };
                memcpy(connected_event.connected.name, message + buf_advance, name_end - (message + buf_advance));
                for (size_t j = 0; j < server->client_num; j++) {
                    protocol_stc_send_event(server->udp_socket, server->clients[j].client_udp_addr, connected_event);
                }
                server->client_num += 1;
                server->clients = realloc(server->clients, server->client_num * sizeof(struct ServerClient));
                server->clients[server->client_num - 1] = client;
                return true;
            } else {
                break;
            }
        } else {
            usleep(1000);
        }
    }
    printf("handshake failed\n");
    protocol_tcp_buffer_destroy(&client.client_tcp_buffer);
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
    server->clients = realloc(server->clients, server->client_num * sizeof(struct ServerClient));
    return true;
}

void server_start_game(struct Server *server) {
    server->server_game.game = snakegame_init(server->client_num, 3);
    server->server_game.sync_time = server->server_game.update_time = get_time();
    server->server_game.is_game_going = true;
    for (size_t i = 0; i < server->client_num; i++) {
        server->clients[i].ready = false;
        protocol_send_state(&server->server_game.game, server->clients[i].client_tcp_buffer.sock);
    }
}

void server_update_game(struct Server *server) {
    struct SnakeGame *game = &server->server_game.game;
    for (size_t i = 0; i < game->snake_num; i++) {
        if (game->snakes[i].died_at != 0) {
            continue;
        }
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
    for (size_t i = 0; i < server->client_num; i++) {
        if (snake_is_eating_snake(i, game->snakes, game->snake_num)
            || snake_is_eating_wall(&game->snakes[i], game->world_size)) {
            if (server->server_game.game.snakes[i].died_at != 0) {
                continue;
            }
            server->server_game.game.snakes[i].died_at = server->server_game.game.tick;
            struct StCEvent event = {
                .type = SCET_DIED,
                .died.snake_id = i,
                .died.tick = server->server_game.game.tick,
            };
            for (size_t j = 0; j < server->client_num; j++) {
                protocol_stc_send_event(server->udp_socket, server->clients[j].client_udp_addr, event);
            }
        }
    }
    game->tick += 1;
}


void server_process_command(struct Server *self) {
    char buf[64];
    #if PLATFORM == PLATFORM_UNIX
        if (scanf("%s", buf) > 0) {
            // printf("command: %s\n", buf);
        }
    #else
    #endif
}

int main() {
    srand(time(NULL));
    socks_init();
    struct Server server = {
        .name = "the server of good",
        .id = rand(),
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

    #if PLATFORM == PLATFORM_UNIX
        fcntl(STDIN_FILENO, F_SETFL, fcntl(STDIN_FILENO, F_GETFL, 0) | O_NONBLOCK);
    #endif

    while (true) {
        server_process_command(&server);
        // TCP socket
        struct Connection conn;
        conn.handle = socks_tcp_server_accept(server.tcp_socket, &conn.addr);
        if (conn.handle >= 0 && !server.server_game.is_game_going) {
            if (!server_accept_connection(&server, &conn)) {
                printf("handshake failed\n");
            }
        }
        // TCP connections
        restart:
        for (size_t i = 0; i < server.client_num; i++) {
            if (server.clients[i].client_tcp_buffer.dead) {
                server_disconnect(&server, i);
                goto restart; // another one goto is not so bad i guess
            }
            char *message;
            if ((message = protocol_tcp_buffer_get_message(&server.clients[i].client_tcp_buffer)) != NULL) {
                printf("message: \"%s\n\"", message);
            }
        }
        // UDP
        struct CtSEvent event;
        if (protocol_cts_recieve_event(server.udp_socket, &event) == 1) {
            ssize_t id = match_udp_to_id(&server, &event.address);
            switch (event.type) {
                case CSET_SERVER_SEARCH: {
                    struct StCEvent resp_event = {
                        .type = SCET_IDENTIFICATION,
                        .identification.id = server.id,
                        .identification.players_num = server.client_num,
                        .identification.time = event.server_search.time,
                    };
                    strcpy(resp_event.identification.name, server.name);
                    protocol_stc_send_event(server.udp_socket, event.address, resp_event);
                    break;
                }
                case CSET_READY: {
                    if (id < 0 || id > (ssize_t) server.client_num) {
                        printf("client id is out of range\n");
                        break;
                    }
                    server.clients[id].ready = event.ready.ready;
                    struct StCEvent resp_event = {
                        .type = SCET_READY,
                        .ready.ready = event.ready.ready,
                        .ready.id = id,
                    };
                    for (size_t i = 0; i < server.client_num; i++) {
                        if ((size_t) id != i) {
                            protocol_stc_send_event(server.udp_socket, server.clients[i].client_udp_addr, resp_event);
                        }
                    }
                    break;
                }
                case CSET_TIME_SYNC_REQ: {
                    if (id < 0 || id > (ssize_t) server.client_num) {
                        printf("client id is out of range\n");
                        break;
                    }
                    struct StCEvent resp_event = {
                        .type = SCET_TICK_SYNC,
                        .time_sync.tick = server.server_game.game.tick,
                        .time_sync.req_time = event.time_sync_request.time,
                        .time_sync.time_since_tick = get_time() - server.server_game.update_time,
                    };
                    protocol_stc_send_event(server.udp_socket, server.clients[id].client_udp_addr, resp_event);
                    break;
                }
                case CSET_CHANGE_DIR:
                    if (id < 0 || id > (ssize_t) server.client_num) {
                        printf("client id is out of range\n");
                        break;
                    }
                    snake_update_dir(&server.server_game.game.snakes[id], event.change_dir.dir);
                    struct StCEvent resp_event = {
                        .type = SCET_DIR_CHANGED,
                        .dir_changed.dir = event.change_dir.dir,
                        .dir_changed.tick = server.server_game.game.tick,
                        .dir_changed.snake_id = id,
                    };
                    for (size_t i = 0; i < server.client_num; i++) { // maybe do not send it to the sender?
                        protocol_stc_send_event(server.udp_socket, server.clients[i].client_udp_addr, resp_event);
                    }
                    break;
                default:
                    printf("invalid event\n");
                    break;
            }
        }
        if (!server.server_game.is_game_going) {
            // Update lobby
            if (get_time() - server.lobby_update_time >= TARGET_LOBBY_SYNC_TIME) {
                for (size_t i = 0; i < server.client_num; i++) {
                    if (!protocol_send_lobby_state(server.client_num, server.clients,
                                                   server.clients[i].client_tcp_buffer.sock)) {
                        server_disconnect(&server, i);
                    }
                }
                server.lobby_update_time = get_time();
            }
            bool everyone_ready = server.client_num != 0 ? true : false;
            for (size_t i = 0; i < server.client_num; i++) {
                if (!server.clients[i].ready) {
                    everyone_ready = false;
                    break;
                }
            }
            if (everyone_ready) {
                server_start_game(&server);
            } else {
                usleep(100 * 1000);
            }
        } else {
            // Update game state
            if (get_time() - server.server_game.update_time >= TARGET_UPDATE_TIME) {
                bool everyone_is_dead = true;
                for (size_t i = 0; i < server.client_num; i++) {
                    if (server.server_game.game.snakes[i].died_at == 0) {
                        everyone_is_dead = false;
                    }
                }
                if (everyone_is_dead || server.client_num == 0) {
                    struct StCEvent game_end_event = {
                        .type = SCET_ENDING_GAME,
                        .ending_game.players_num = server.server_game.game.snake_num,
                    };
                    for (size_t i = 0; i < server.server_game.game.snake_num; i++) {
                        game_end_event.ending_game.players[i].length = server.server_game.game.snakes[i].len;
                        game_end_event.ending_game.players[i].ticks_lived = server.server_game.game.snakes[i].died_at;
                    }
                    for (size_t i = 0; i < server.client_num; i++) {
                        protocol_stc_send_event(server.udp_socket, server.clients[i].client_udp_addr, game_end_event);
                    }
                    server.server_game.is_game_going = false;
                    snakegame_destroy(&server.server_game.game);
                    printf("lost all clients, stopping the game\n");
                    continue;
                }
                server_update_game(&server);
                server.server_game.update_time = get_time();
            }
            if (get_time() - server.server_game.sync_time >= TARGET_SYNC_TIME) {
                for (size_t i = 0; i < server.client_num; i++) {
                    if (!protocol_send_state(&server.server_game.game, server.clients[i].client_tcp_buffer.sock)) {
                        server_disconnect(&server, i);
                    }
                }
                server.server_game.sync_time = get_time();
            }
            usleep(1000);
        }
    }
    socks_udp_destroy(server.udp_socket);
    socks_tcp_destroy(server.tcp_socket);
    socks_destroy();
}
