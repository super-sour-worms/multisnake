#define PLATFORM_NT   1
#define PLATFORM_UNIX 2

#if defined(_WIN32)
    #define PLATFORM PLATFORM_NT
#else
    #define PLATFORM PLATFORM_UNIX
#endif

#include <unistd.h>
#include <stdio.h>
#include <stdbool.h>
#if PLATFORM == PLATFORM_UNIX
    #include <arpa/inet.h>
    #include <fcntl.h>
    #include <ifaddrs.h>
    #include <errno.h>
#else
    #include <stdint.h>
    // i will never support windows i will never support windows i will never support windows i will never support wind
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
    typedef struct tagMSG MSG, *PMSG, *NPMSG, *LPMSG;
    #include <winsock2.h>
    #include <iphlpapi.h>
    #include <ws2tcpip.h>
    #undef PlaySound
#endif


#if PLATFORM == PLATFORM_NT
    // why tf it is not in the winsock?
    void winsock_perror(char *message) {
        int old_error_code = WSAGetLastError(); // Format Message __can__ change wsa error code
        wchar_t *error = NULL; // LMAO WINDOWS STILL DOES NOT SUPPORT UTF8 I AM CRYING
        FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                       NULL, WSAGetLastError(), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPWSTR)&error, 0, NULL);
                       // 2 lines of --freaky-- arguments to get an error message
        fprintf(stderr, "%s: %d %S\n", message, old_error_code, error);
        LocalFree(error); // god knows why string returned by FormatMessageW is heap allocated
    }
    // i fucking hate coding for w*dows
#endif


bool socks_init() {
    #if PLATFORM == PLATFORM_UNIX
        return true;
    #else
        WSADATA wsa_data;
        return WSAStartup(MAKEWORD(2, 2), &wsa_data) == NO_ERROR;
    #endif
}

void socks_destroy() {
    #if PLATFORM == PLATFORM_NT
        WSACleanup();
    #endif
}

// Address
bool socks_address_from_socket(const int handle, struct sockaddr_in *addr) {
    socklen_t len = sizeof(struct sockaddr_in);
    if (getsockname(handle, (struct sockaddr *) addr, &len) < 0) {
        return false;
    }
    return true;
}

struct sockaddr_in socks_address_from_ip4(const uint32_t addr, const uint16_t port) {
    return (struct sockaddr_in) {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(addr),
        .sin_port = htons(port),
    };
}

uint32_t socks_address_ip4_as_int(const struct sockaddr_in addr) {
    if (addr.sin_family != AF_INET) {
        fprintf(stderr, "socks.c: socks_address_get_ip4_int(): address is not IPv4\n");
        return 0;
    }
    return ntohl(addr.sin_addr.s_addr);
}

bool socks_address_ip4_as_str(const struct sockaddr_in addr, char *dest) {
    if (addr.sin_family != AF_INET) {
        fprintf(stderr, "socks.c: socks_address_get_ip4_str(): address is not IPv4\n");
        return false;
    }
    inet_ntop(AF_INET, &addr.sin_addr, dest, sizeof(addr));
    return true;
}

bool socks_address_ip4_from_str(const char *src, struct sockaddr_in *dst) {
    struct sockaddr_in dst_struct;
    if (dst == NULL) {
        dst = &dst_struct;
    }
    int ret = inet_pton(AF_INET, src, dst);
    if (ret == -1) {
        printf("socks.c: socks_address_ip4_from_str()");
    }
    return ret == 1;
}

uint16_t socks_address_get_port(const struct sockaddr_in addr) {
    return ntohs(addr.sin_port);
}


// TCP/UDP
bool socks_set_blocking(const int handle) {
    #if PLATFORM == PLATFORM_UNIX
        if (fcntl(handle, F_SETFL, O_NONBLOCK, 0) == -1) {
            perror("socks.c: socks_set_blocking()");
            return false;
        }
        return true;
    #else
        DWORD val = 0;
        if (ioctlsocket(handle, FIONBIO, &val) == SOCKET_ERROR) {
            winsock_perror("socks.c: socks_set_blocking()");
            return false;
        }
        return true;
    #endif
}

bool socks_set_nonblocking(const int handle) {
    #if PLATFORM == PLATFORM_UNIX
        if (fcntl(handle, F_SETFL, O_NONBLOCK, 1) == -1) {
            perror("socks.c: socks_set_nonblocking()");
            return false;
        }
        return true;
    #else
        DWORD val = 1;
        if (ioctlsocket(handle, FIONBIO, &val) == SOCKET_ERROR) {
            winsock_perror("socks.c: socks_set_nonblocking()");
            return false;
        }
        return true;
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

bool socks_tcp_destroy(int);

int socks_tcp_server_new(const uint16_t port, const int backlog) {
    uint64_t handle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    #if PLATFORM == PLATFORM_UNIX
        if (handle < 0) {
            perror("socks.c: socks_tcp_server_new(): failed to create socket");
            return -1;
        }
    #else
        if (handle == INVALID_SOCKET) {
            winsock_perror("socks.c: socks_tcp_server_new(): failed to create socket");
            return -1;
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
        socks_tcp_destroy(handle);
        return -1;
    }
    if (listen(handle, backlog) < 0) {
        #if PLATFORM == PLATFORM_UNIX
            perror("socks.c: socks_tcp_server_new(): failed to make socket passive");
        #else
            winsock_perror("socks.c: socks_tcp_server_new(): failed to make socket passive");
        #endif
        socks_tcp_destroy(handle);
        return -1;
    }
    return handle;
}

int socks_tcp_server_accept(int handle, struct sockaddr_in *addr) {
    socklen_t addr_size = sizeof(struct sockaddr_in);
    int conn_handle = accept(handle, (struct sockaddr *)addr, &addr_size);
    if (conn_handle < 0) {
        #if PLATFORM == PLATFORM_UNIX
            if (errno != EAGAIN) {
                perror("socks.c: socks_tcp_server_accept(): failed to establish connection");
            }
        #else
            if (WSAGetLastError() != WSAEWOULDBLOCK) {
                winsock_perror("socks.c: socks_tcp_server_accept(): failed to establish connection");
            }
        #endif
        return -1;
    }
    return conn_handle;
}

int socks_tcp_client_new(const struct sockaddr_in address) {
    uint64_t handle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    #if PLATFORM == PLATFORM_UNIX
        if (handle <= 0) {
            perror("socks.c: socks_tcp_client_new(): failed to create socket");
            return -1;
        }
    #else
        if (handle == INVALID_SOCKET) {
            winsock_perror("socks.c: socks_tcp_client_new(): failed to create socket");
            return -1;
        }
    #endif
    if (connect(handle, (const struct sockaddr*) &address, sizeof(address)) < 0) {
        #if PLATFORM == PLATFORM_UNIX
            perror("socks.c: socks_tcp_client_new(): failed to connect");
        #else
            winsock_perror("socks.c: socks_tcp_client_new(): failed to connect");
        #endif
        socks_tcp_destroy(handle);
        return -1;
    }
    return handle;
}

ssize_t socks_tcp_send(const int handle, void *data, size_t data_len) {
    #if PLATFORM == PLATFORM_UNIX
        ssize_t sent_len = send(handle, data, data_len, MSG_NOSIGNAL);
    #else
        ssize_t sent_len = send(handle, data, data_len, 0); // TODO test this on windows
    #endif
    if (sent_len != (ssize_t) data_len) {
        #if PLATFORM == PLATFORM_UNIX
            perror("socks.c: socks_tcp_send(): failed to send data");
            if (errno == EPIPE || errno == ECONNRESET) {
                return -1;
            }
        #else
            winsock_perror("socks.c: socks_tcp_send(): failed to send data");
            if (WSAGetLastError() == WSAECONNRESET || WSAGetLastError() == WSAECONNABORTED) {
                return -1;
            }
        #endif
        return 0;
    }
    return 1;
}

ssize_t socks_tcp_recieve(const int handle, char *data, size_t buf_size) {
    #if PLATFORM == PLATFORM_UNIX
        ssize_t read_len = recv(handle, data, buf_size, MSG_NOSIGNAL);
    #else
        ssize_t read_len = recv(handle, data, buf_size, 0);
    #endif
    if (read_len == -1) {
        #if PLATFORM == PLATFORM_UNIX
            if (errno == EAGAIN) {
                return 0;
            } else if (errno == EPIPE || errno == ECONNRESET) {
                perror("socks.c: socks_tcp_recieve(): failed to recieve packet");
                return -2;
            } else {
                perror("socks.c: socks_tcp_recieve(): failed to recieve packet");
                return -1;
            }
        #else
            if (WSAGetLastError() == WSAEWOULDBLOCK) {
                return 0;
            } else if (WSAGetLastError() == WSAECONNRESET || WSAGetLastError() == WSAECONNABORTED) {
                winsock_perror("socks.c: socks_tcp_recieve(): failed to recieve packet");
                return -2;
            } else {
                winsock_perror("socks.c: socks_tcp_recieve(): failed to recieve packet");
                return -1;
            }
        #endif
    }
    return read_len;
}

bool socks_tcp_destroy(const int handle) {
    #if PLATFORM == PLATFORM_UNIX
        if (close(handle) == -1) {
            perror("socks.c: socks_tcp_destroy(): failed to close");
            return false;
        }
    #else
        if (closesocket(handle) == -1) {
            winsock_perror("socks.c: socks_tcp_destroy(): failed to close");
            return false;
        }
    #endif
    return true;
}


// UDP
struct Packet {
    struct PacketData data;
    struct sockaddr_in addr;
};

bool socks_udp_destroy(int);

int socks_udp_new(const uint16_t port) {
    uint64_t handle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    #if PLATFORM == PLATFORM_UNIX
        if (handle < 0) {
            perror("socks.c: socks_udp_new(): failed to create socket");
            return -1;
        }
    #else
        if (handle == INVALID_SOCKET) {
            winsock_perror("socks.c: socks_udp_new(): failed to create socket");
            return -1;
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
        socks_udp_destroy(handle);
        return -1;
    }
    return handle;
}

bool socks_udp_disallow_broadcast(const int handle) {
    #if PLATFORM == PLATFORM_UNIX
        int broadcast = false; // TODO try to make broadcast bool
        if (setsockopt(handle, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast)) != 0) {
            perror("socks.c: socks_udp_allow_broadcast()");
            return false;
        }
        return true;
    #else
        DWORD broadcast = 0;
        if (setsockopt(handle, SOL_SOCKET, SO_BROADCAST, (char *) &broadcast, sizeof(broadcast)) != 0) {
            winsock_perror("socks.c: socks_udp_allow_broadcast()");
            return false;
        }
        return true;
    #endif
}

bool socks_udp_allow_broadcast(const int handle) {
    #if PLATFORM == PLATFORM_UNIX
        int broadcast = true;
        if (setsockopt(handle, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast)) != 0) {
            perror("socks.c: socks_udp_allow_broadcast()");
            return false;
        }
        return true;
    #else
        DWORD broadcast = 1;
        if (setsockopt(handle, SOL_SOCKET, SO_BROADCAST, (char *) &broadcast, sizeof(broadcast)) != 0) {
            winsock_perror("socks.c: socks_udp_allow_broadcast()");
            return false;
        }
        return true;
    #endif
}

bool socks_udp_send(const int handle, const struct Packet *packet) {
    ssize_t sent_len = sendto(handle, packet->data.buf, packet->data.buf_len, 0, (struct sockaddr *) &packet->addr, sizeof(packet->addr));
    if (sent_len != (ssize_t) packet->data.buf_len) {
        #if PLATFORM == PLATFORM_UNIX
            perror("socks.c: socks_udp_send(): failed to send packet");
        #else
            winsock_perror("socks.c: socks_udp_send(): failed to send packet");
        #endif
        return false;
    }
    return true;
}

bool socks_udp_recieve(const int handle, struct Packet *packet) {
    #if PLATFORM == PLATFORM_UNIX
        socklen_t addr_len = sizeof(packet->addr);
        packet->data.buf_len = recvfrom(handle, &packet->data.buf, 256, 0, (struct sockaddr *) &packet->addr,
                                        &addr_len);
        if ((ssize_t) packet->data.buf_len == -1) {
            if (errno != EAGAIN) {
                perror("socks.c: socks_udp_recieve(): failed to recieve packet");
            }
            return false;
        }
        return true;
    #else
        socklen_t addr_len = sizeof(packet->addr);
        packet->data.buf_len = recvfrom(handle, (char *) &packet->data.buf, 256, 0, (struct sockaddr *) &packet->addr,
                                        &addr_len);
        if (packet->data.buf_len == SOCKET_ERROR) {
            if (WSAGetLastError() != WSAEWOULDBLOCK) {
                winsock_perror("socks.c: socks_udp_recieve(): failed to recieve packet");
            }
            return false;
        }
        return true;
    #endif
}


bool socks_udp_broadcast(const int handle, uint16_t port, const struct PacketData data) {
    #if PLATFORM == PLATFORM_UNIX
        struct ifaddrs *addresses , *curr_address;
        if (getifaddrs(&addresses) == -1) {
            return false;
        }
        bool success = true;
        struct Packet packet = { .data = data };
        for (curr_address = addresses; curr_address != NULL; curr_address = curr_address->ifa_next) {
            if (curr_address->ifa_addr->sa_family != AF_INET) {
                continue;
            }
            struct sockaddr_in *curr_addr_in = (struct sockaddr_in *) curr_address->ifa_addr;
            packet.addr = *curr_addr_in;
            struct sockaddr_in *netmask = (struct sockaddr_in *) curr_address->ifa_netmask;
            packet.addr.sin_addr.s_addr |= ~netmask->sin_addr.s_addr;
            packet.addr.sin_port = htons(port);
            if (!socks_udp_send(handle, &packet)) {
                success = false;
            }
        }
        freeifaddrs(addresses);
        return success;
    #else
        size_t i = 0;
        DWORD err = 0;
        ULONG buflen = 16384;
        IP_ADAPTER_ADDRESSES *adapters, *curr_adapter;
        do {
            adapters = malloc(buflen);
            if (adapters == NULL) {
                fprintf(stderr, "socks_udp_broadcast(): failed to alloc buffer\n");
                return false;
            }
            err = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_PREFIX, NULL, adapters, &buflen);
            if (err == ERROR_BUFFER_OVERFLOW) {
                free(adapters);
                adapters = NULL;
            } else {
                break;
            }
            i++;
        } while ((err == ERROR_BUFFER_OVERFLOW) && (i < 4));
        struct Packet packet = { .data = data };
        bool success = true;
        for (curr_adapter = adapters; curr_adapter != NULL; curr_adapter = curr_adapter->Next) {
            PIP_ADAPTER_UNICAST_ADDRESS address;
            for (address = curr_adapter->FirstUnicastAddress; address != NULL; address = address->Next) {
                ULONG mask;
                ConvertLengthToIpv4Mask(address->OnLinkPrefixLength, &mask);
                packet.addr = *(struct sockaddr_in *) address->Address.lpSockaddr;
                packet.addr.sin_addr.s_addr = packet.addr.sin_addr.s_addr | ~mask;
                packet.addr.sin_port = htons(port);
                if (!socks_udp_send(handle, &packet)) {
                    success = false;
                }
            }
        }
        free(adapters);
        return success;
    #endif
}

bool socks_udp_destroy(const int handle) {
    if (close(handle) == -1) {
        #if PLATFORM == PLATFORM_UNIX
            perror("socks.c: socks_udp_destroy(): failed to close");
        #else
            winsock_perror("socks.c: socks_udp_destroy(): failed to close");
        #endif
        return false;
    }
    return true;
}
