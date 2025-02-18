#ifndef MAIN
    #define MAIN
    #include <netinet/in.h>
    #include <sys/types.h>
    #include <stdint.h>
    #include <raylib.h>

    #include "../../deps/clay/clay.h"

    #include "../snake.c"
    #include "../network/protocol-udp.c"
    #include "../network/protocol-tcp.c"
    #include "layout-server-search.c"
#endif


struct AppConfig {
    double target_ping_time, target_time_sync_time;
    char name[32];
};

struct AppServer {
    char name[32];
    struct sockaddr_in address;
    struct TCPBuffer tcp_buffer;
};


struct AppMainMenu {
    ssize_t active_button;
};

struct AppSettings {
    char name_field[32];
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
    struct AppServer server;
    int udp_socket;
    size_t clients_num, self_id;
    struct AppLobbyClient {
        char name[32];
        bool ready;
    } *clients;
};

struct AppMultiplayer {
    struct AppServer server;
    int udp_socket;
    size_t self_id;
    struct History history;
    uint16_t tick;
    double last_tick_time, last_time_sync_time;
    char *client_names;
};

struct AppResults {
    int udp_socket;
    struct AppServer server;
    size_t self_id;
    struct StCEventEndingGame results;
    char *client_names;
};

struct App {
    enum AppType {
        AT_MAIN_MENU,
        AT_SETTINGS,
        AT_SERVER_SEARCH,
        AT_LOBBY,
        AT_MULTIPLAYER,
        AT_RESULTS,
        AT_EXIT,
    } type;

    Font fonts[3];
    struct AppConfig config;
    struct AppMainMenu main_menu;
    struct AppSettings settings;
    struct AppServerSearch server_search;
    struct AppLobby lobby;
    struct AppMultiplayer multiplayer;
    struct AppResults results;
};


void app_init_main_menu(struct App *);
void app_init_settings(struct App *);
void app_init_server_search(struct App *, int);
void app_init_lobby(struct App *, int, struct AppServer, size_t);
void app_init_multiplayer(struct App *, int, struct AppServer, size_t, struct SnakeGame, char *);
void app_init_results(struct App *, int, struct AppServer, size_t, struct StCEventEndingGame, char *);
void app_init_exit(struct App *);
