#include "snake.c"
#include "network/protocol.c"


char *get_server_name() {
    return "the server of good";
}


int main() {
    int udp_socket = socks_udp_new(SERVER_PORT);
    socks_udp_allow_broadcast(udp_socket);
    while (1) {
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
    socks_udp_destroy(udp_socket);
}
