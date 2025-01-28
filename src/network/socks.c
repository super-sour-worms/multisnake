#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <errno.h>
#include <arpa/inet.h>


// Address
struct sockaddr_in socks_address_from_ip4(const uint32_t addr, const uint16_t port) {
    return (struct sockaddr_in) {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(addr),
        .sin_port = htons(port),
    };
}

uint32_t socks_address_get_ip4_int(const struct sockaddr_in addr) {
    if (addr.sin_family != AF_INET) {
        fprintf(stderr, "socks.c: socks_address_get_ip4_int(): address is not IPv4\n");
        return 0;
    }
    return ntohl(addr.sin_addr.s_addr);
}

int socks_address_get_ip4_str(const struct sockaddr_in addr, char *dest) {
    if (addr.sin_family != AF_INET) {
        fprintf(stderr, "socks.c: socks_address_get_ip4_str(): address is not IPv4\n");
        return 0;
    }
    inet_ntop(AF_INET, &addr.sin_addr, dest, sizeof(addr));
    return 1;
}

uint16_t socks_address_get_port(const struct sockaddr_in addr) {
    return ntohs(addr.sin_port);
}


// TCP/UDP
int socks_set_blocking(const int handle) {
    if (fcntl(handle, F_SETFL, O_NONBLOCK, 0) == -1) {
        perror("socks.c: socks_set_blocking()");
        return 0;
    }
    return 1;
}

int socks_set_nonblocking(const int handle) {
    if (fcntl(handle, F_SETFL, O_NONBLOCK, 1) == -1) {
        perror("socks.c: socks_set_nonblocking()");
        return 0;
    }
    return 1;
}


// TCP
struct Connection {
    int handle;
    struct sockaddr_in addr;
};

struct PacketData {
    uint8_t buf[256];
    size_t buf_len;
};

int socks_tcp_server_new(const uint16_t port, const int backlog) {
    int handle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (handle <= 0) {
        perror("socks.c: socks_tcp_server_new(): failed to create socket");
        return 0;
    }
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = INADDR_ANY,
        .sin_port = htons(port),
    };
    if (bind(handle, (const struct sockaddr*) &address, sizeof(address)) < 0) {
        perror("socks.c: socks_tcp_server_new(): failed to bind socket");
        int socks_tcp_destroy(int);
        socks_tcp_destroy(handle);
        return 0;
    }
    if (listen(handle, backlog) < 0) {
        perror("socks.c: socks_tcp_server_new(): failed to make socket passive");
        int socks_tcp_destroy(int);
        socks_tcp_destroy(handle);
        return 0;
    }
    return handle;
}

int socks_tcp_server_accept(int handle, struct Connection *conn) {
    socklen_t addr_size;
    int conn_handle = accept(handle, (struct sockaddr *)&conn->addr, &addr_size);
    if (conn_handle < 0) {
        if (errno == EAGAIN) {
            return -1;
        }
        perror("socks.c: socks_tcp_server_accept(): failed to establish connection");
        return 0;
    }
    conn->handle = conn_handle;
    return 1;
}

int socks_tcp_client_new(const uint16_t port, const struct sockaddr_in address) {
    int handle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (handle <= 0) {
        perror("socks.c: socks_tcp_client_new(): failed to create socket");
        return 0;
    }
    if (connect(handle, (const struct sockaddr*) &address, sizeof(address)) < 0) {
        perror("socks.c: socks_tcp_client_new(): failed to connect");
        int socks_tcp_destroy(int);
        socks_tcp_destroy(handle);
        return 0;
    }
    return handle;
}

ssize_t socks_tcp_send(const int handle, void *data, size_t data_len) {
    ssize_t sent_len = write(handle, data, data_len);
    if (sent_len != data_len) {
        perror("socks.c: socks_tcp_send(): failed to send data");
        return 0;
    }
    return 1;
}

ssize_t socks_tcp_recieve(const int handle, char *data, size_t buf_size) {
    size_t read_len = read(handle, data, buf_size);
    if (read_len == -1) {
        if (errno == EAGAIN) {
            return 0;
        }
        perror("socks.c: socks_tcp_recieve(): failed to recieve packet");
    }
    return read_len;
}

int socks_tcp_destroy(const int handle) {
    if (close(handle) == -1) {
        perror("socks.c: socks_tcp_destroy(): failed to close");
        return 0;
    }
    return 1;
}


// UDP
struct Packet {
    struct PacketData data;
    struct sockaddr_in addr;
};

int socks_udp_new(const uint16_t port) {
    int handle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (handle <= 0) {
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

int socks_udp_disallow_broadcast(const int handle) {
    int broadcast = 0;
    if (setsockopt(handle, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast)) != 0) {
        perror("socks.c: socks_udp_allow_broadcast()");
        return 0;
    }
    return 1;
}

int socks_udp_allow_broadcast(const int handle) {
    int broadcast = 1;
    if (setsockopt(handle, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast)) != 0) {
        perror("socks.c: socks_udp_allow_broadcast()");
        return 0;
    }
    return 1;
}

int socks_udp_send(const int handle, const struct Packet *packet) {
    int sent_len = sendto(handle, packet->data.buf, packet->data.buf_len, 0, (struct sockaddr *) &packet->addr, sizeof(packet->addr));
    if (sent_len != packet->data.buf_len) {
        perror("socks.c: socks_udp_send(): failed to send packet");
        return 0;
    }
    return 1;
}

int socks_udp_recieve(const int handle, struct Packet *packet) {
    socklen_t addr_len = sizeof(packet->addr);
    packet->data.buf_len = recvfrom(handle, &packet->data.buf, 256, 0, (struct sockaddr *) &packet->addr, &addr_len);
    if (packet->data.buf_len == -1) {
        if (errno != EAGAIN) {
            perror("socks.c: socks_udp_recieve(): failed to recieve packet");
        }
        return 0;
    }
    return 1;
}

int socks_udp_destroy(const int handle) {
    if (close(handle) == -1) {
        perror("socks.c: socks_udp_destroy(): failed to close");
        return 0;
    }
    return 1;
}
