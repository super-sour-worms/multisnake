// #include <bits/getopt_core.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#if PLATFORM == PLATFORM_UNIX
    #include "../../deps/raylib-5.5_linux_amd64/include/raylib.h"
#else
    #include "../../deps/raylib-5.5_win64_mingw-w64/include/raylib.h"
#endif
#define CLAY_IMPLEMENTATION
#include "../../deps/clay/clay.h"
#include "../../deps/clay/clay_renderer_raylib.c"
#include "../../deps/tomlc99/toml.h"


#define MAIN
#include "../snake.c"
#include "../network/socks.c"
#include "../network/protocol-udp.c"
#include "../network/protocol-tcp.c"
#include "client.h"


void app_config_read(struct AppConfig *config) {
    config->target_ping_time = 2;
    config->target_time_sync_time = 0.5;
    strcpy(config->name, "player-no-name-placeholder");

    FILE *fp = fopen("../client-settings.toml", "r");
    if (fp == NULL) {
        perror("failed to open ../client-settings.toml");
        return;
    }
    char errbuf[256];
    toml_table_t *conf_table = toml_parse_file(fp, errbuf, sizeof(errbuf));
    fclose(fp);
    toml_datum_t name = toml_string_in(conf_table, "name");
    if (name.ok) {
        if (strlen(name.u.s) > 31) {
            fprintf(stderr, "self name is too long\n");
            strcpy(config->name, "too-long-name-placeholder");
        } else {
            strcpy(config->name, name.u.s);
        }
    }
    free(name.u.s);
    toml_free(conf_table);
}


void app_init_main_menu(struct App *self) {
    self->type = AT_MAIN_MENU;
    self->main_menu = (struct AppMainMenu) {
        .active_button = -1,
    };
}

void app_init_settings(struct App *self) {
    self->type = AT_SETTINGS;
    self->settings = (struct AppSettings) {
        .name_field = "",
    };
}

void app_init_server_search(struct App *self, int udp_socket) {
    self->type = AT_SERVER_SEARCH;
    self->server_search = (struct AppServerSearch) {
        .udp_socket = udp_socket,
        .responses_number = 0,
        .responses = malloc(0),
        .last_broadcast_time = GetFrameTime() - self->config.target_ping_time,
    };
}

void app_init_lobby(struct App *self, int udp_socket, struct AppServer server, size_t self_id) {
    self->type = AT_LOBBY;
    self->lobby = (struct AppLobby) {
        .udp_socket = udp_socket,
        .server = server,
        .self_id = self_id,
        .clients_num = 0,
        .clients = malloc(0),
    };
}

void app_init_multiplayer(struct App *self, int udp_socket, struct AppServer server, size_t self_id,
                          struct SnakeGame game, char *client_names) {
    struct History history = protocol_history_new();
    history.state = game;
    self->type = AT_MULTIPLAYER;
    self->multiplayer = (struct AppMultiplayer) {
        .udp_socket = udp_socket,
        .server = server,
        .self_id = self_id,
        .history = history,
        .tick = game.tick,
        .client_names = client_names,
    };
}

void app_init_results(struct App *self, int udp_socket, struct AppServer server, size_t self_id,
                      struct StCEventEndingGame results, char *client_names) {
    self->type = AT_RESULTS;
    self->results = (struct AppResults) {
        .udp_socket = udp_socket,
        .server = server,
        .self_id = self_id,
        .results = results,
        .client_names = client_names,
    };
}

void app_init_exit(struct App *self) {
    self->type = AT_EXIT;
}

#include "ui.c"
#include "layout-main-menu.c"
#include "layout-settings.c"
#include "layout-server-search.c"
#include "layout-lobby.c"
#include "layout-multiplayer.c"
#include "layout-results.c"

void app_mainloop(struct App *self) {
    while (!WindowShouldClose()) {
        Clay_SetLayoutDimensions((Clay_Dimensions) { GetScreenWidth(), GetScreenHeight() });
        Vector2 mouse_position = GetMousePosition();
        Clay_SetPointerState((Clay_Vector2) { mouse_position.x, mouse_position.y }, IsMouseButtonDown(0));
        Vector2 scroll_delta = GetMouseWheelMoveV();
        Clay_UpdateScrollContainers(true, (Clay_Vector2) { scroll_delta.x, scroll_delta.y }, GetFrameTime());
        freeing_query_free(&freeing_query);
        switch (self->type) {
            case AT_MAIN_MENU:
                app_update_as_main_menu(self);
                break;
            case AT_SETTINGS:
                app_update_as_settings(self);
                break;
            case AT_SERVER_SEARCH:
                app_update_as_server_search(self);
                break;
            case AT_LOBBY:
                app_update_as_lobby(self);
                break;
            case AT_MULTIPLAYER:
                app_update_as_multiplayer(self);
                break;
            case AT_RESULTS:
                app_update_as_results(self);
                break;
            case AT_EXIT:
                freeing_query_free(&freeing_query);
                return;
                break;
            }
    }
}

bool app_connect_to_server(struct App *self, int udp_socket, struct AppServer server) {
    int tcp_socket = socks_tcp_client_new(server.address);
    socks_set_nonblocking(tcp_socket);
    server.tcp_buffer = protocol_tcp_buffer_new(tcp_socket);
    struct sockaddr_in self_udp_addr;
    socks_address_from_socket(udp_socket, &self_udp_addr);
    char message[64];
    sprintf(message, "udp_port=%u\nname=%s\n", socks_address_get_port(self_udp_addr), "client name placeholder");
    if (socks_tcp_send(server.tcp_buffer.sock, message, strlen(message) + 1) != 1) {
        fprintf(stderr, "app_server_search_connect_callback(): failed to send connection request\n");
        return false;
    }

    struct StCEvent accepted_event;
    bool recivied_event = false;
    for (int i = 0; i < 1000; i++) {
        if (protocol_stc_recieve_event(udp_socket, &accepted_event)
            && accepted_event.type == SCET_ACCEPT) {
            recivied_event = true;
            break;
        }
        usleep(1000);
    }
    if (!recivied_event) {
        fprintf(stderr, "app_server_search_connect_callback(): connect acception timed out\n");
        return false;
    }
    app_init_lobby(self, self->server_search.udp_socket, server, accepted_event.accept.id);
    return true;
}

int main(int argc, char **argv) {
    socks_init();
    Clay_Raylib_Initialize(1080, 720, "snake", FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI | FLAG_MSAA_4X_HINT
                                               | FLAG_VSYNC_HINT);
    uint64_t clay_min_memory = Clay_MinMemorySize();
    Clay_Arena clay_arena = Clay_CreateArenaWithCapacityAndMemory(clay_min_memory, malloc(clay_min_memory));
    Clay_ErrorHandler clay_error_handler = { Clay__ErrorHandlerFunctionDefault };
    Clay_Initialize(clay_arena, (Clay_Dimensions) { GetScreenWidth(), GetScreenHeight() }, clay_error_handler);

    struct App self;
    app_config_read(&self.config);
    self.fonts[FONT_ID_MAIN16] = LoadFontEx("../resources/good-matcha-font/good-matcha.otf", 16, NULL, 0);
    SetTextureFilter(self.fonts[FONT_ID_MAIN16].texture, TEXTURE_FILTER_TRILINEAR);
    self.fonts[FONT_ID_MAIN32] = LoadFontEx("../resources/good-matcha-font/good-matcha.otf", 32, NULL, 0);
    SetTextureFilter(self.fonts[FONT_ID_MAIN32].texture, TEXTURE_FILTER_TRILINEAR);
    self.fonts[FONT_ID_MAIN64] = LoadFontEx("../resources/good-matcha-font/good-matcha.otf", 64, NULL, 0);
    SetTextureFilter(self.fonts[FONT_ID_MAIN64].texture, TEXTURE_FILTER_TRILINEAR);
    Clay_SetMeasureTextFunction(Raylib_MeasureText, self.fonts);
    Clay_SetPointerState((Clay_Vector2) { 0, 0 }, false);

    char opt;
    char *serv_addr_str = NULL;
    while ((opt = getopt(argc, argv, "c:n:")) != -1) {
        switch (opt) {
            case 'c':
                serv_addr_str = optarg;
                break;
            case 'n': {
                if (strlen(optarg) > 31) {
                    fprintf(stderr, "name is too long (%lu bytes), max name len is 31", strlen(optarg));
                    return 1;
                }
                strcpy(self.config.name, optarg);
                break;
            }
            default:
                fprintf(stderr, "invalid argument: %c\n", opt);
                break;
        }
    }
    if (serv_addr_str == NULL) {
        app_init_main_menu(&self);
    } else {
        int udp_socket = socks_udp_new(0);
        socks_udp_allow_broadcast(udp_socket);
        socks_set_nonblocking(udp_socket);

        struct sockaddr_in serv_addr = {
            .sin_family = AF_INET,
            .sin_port = htons(SERVER_PORT),
        };
        if (!socks_address_ip4_from_str(serv_addr_str, &serv_addr)) {
            fprintf(stderr, "invalid server ip address %s\n", serv_addr_str);
            return 1;
        }
        struct AppServer server = {
            .address = serv_addr,
        };
        struct CtSEvent get_name_req = {
            .type = CSET_SERVER_SEARCH,
            .server_search.time = 0,
        };
        bool recieved_name = false;
        protocol_cts_send_event(udp_socket, server.address, get_name_req);
        for (int i = 0; i < 1000; i++) {
            struct StCEvent resp_event;
            if (protocol_stc_recieve_event(udp_socket, &resp_event) && resp_event.type == SCET_IDENTIFICATION) {
                memcpy(server.name, resp_event.identification.name, 32);
                recieved_name = true;
            }
            usleep(1000);
        }
        if (!recieved_name) {
            fprintf(stderr, "server name request timed out\n");
            return 1;
        }
        app_connect_to_server(&self, udp_socket, server);
    }
    app_mainloop(&self);
    socks_destroy();
    return 0;
}
