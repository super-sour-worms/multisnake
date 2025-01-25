#include "snake.c"
#include "network/protocol.c"


char *get_server_name() {
    return "the server of good";
}


int main() {
    int udp_socket = socks_udp_new(SERVER_PORT);
    socks_udp_allow_broadcast(udp_socket);
    while (1) {
        struct Packet packet;
        socks_udp_recieve(udp_socket, &packet);
        struct CtSEvent event;
        protocol_cts_deserialize_packet(&packet, &event);
        switch (event.type) {
            case CSET_SERVER_SEARCH: {
                char ip_string[32];
                socks_address_get_ip4_str(packet.addr, ip_string);
                uint16_t port = socks_address_get_port(packet.addr);
                printf("recivied broatcast (%s:%d)\n", ip_string, port);

                struct StCEvent resp_event = { .type = SCET_IDENTIFICATION };
                strcpy(resp_event.identification.name, get_server_name());
                struct Packet resp_packet = { .addr = packet.addr };
                protocol_stc_serialize_packet(&resp_event, &resp_packet);
                socks_udp_send(udp_socket, &resp_packet);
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
