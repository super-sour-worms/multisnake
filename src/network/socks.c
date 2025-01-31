#define PLATFORM_NT   1
#define PLATFORM_UNIX 2

#if defined(_WIN32)
    #define PLATFORM PLATFORM_NT
#else
    #define PLATFORM PLATFORM_UNIX
#endif

#include <unistd.h>
#include <stdio.h>
#if PLATFORM == PLATFORM_UNIX
    #include <arpa/inet.h>
    #include <fcntl.h>
    #include <errno.h>
#else
    // i will never support windows i will never support windows i will never support windows i will never support win
    #define NOGDICAPMASKS
    #define NOVIRTUALKEYCODES
    #define NOWINMESSAGES
    #define NOWINSTYLES
    #define NOSYSMETRICS
    #define NOMENUS
    #define NOICONS
    #define NOKEYSTATES
    #define NOSYSCOMMANDS
    #define NORASTEROPS
    #define NOSHOWWINDOW
    #define OEMRESOURCE
    #define NOATOM
    #define NOCLIPBOARD
    #define NOCOLOR
    #define NOCTLMGR
    #define NODRAWTEXT
    #define NOGDI
    #define NOKERNEL
    #define NOUSER
    #define NONLS
    #define NOMB
    #define NOMEMMGR
    #define NOMETAFILE
    #define NOMINMAX
    #define NOMSG
    #define NOOPENFILE
    #define NOSCROLL
    #define NOSERVICE
    #define NOSOUND
    #define NOTEXTMETRIC
    #define NOWH
    #define NOWINOFFSETS
    #define NOCOMM
    #define NOKANJI
    #define NOHELP
    #define NOPROFILER
    #define NODEFERWINDOWPOS
    #define NOMCX
    typedef struct tagMSG *LPMSG;
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #undef PlaySound
#endif


#if PLATFORM == PLATFORM_NT
    // why tf it is not in the winsock?
    void winsock_perror(char *message) {
        wchar_t *error = NULL; // LMAO WINDOWS STILL DOES NOT SUPPORT UTF8 I AM CRYING
        FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                       NULL, WSAGetLastError(), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPWSTR)&error, 0, NULL);
                       // 2 lines of --freaky-- arguments to get an error message
        fprintf(stderr, "%s: %S\n", message, error);
        LocalFree(error); // god knows why string returned by FormatMessageW is heap allocated
    }
    // i fucking hate coding for w*dows
#endif


int socks_init() {
    #if PLATFORM == PLATFORM_UNIX
        return 1;
    #else
        WSADATA wsa_data;
        if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != NO_ERROR) {
            return 0;
        }
        return 1;
    #endif
}

void socks_destroy() {
    #if PLATFORM == PLATFORM_NT
        WSACleanup();
    #endif
}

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
    #if PLATFORM == PLATFORM_UNIX
        if (fcntl(handle, F_SETFL, O_NONBLOCK, 0) == -1) {
            perror("socks.c: socks_set_blocking()");
            return 0;
        }
        return 1;
    #else
        DWORD val = 0;
        if (ioctlsocket(handle, FIONBIO, &val) == SOCKET_ERROR) {
            winsock_perror("socks.c: socks_set_blocking()");
            return 0;
        }
        return 1;
    #endif
}

int socks_set_nonblocking(const int handle) {
    #if PLATFORM == PLATFORM_UNIX
        if (fcntl(handle, F_SETFL, O_NONBLOCK, 1) == -1) {
            perror("socks.c: socks_set_nonblocking()");
            return 0;
        }
        return 1;
    #else
        DWORD val = 1;
        if (ioctlsocket(handle, FIONBIO, &val) == SOCKET_ERROR) {
            winsock_perror("socks.c: socks_set_nonblocking()");
            return 0;
        }
        return 1;
    #endif
}


// TCP
struct Connection {
    int handle;
    struct sockaddr_in addr;
};

struct PacketData {
    char buf[256];
    size_t buf_len;
};

int socks_tcp_server_new(const uint16_t port, const int backlog) {
    int handle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    #if PLATFORM == PLATFORM_UNIX
        if (handle <= 0) {
            perror("socks.c: socks_tcp_server_new(): failed to create socket");
            return 0;
        }
    #else
        if (handle == INVALID_SOCKET) {
            winsock_perror("socks.c: socks_tcp_server_new(): failed to create socket");
            return 0;
        }
    #endif
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = INADDR_ANY,
        .sin_port = htons(port),
    };
    if (bind(handle, (const struct sockaddr*) &address, sizeof(address)) < 0) {
        #if PLATFORM == PLATFORM_UNIX
            perror("socks.c: socks_tcp_server_new(): failed to bind socket");
        #else
            winsock_perror("socks.c: socks_tcp_server_new(): failed to bind socket");
        #endif
        int socks_tcp_destroy(int);
        socks_tcp_destroy(handle);
        return 0;
    }
    if (listen(handle, backlog) < 0) {
        #if PLATFORM == PLATFORM_UNIX
            perror("socks.c: socks_tcp_server_new(): failed to make socket passive");
        #else
            winsock_perror("socks.c: socks_tcp_server_new(): failed to make socket passive");
        #endif
        int socks_tcp_destroy(int);
        socks_tcp_destroy(handle);
        return 0;
    }
    return handle;
}

int socks_tcp_server_accept(int handle, struct Connection *conn) {
    socklen_t addr_size = sizeof(struct sockaddr_in);
    int conn_handle = accept(handle, (struct sockaddr *)&conn->addr, &addr_size);
    if (conn_handle < 0) {
        #if PLATFORM == PLATFORM_UNIX
            if (errno == EAGAIN) {
                return -1;
            }
            perror("socks.c: socks_tcp_server_accept(): failed to establish connection");
        #else
            if (WSAGetLastError() == WSAEWOULDBLOCK) {
                return -1;
            }
            winsock_perror("socks.c: socks_tcp_server_accept(): failed to establish connection");
        #endif
        return 0;
    }
    conn->handle = conn_handle;
    return 1;
}

int socks_tcp_client_new(const struct sockaddr_in address) {
    int handle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    #if PLATFORM == PLATFORM_UNIX
        if (handle <= 0) {
            perror("socks.c: socks_tcp_client_new(): failed to create socket");
            return 0;
        }
    #else
        if (handle == INVALID_SOCKET) {
            winsock_perror("socks.c: socks_tcp_client_new(): failed to create socket");
            return 0;
        }
    #endif
    if (connect(handle, (const struct sockaddr*) &address, sizeof(address)) < 0) {
        #if PLATFORM == PLATFORM_UNIX
            perror("socks.c: socks_tcp_client_new(): failed to connect");
        #else
            winsock_perror("socks.c: socks_tcp_client_new(): failed to connect");
        #endif
        int socks_tcp_destroy(int);
        socks_tcp_destroy(handle);
        return 0;
    }
    return handle;
}

ssize_t socks_tcp_send(const int handle, void *data, size_t data_len) {
    ssize_t sent_len = send(handle, data, data_len, 0);
    if (sent_len != (ssize_t) data_len) {
        #if PLATFORM == PLATFORM_UNIX
            perror("socks.c: socks_tcp_send(): failed to send data");
        #else
            winsock_perror("socks.c: socks_tcp_send(): failed to send data");
        #endif
        return 0;
    }
    return 1;
}

ssize_t socks_tcp_recieve(const int handle, char *data, size_t buf_size) {
    ssize_t read_len = recv(handle, data, buf_size, 0);
    if (read_len == -1) {
        #if PLATFORM == PLATFORM_UNIX
            if (errno == EAGAIN) {
                return 0;
            }
            perror("socks.c: socks_tcp_recieve(): failed to recieve packet");
        #else
            if (WSAGetLastError() == WSAEWOULDBLOCK) {
                return 0;
            }
            winsock_perror("socks.c: socks_tcp_recieve(): failed to recieve packet");
        #endif
    }
    return read_len;
}

int socks_tcp_destroy(const int handle) {
    if (close(handle) == -1) {
        #if PLATFORM == PLATFORM_UNIX
            perror("socks.c: socks_tcp_destroy(): failed to close");
        #else
            winsock_perror("socks.c: socks_tcp_destroy(): failed to close");
        #endif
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
    #if PLATFORM == PLATFORM_UNIX
        if (handle <= 0) {
            perror("socks.c: socks_udp_new(): failed to create socket");
            return 0;
        }
    #else
        if (handle == INVALID_SOCKET) {
            winsock_perror("socks.c: socks_udp_new(): failed to create socket");
            return 0;
        }
    #endif

    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = INADDR_ANY,
        .sin_port = htons(port),
    };
    if (bind(handle, (const struct sockaddr*) &address, sizeof(address)) < 0) {
        #if PLATFORM == PLATFORM_UNIX
            perror("socks.c: socks_udp_new(): failed to bind socket");
        #else
            winsock_perror("socks.c: socks_udp_new(): failed to bind socket");
        #endif
        int socks_udp_destroy(int);
        socks_udp_destroy(handle);
        return 0;
    }
    return handle;
}

int socks_udp_disallow_broadcast(const int handle) {
    #if PLATFORM == PLATFORM_UNIX
        int broadcast = 0;
        if (setsockopt(handle, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast)) != 0) {
            perror("socks.c: socks_udp_allow_broadcast()");
            return 0;
        }
        return 1;
    #else
        DWORD broadcast = 0;
        if (setsockopt(handle, SOL_SOCKET, SO_BROADCAST, (char *) &broadcast, sizeof(broadcast)) != 0) {
            winsock_perror("socks.c: socks_udp_allow_broadcast()");
            return 0;
        }
        return 1;
    #endif
}

int socks_udp_allow_broadcast(const int handle) {
    #if PLATFORM == PLATFORM_UNIX
        int broadcast = 1;
        if (setsockopt(handle, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast)) != 0) {
            perror("socks.c: socks_udp_allow_broadcast()");
            return 0;
        }
        return 1;
    #else
        DWORD broadcast = 1;
        if (setsockopt(handle, SOL_SOCKET, SO_BROADCAST, (char *) &broadcast, sizeof(broadcast)) != 0) {
            winsock_perror("socks.c: socks_udp_allow_broadcast()");
            return 0;
        }
        return 1;
    #endif
}

int socks_udp_send(const int handle, const struct Packet *packet) {
    ssize_t sent_len = sendto(handle, packet->data.buf, packet->data.buf_len, 0, (struct sockaddr *) &packet->addr, sizeof(packet->addr));
    if (sent_len != (ssize_t) packet->data.buf_len) {
        #if PLATFORM == PLATFORM_UNIX
            perror("socks.c: socks_udp_send(): failed to send packet");
        #else
            winsock_perror("socks.c: socks_udp_send(): failed to send packet");
        #endif
        return 0;
    }
    return 1;
}

int socks_udp_recieve(const int handle, struct Packet *packet) {
    #if PLATFORM == PLATFORM_UNIX
        socklen_t addr_len = sizeof(packet->addr);
        packet->data.buf_len = recvfrom(handle, &packet->data.buf, 256, 0, (struct sockaddr *) &packet->addr,
                                        &addr_len);
        if ((ssize_t) packet->data.buf_len == -1) {
            if (errno != EAGAIN) {
                perror("socks.c: socks_udp_recieve(): failed to recieve packet");
            }
            return 0;
        }
        return 1;
    #else
        socklen_t addr_len = sizeof(packet->addr);
        packet->data.buf_len = recvfrom(handle, (char *) &packet->data.buf, 256, 0, (struct sockaddr *) &packet->addr,
                                        &addr_len);
        if (packet->data.buf_len == SOCKET_ERROR) {
            if (WSAGetLastError() != WSAEWOULDBLOCK) {
                winsock_perror("socks.c: socks_udp_recieve(): failed to recieve packet");
            }
            return 0;
        }
        return 1;
    #endif
}

int socks_udp_destroy(const int handle) {
    if (close(handle) == -1) {
        #if PLATFORM == PLATFORM_UNIX
            perror("socks.c: socks_udp_destroy(): failed to close");
        #else
            winsock_perror("socks.c: socks_udp_destroy(): failed to close");
        #endif
        return 0;
    }
    return 1;
}
