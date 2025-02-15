#ifndef MAIN
    #define MAIN
    #include <netinet/in.h>
    #include <sys/types.h>
    #include <stdint.h>
    #include <raylib.h>

    #include "../../deps/clay/clay.h"

    #include "layout-server-search.c"
    #include "../network/protocol-tcp.c"
#endif


struct AppConfig {
    double target_ping_time;
};

struct AppMainMenu {
    ssize_t active_button;
};

struct AppServerSearch {
    int udp_socket;
    size_t responses_number;
    struct AppServerSearchResponse {
        uint32_t id;
        struct sockaddr_in address;
        double ping_time;
        char name[32];
        size_t player_number;
    } *responses;
    double last_broadcast_time;
};

struct AppLobby {
    struct AppLobbyServer {
        char name[32];
        struct sockaddr_in address;
    } server;
    int udp_socket;
    struct TCPBuffer tcp_buffer;
    size_t clients_num, self_id;
    struct AppLobbyClient {
        char name[32];
        bool ready;
    } *clients;
};

struct App {
    enum AppType {
        AT_MAIN_MENU,
        AT_SERVER_SEARCH,
        AT_LOBBY,
        AT_EXIT,
    } type;

    Font fonts[3];
    struct AppConfig config;
    struct AppMainMenu main_menu;
    struct AppServerSearch server_search;
    struct AppLobby lobby;
};


void app_init_main_menu(struct App *);
void app_init_server_search(struct App *, int);
void app_init_lobby(struct App *, int, struct TCPBuffer, struct AppLobbyServer, size_t);
void app_init_exit(struct App *);
