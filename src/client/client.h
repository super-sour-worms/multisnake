#ifndef MAIN
    #define MAIN
    #include <netinet/in.h>
    #include <sys/types.h>
    #include <stdint.h>
    #include <raylib.h>
#endif


struct ServerSearchResponse {
    uint32_t id;
    struct sockaddr_in address;
    double ping_time;
    char name[32];
    size_t player_number;
};

struct AppConfig {
    double target_ping_time;
};

struct App {
    enum AppType {
        AT_MAIN_MENU,
        AT_SERVER_SEARCH,
        AT_EXIT,
    } type;

    Font fonts[3];
    struct AppConfig config;
    struct AppMainMenu {
        ssize_t active_button;
    } main_menu;
    struct AppServerSearch {
        int udp_socket;
        size_t responses_number;
        struct ServerSearchResponse *responses;
        double last_broadcast_time;
    } server_search;
};


void app_init_main_menu(struct App *self);
void app_init_server_search(struct App *self, int udp_socket);
void app_init_exit(struct App *self);
