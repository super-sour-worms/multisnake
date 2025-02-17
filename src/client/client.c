#include <stdint.h>
#if PLATFORM == PLATFORM_UNIX
    #include "../../deps/raylib-5.5_linux_amd64/include/raylib.h"
#else
    #include "../../deps/raylib-5.5_win64_mingw-w64/include/raylib.h"
#endif
#define CLAY_IMPLEMENTATION
#include "../../deps/clay/clay.h"
#include "../../deps/clay/clay_renderer_raylib.c"


#define MAIN
#include "../snake.c"
#include "../network/socks.c"
#include "../network/protocol-udp.c"
#include "../network/protocol-tcp.c"
#include "client.h"


void config_init(struct AppConfig *config) {
    *config = (struct AppConfig) {
        .target_ping_time = 5,
        .target_time_sync_time = 0.5,
    };
}


void app_init_main_menu(struct App *self) {
    self->type = AT_MAIN_MENU;
    self->main_menu = (struct AppMainMenu) {
        .active_button = -1,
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

int main() {
    socks_init();
    Clay_Raylib_Initialize(1080, 720, "snake", FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI | FLAG_MSAA_4X_HINT
                                               | FLAG_VSYNC_HINT);
    uint64_t clay_min_memory = Clay_MinMemorySize();
    Clay_Arena clay_arena = Clay_CreateArenaWithCapacityAndMemory(clay_min_memory, malloc(clay_min_memory));
    Clay_ErrorHandler clay_error_handler = { Clay__ErrorHandlerFunctionDefault };
    Clay_Initialize(clay_arena, (Clay_Dimensions) { GetScreenWidth(), GetScreenHeight() }, clay_error_handler);

    struct App self;
    app_init_main_menu(&self);
    config_init(&self.config);
    self.fonts[FONT_ID_MAIN16] = LoadFontEx("resources/good-matcha-font/good-matcha.otf", 16, NULL, 0);
    SetTextureFilter(self.fonts[FONT_ID_MAIN16].texture, TEXTURE_FILTER_TRILINEAR);
    self.fonts[FONT_ID_MAIN32] = LoadFontEx("resources/good-matcha-font/good-matcha.otf", 32, NULL, 0);
    SetTextureFilter(self.fonts[FONT_ID_MAIN32].texture, TEXTURE_FILTER_TRILINEAR);
    self.fonts[FONT_ID_MAIN64] = LoadFontEx("resources/good-matcha-font/good-matcha.otf", 64, NULL, 0);
    SetTextureFilter(self.fonts[FONT_ID_MAIN64].texture, TEXTURE_FILTER_TRILINEAR);
    Clay_SetMeasureTextFunction(Raylib_MeasureText, self.fonts);
    Clay_SetPointerState((Clay_Vector2) { 0, 0 }, false);
    app_mainloop(&self);
    socks_destroy();
    return 0;
}
