#include <asm-generic/socket.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <errno.h>
#include <arpa/inet.h>


// Address
struct sockaddr_in socks_address_from_ip4(uint32_t addr, uint16_t port) {
    return (struct sockaddr_in) {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(addr),
        .sin_port = htons(port),
    };
}

uint32_t socks_address_get_ip4_int(struct sockaddr_in addr) {
    if (addr.sin_family != AF_INET) {
        fprintf(stderr, "socks.c: socks_address_get_ip4_int(): address is not IPv4\n");
        return 0;
    }
    return ntohl(addr.sin_addr.s_addr);
}

int socks_address_get_ip4_str(struct sockaddr_in addr, char *dest) {
    if (addr.sin_family != AF_INET) {
        fprintf(stderr, "socks.c: socks_address_get_ip4_str(): address is not IPv4\n");
        return 0;
    }
    inet_ntop(AF_INET, &addr.sin_addr, dest, sizeof(addr));
    return 1;
}

uint16_t socks_address_get_port(struct sockaddr_in addr) {
    return ntohs(addr.sin_port);
}


// Packet
struct Packet {
    uint8_t buf[256];
    size_t buf_len;
    struct sockaddr_in addr;
};


// UDP
int socks_udp_new(uint16_t port) {
    int handle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if ( handle <= 0 ) {
        perror("socks.c: socks_udp_new(): failed to create socket");
        return 0;
    }   

    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = INADDR_ANY,
        .sin_port = htons(port),
    };
    if (bind(handle, (const struct sockaddr*) &address, sizeof(address)) < 0) {
        perror("socks.c: socks_udp_new(): failed to bind socket");
        int socks_udp_destroy(int);
        socks_udp_destroy(handle);
        return 0;
    }
    return handle;
}

int socks_udp_disallow_broadcast(int handle) {
    int broadcast = 0;
    if (setsockopt(handle, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast)) != 0) {
        perror("socks.c: socks_udp_allow_broadcast()");
        return 0;
    }
    return 1;
}

int socks_udp_allow_broadcast(int handle) {
    int broadcast = 1;
    if (setsockopt(handle, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast)) != 0) {
        perror("socks.c: socks_udp_allow_broadcast()");
        return 0;
    }
    return 1;
}

int socks_udp_set_blocking(int handle) {
    if (fcntl(handle, F_SETFL, O_NONBLOCK, 0) == -1) {
        perror("socks.c: socks_upd_set_blocking()");
        return 0;
    }
    return 1;
}

int socks_udp_set_nonblocking(int handle) {
    if (fcntl(handle, F_SETFL, O_NONBLOCK, 1) == -1) {
        perror("socks.c: socks_upd_set_nonblocking()");
        return 0;
    }
    return 1;
}

int socks_udp_send(const int handle, const struct Packet *packet) {
    int sent_len = sendto(handle, packet->buf, packet->buf_len, 0, (struct sockaddr *) &packet->addr, sizeof(packet->addr));
    if (sent_len != packet->buf_len) {
        perror("socks.c: socks_udp_send(): failed to send packet");
        return 0;
    }
    return 1;
}

int socks_udp_recieve(const int handle, struct Packet *packet) {
    socklen_t addr_len = sizeof(packet->addr);
    packet->buf_len = recvfrom(handle, &packet->buf, 256, 0, (struct sockaddr *) &packet->addr, &addr_len);
    if (packet->buf_len == -1) {
        if (errno != 11) {
            perror("socks.c: socks_udhp_recieve(): failed to recieve packet");
        }
        return 0;
    }
    return 1;
}

int socks_udp_destroy(const int handle) {
    if (close(handle) == -1) {
        perror("socks.c: socks_upd_destroy(): failed to close");
        return 0;
    }
    return 1;
}
