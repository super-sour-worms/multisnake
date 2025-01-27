#define SERVER_BACKLOG 16

#include <bits/time.h>
#include <time.h>
#include <sys/poll.h>
#include "snake.c"
#include "network/protocol.c"


struct ServerSideGame {
    struct SnakeGame game;
    int is_game_going;
    double last_update_time;
    int client_tcp_connection;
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

void server_start_game(struct ServerSideGame *server_game) {
    snakegame_init(&server_game->game, 3);
    server_game->last_update_time = get_time();
    server_game->is_game_going = 1;
}


int main() {
    struct Server server = {
        .name = "the server of good",
        .tcp_socket = socks_tcp_server_new(SERVER_PORT, SERVER_BACKLOG),
        .udp_socket = socks_udp_new(SERVER_PORT),
        .server_game.game = snakegame_new(),
        .server_game.is_game_going = 0,
    };
    socks_udp_allow_broadcast(server.udp_socket);
    struct pollfd *poll_descs = malloc(2 * sizeof(struct pollfd));
    poll_descs[0] = (struct pollfd) {tcp_socket, POLLIN};
    poll_descs[1] = (struct pollfd) {udp_socket, POLLIN};
    struct Connection *conns = malloc(0);
    int conn_counter = 0;
    while (1) {
        if (poll(poll_descs, conn_counter + 2, 10) == -1) {
            perror("server.c: main(): poll");
        }
        // TCP
        if (poll_descs[0].revents & POLLIN) {
            struct Connection conn;
            if (socks_tcp_server_accept(tcp_socket, &conn) == 1) {
                conns = realloc(conns, (conn_counter + 1) * sizeof(conn));
                conns[conn_counter] = conn;
                poll_descs = realloc(poll_descs, (conn_counter + 3) * sizeof(struct pollfd));
                poll_descs[conn_counter + 2] = (struct pollfd) {
                    .fd = conn.handle,
                    .events = POLLIN,
                };
                conn_counter += 1;
                server.snakeaddr = conn.addr;
                struct TCPBuffer tcpbuf = protocol_tcp_buffer_new(conn.handle);
                char *message;
                if ((message = protocol_tcp_buffer_get_message(&tcpbuf)) != NULL) {
                    printf("%s\n", message);
                } else {
                    printf("empty message :(\n");
                }
                free(tcpbuf.start);
                server_start_game(&server);
            }
        }
        // UDP
        if (poll_descs[1].revents & POLLIN) {
            struct CtSEvent event;
            protocol_cts_recieve_event(udp_socket, &event);
            switch (event.type) {
                case CSET_SERVER_SEARCH: {
                    struct StCEvent resp_event = { .type = SCET_IDENTIFICATION };
                    strcpy(resp_event.identification.name, server.name);
                    protocol_stc_send_event(udp_socket, event.address, resp_event);
                    break;
                }
                case CSET_CHANGE_DIR: {
                    server.game.snake.dir = event.change_dir.dir;
                    printf("change dir: %d\n", event.change_dir.dir);
                    // TODO tick history
                    break;
                }
                default: {
                    printf("invalid event v_v\n");
                    break;
                }
            }
        }
        // TCP connections
        for (int i = 2; i < conn_counter; i++) {
            if (poll_descs[i].revents & POLLIN) {
                printf("new messege ^-^\n");
            }
        }
        // Update game state
        if (server.is_game_going && get_time() - server.last_update_time >= TARGET_UPDATE_TIME) {
            struct SnakeGame *game = &server.game;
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
                    socks_address_get_ip4_str(server.snakeaddr, char_buf);
                    printf(" -- PlayerIP: %s; PlayerPort: %d -- \n", char_buf, socks_address_get_port(server.snakeaddr));
                    protocol_stc_send_event(udp_socket, server.snakeaddr, event);
                }
            }
            // TODO gameover
            game->snake.prev_dir = game->snake.dir;
            game->tick += 1;
            server.last_update_time = get_time();
            printf("snakehead pos: %d %d --- apple 0 pos: %d %d\n", game->snake.pos[0].x, game->snake.pos[0].y, game->apples[0].pos.x, game->apples[0].pos.y);
        }
    }
    socks_udp_destroy(udp_socket);
}
