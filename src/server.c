#define SERVER_BACKLOG 16


#include "snake.c"
#include "network/protocol.c"
#include <sys/poll.h>


char *get_server_name() {
    return "the server of good";
}


int main() {
    int tcp_socket = socks_tcp_server_new(SERVER_PORT, SERVER_BACKLOG);
    socks_set_nonblocking(tcp_socket);
    int udp_socket = socks_udp_new(SERVER_PORT);
    socks_udp_allow_broadcast(udp_socket);
    socks_set_nonblocking(udp_socket);
    struct pollfd *poll_descs = malloc(2 * sizeof(struct pollfd));
    poll_descs[0] = (struct pollfd) {tcp_socket, POLLIN};
    poll_descs[1] = (struct pollfd) {udp_socket, POLLIN};
    struct Connection *conns = malloc(0);
    int conn_counter = 0;
    while (1) {
        if (poll(poll_descs, conn_counter + 2, -1) == -1) {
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

                printf("connected\n");
            }
        }
        // UDP
        if (poll_descs[1].revents & POLLIN) {
            struct CtSEvent event;
            protocol_cts_recieve_event(udp_socket, &event);
            switch (event.type) {
                case CSET_SERVER_SEARCH: {
                    char ip_string[32];
                    socks_address_get_ip4_str(event.address, ip_string);
                    printf("recivied broatcast from (%s:%d)\n", ip_string, socks_address_get_port(event.address));
                    struct StCEvent resp_event = { .type = SCET_IDENTIFICATION };
                    strcpy(resp_event.identification.name, get_server_name());
                    protocol_stc_send_event(udp_socket, event.address, resp_event);
                    break;
                }
                case CSET_CHANGE_DIR: {
                    break;
                }
                default: {
                    break;
                }
            }
        }
        // TCP connections
        for (int i = 2; i < conn_counter; i++) {
            if (poll_descs[i].revents & POLLIN) {
                printf("new messege ^_^\n");
            }
        }
    }
    socks_udp_destroy(udp_socket);
}
