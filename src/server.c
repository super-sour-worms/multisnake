#include <unistd.h>
#define SERVER_BACKLOG 16


#include "snake.c"
#include "network/protocol.c"


char *get_server_name() {
    return "the server of good";
}


int main() {
    int tcp_socket = socks_tcp_server_new(SERVER_PORT, SERVER_BACKLOG);
    socks_set_nonblocking(tcp_socket);
    int udp_socket = socks_udp_new(SERVER_PORT);
    socks_udp_allow_broadcast(udp_socket);
    socks_set_nonblocking(udp_socket);

    struct Connection *conns = malloc(0);
    int conn_counter = 0;
    while (1) {
        // TCP
        struct Connection conn;
        if (socks_tcp_server_accept(tcp_socket, &conn) == 1) {
            conn_counter += 1;
            conns = realloc(conns, conn_counter * sizeof(conn));
            conns[conn_counter - 1] = conn;
        }
        // UDP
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
        sleep(10);
    }
    socks_udp_destroy(udp_socket);
}
