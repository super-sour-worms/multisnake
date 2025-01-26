static const double TARGET_FPS = 60;
static const double TARGET_UPDATE_FREQ = 6;
static const double TARGET_UPDATE_TIME = 1 / TARGET_UPDATE_FREQ;
static const int SCREEN_WIDTH = 1080;
static const int SCREEN_HEIGHT = 720;
static const int SERVER_SEARCH_BROADCAST_UPDATE = 5;


#include "snake.c"
#include "network/protocol.c"
#include <stdio.h>
#include <time.h>

#include <raylib.h>
#define RAYGUI_IMPLEMENTATION
#include "../include/raygui.h"


// Input
enum Dir get_keyboard_dir() {
    int key;
    enum Dir dir;
    while ((key = GetKeyPressed()) != 0) {
        switch (key) {
            case KEY_RIGHT:
                dir = D_RIGHT;
                break;
            case KEY_DOWN:
                dir = D_DOWN;
                break;
            case KEY_LEFT:
                dir = D_LEFT;
                break;
            case KEY_UP:
                dir = D_UP;
                break;
        }
    }
    return dir;
}


// Gui
Rectangle gui_center_rect(Rectangle rect) {
    return (Rectangle) {
        rect.x - (rect.width / 2),
        rect.y - (rect.height / 2),
        rect.width,
        rect.height,
    };
}

void gui_draw_centred_text(char *text, int x, int y, int size, Color color) {
    Font font = GuiGetFont();
    Vector2 text_size = MeasureTextEx(font, text, size, (float)size / 10);
    x -= text_size.x / 2;
    y -= text_size.y / 2;
    DrawTextEx(font, text, (Vector2){x, y}, size, (float)size / 10, color);
}

int gui_get_cell_size(const Vec2u16 *world_size) {
    int max_world_dim = MAX(world_size->x, world_size->y);
    int min_screen_dim = MIN(GetScreenWidth(), GetScreenHeight());
    return min_screen_dim / max_world_dim;
}

Rectangle gui_get_drawable_rect(const Vec2u16 *world_size) {
    int cell_size = gui_get_cell_size(world_size);
    int offset_x = (GetScreenWidth() - (cell_size * world_size->x));
    int offset_y = (GetScreenHeight() - (cell_size * world_size->y));
    return (Rectangle){
        (int)(offset_x / 2),
        (int)(offset_y / 2),
        GetScreenWidth() - offset_x,
        GetScreenHeight() - offset_y,
    };
}

Rectangle gui_get_cell_rect(Vec2u16 *pos, const Vec2u16 *world_size) {
    int cell_size = gui_get_cell_size(world_size);
    Rectangle drawable = gui_get_drawable_rect(world_size);
    return (Rectangle){
        pos->x * cell_size + drawable.x,
        pos->y * cell_size + drawable.y,
        cell_size,
        cell_size,
    };
}


// Color
Color color_linterp(Color a, Color b, float perc) {
    float inv_perc = 1 - perc;
    return (Color){
        a.r * perc + b.r * inv_perc,
        a.g * perc + b.g * inv_perc,
        a.b * perc + b.b * inv_perc,
        a.a * perc + b.a * inv_perc,
    };
}

Color color_get_apple_color(const struct Apple *self) {
    switch (self->color) {
        case 0:
            return RED;
        case 1:
            return GREEN;
        case 2:
            return DARKBLUE;
        case 3:
            return VIOLET;
        default:
            return BLACK;
    }
}


// App state
enum AppState {
    AS_MAIN_MENU,
    AS_SERVER_SEARCH,
    AS_CONNECTING,
    AS_GAME,
    AS_GAMEOVER,
    AS_EXIT,
};

struct FoundServer {
    char name[32];
    struct sockaddr_in addr;
};

// App
struct App {
    enum AppState state;
    union {
        struct AppServerSearch {
            int udp_socket;
            int servers_found;
            struct FoundServer *servers;
            time_t last_broadcast;
            Vector2 scroll;
        } server_search;
        struct AppConnecting {
            int udp_socket;
            struct sockaddr_in addr;
        } connecting;
        struct AppGame {
            struct SnakeGame snakegame;
            double last_update_time;
        } game;
    };
};

struct App app_new() {
    return (struct App) {
        .state = AS_MAIN_MENU,
    };
}

void app_mainmenu(struct App *self) {
    int half_width = GetScreenWidth() / 2, half_height = GetScreenHeight() / 2;
    BeginDrawing();
        ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));
        gui_draw_centred_text("multisnake", half_width, (half_height - 45) / 3, 50, RED);
        gui_draw_centred_text("school project written in c, using raylib+raygui, and bsd sockets",
                              half_width, (half_height - 45) * 2 / 3, 20, GRAY);
        if (GuiButton(gui_center_rect((Rectangle){half_width, half_height - 60, 180, 30}), "#131#singleplayer")) {
            self->state = AS_GAME;
            self->game.snakegame = snakegame_new();
            self->game.last_update_time = GetTime();
            snakegame_init(&self->game.snakegame, 3);
        }
        if (GuiButton(gui_center_rect((Rectangle){half_width, half_height, 180, 30}), "#172#multiplayer")) {
            self->state = AS_SERVER_SEARCH;
            self->server_search.scroll = (Vector2) {0, 0};
            self->server_search.udp_socket = socks_udp_new(0);
            socks_udp_set_nonblocking(self->server_search.udp_socket);
            socks_udp_allow_broadcast(self->server_search.udp_socket);
            self->server_search.servers_found = 0;
            self->server_search.servers = malloc(0);
            self->server_search.last_broadcast = 0;
        }
        if (GuiButton(gui_center_rect((Rectangle){half_width, half_height + 60, 80, 30}), "#159#exit")) {
            self->state = AS_EXIT;
        }
        gui_draw_centred_text("lspvpsko game", half_width, GetScreenHeight() - 60, 10, LIGHTGRAY);
    EndDrawing();
}

int is_server_new(struct AppServerSearch *server_search, struct sockaddr_in *addr) {
    for (int i = 0; i < server_search->servers_found; i++) {
        if (!memcmp(&server_search->servers[i].addr, addr, sizeof(*addr))) {
            return false;
        }
    }
    return true;
}

void app_server_search(struct App *self) {
    if (time(NULL) - self->server_search.last_broadcast > SERVER_SEARCH_BROADCAST_UPDATE) {
        protocol_cts_send_event(self->server_search.udp_socket, socks_address_from_ip4(INADDR_BROADCAST, SERVER_PORT),
                                (struct CtSEvent) { .type = CSET_SERVER_SEARCH });
        self->server_search.last_broadcast = time(NULL);
    }
    
    struct SignedPacket packet;
    if (socks_udp_recieve(self->server_search.udp_socket, &packet) == 1) {
        struct StCEvent event;
        if (protocol_stc_deserialize_packet(&packet, &event) == 1 && event.type == SCET_IDENTIFICATION) {
            if (is_server_new(&self->server_search, &packet.addr)) {
                self->server_search.servers =
                    realloc(self->server_search.servers,
                            (self->server_search.servers_found + 1) * sizeof(struct FoundServer));
                self->server_search.servers[self->server_search.servers_found].addr = event.address;
                strcpy(self->server_search.servers[self->server_search.servers_found].name, event.identification.name);
                self->server_search.servers_found += 1;
            }
        }
    }
    int width = GetScreenWidth(), height = GetScreenHeight();
    BeginDrawing();
        if (GuiButton((Rectangle) {(float)width / 2 - 75, height - 34, 150, 32}, "#100#mainmenu")) {
            self->state = AS_MAIN_MENU;
            socks_udp_destroy(self->server_search.udp_socket);
            free(self->server_search.servers);
        }
        ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));
        Rectangle view;
        GuiScrollPanel((Rectangle) {0, 0, width, height - 36}, "servers",
                       (Rectangle) {0, 0, width - 2, 32 * self->server_search.servers_found + 8},
                       &self->server_search.scroll, &view);
        if (self->server_search.servers_found == 0) {
            gui_draw_centred_text("LOOKING FOR SERVERS", width / 2, height / 2, 30, GRAY);
        } else {
            for (int i = 0; i < self->server_search.servers_found; i++) {
                Rectangle button_bounds = {view.x + 4, view.y + self->server_search.scroll.y + (34 * i) + 4, view.width - 8, 32};
                char ip_string[32];
                socks_address_get_ip4_str(self->server_search.servers[i].addr, ip_string);
                char button_text[64];
                uint16_t port = socks_address_get_port(self->server_search.servers[i].addr);
                if (port == SERVER_PORT) {
                    sprintf(button_text, "%s (%s)", self->server_search.servers[i].name, ip_string);
                } else {
                    sprintf(button_text, "%s (%s:%d)", self->server_search.servers[i].name, ip_string, port);
                }
                if (GuiButton(button_bounds, button_text)) {
                    free(self->server_search.servers);
                    struct sockaddr_in address = self->server_search.servers[i].addr;
                    int udp_socket = self->server_search.udp_socket;
                    self->state = AS_CONNECTING;
                    self->connecting.addr = address;
                    self->connecting.udp_socket = udp_socket;
                    socks_udp_disallow_broadcast(self->connecting.udp_socket);
                    break;
                }
            }
        }
    EndDrawing();
}

void app_connecting(struct App *self) {
    int half_width = GetScreenWidth() / 2, half_height = GetScreenHeight() / 2;
    BeginDrawing();
        ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));
        gui_draw_centred_text("connecting...", half_width, half_height, 40, GRAY);
    EndDrawing();

    socks_tcp_new_client(0, self->connecting.addr);
}

void app_draw_game(struct App *self) {
    BeginDrawing();
        ClearBackground(DARKGRAY);
        DrawRectangleRec(gui_get_drawable_rect(&self->game.snakegame.world_size), LIGHTGRAY);
        for (int x = 0; x < self->game.snakegame.world_size.x; x++)
            for (int y = 0; y < self->game.snakegame.world_size.y; y++) {
                Vec2u16 pos = {x, y};
                Rectangle rect = gui_get_cell_rect(&pos, &self->game.snakegame.world_size);
                DrawRectangleRec((Rectangle){rect.x, rect.y, rect.width - 1, rect.height - 1}, RAYWHITE);
            }
        for (int i = 0; i < self->game.snakegame.snake.len; i++) {
            float perc = (float)i / (self->game.snakegame.snake.len - 1);
            Color seg_color = color_linterp((Color){0, 56, 168, 255}, (Color){214, 2, 112, 255}, perc);
            DrawRectangleRec(gui_get_cell_rect(&self->game.snakegame.snake.pos[i], &self->game.snakegame.world_size), seg_color);
        }
        for (int i = 0; i < self->game.snakegame.apple_num; i++) {
            DrawRectangleRec(gui_get_cell_rect(&self->game.snakegame.apples[i].pos, &self->game.snakegame.world_size),
                             color_get_apple_color(&self->game.snakegame.apples[i]));
        }
    EndDrawing();
}

void app_gameover(struct App *self) {
    int half_width = GetScreenWidth() / 2;
    int half_height = GetScreenHeight() / 2;
    BeginDrawing();
        ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));
        if (GuiButton(gui_center_rect((Rectangle){half_width, half_height - 30, 180, 30}), "#211#restart")
            || IsKeyPressed(KEY_ENTER)) {
            self->game.last_update_time = GetTime();
            snakegame_init(&self->game.snakegame, 3);
            self->state = AS_GAME;
        }
        if (GuiButton(gui_center_rect((Rectangle){half_width, half_height + 30, 180, 30}), "#100#mainmenu")) {
            snakegame_destroy(&self->game.snakegame);
            self->state = AS_MAIN_MENU;
        }
    EndDrawing();
}


int main() {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "snake");
    SetTargetFPS(TARGET_FPS);
    SetWindowMinSize(480, 360);
    srand(time(NULL));
    struct App app = app_new();
    GuiSetStyle(DEFAULT, TEXT_SIZE, 20);
    GuiSetStyle(DEFAULT, TEXT_SPACING, 4);

    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_F11)) {
            if (IsWindowFullscreen()) {
                SetWindowSize(SCREEN_WIDTH, SCREEN_HEIGHT);
            } else {
                int monitor = GetCurrentMonitor();
                SetWindowSize(GetMonitorWidth(monitor), GetMonitorHeight(monitor));
            }
            ToggleFullscreen();
        }
        switch (app.state) {
            case AS_MAIN_MENU:
                app_mainmenu(&app);
                break;
            case AS_SERVER_SEARCH:
                app_server_search(&app);
                break;
            case AS_CONNECTING:
                app_connecting(&app);
                break;
            case AS_GAME:
                snake_update_dir(&app.game.snakegame.snake, get_keyboard_dir());
                if (GetTime() - app.game.last_update_time >= TARGET_UPDATE_TIME) {
                    if (snakegame_update(&app.game.snakegame)) {
                        app.state = AS_GAMEOVER;
                    }
                    app_draw_game(&app);
                    app.game.last_update_time = GetTime();
                } else {
                    PollInputEvents();
                }
                break;
            case AS_GAMEOVER:
                app_gameover(&app);
                break;
            case AS_EXIT:
                goto exit;
            }
    }

    exit:
    CloseWindow();
    return 0;
}
