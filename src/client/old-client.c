static const double TARGET_FPS = 60;
static const int SCREEN_WIDTH = 1080;
static const int SCREEN_HEIGHT = 720;
static const int SERVER_SEARCH_BROADCAST_UPDATE = 5;

#define CIMPLE_TARGET_FREQ 55


#include <time.h>
#include "../../deps/cimple-profiler/cimple-profiler.c"
#include "../network/socks.c"
#include "../snake.c"
#include "../network/protocol-udp.c"
#include "../network/protocol-tcp.c"

#if PLATFORM == PLATFORM_UNIX
    #include "../../deps/raylib-5.5_linux_amd64/include/raylib.h"
#else
    #include "../../deps/raylib-5.5_win64_mingw-w64/include/raylib.h"
#endif

#define RAYGUI_IMPLEMENTATION
#include "../../deps/raygui/raygui.h"


// Input
bool get_keyboard_dir(enum Dir *dir) {
    int key;
    while ((key = GetKeyPressed()) != 0) {
        switch (key) {
            case KEY_RIGHT:
                *dir = D_RIGHT;
                return true;
            case KEY_DOWN:
                *dir = D_DOWN;
                return true;
            case KEY_LEFT:
                *dir = D_LEFT;
                return true;
            case KEY_UP:
                *dir = D_UP;
                return true;
        }
    }
    return false;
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

int gui_get_cell_size(const Vec2i16 *world_size) {
    int max_world_dim = MAX(world_size->x, world_size->y);
    int min_screen_dim = MIN(GetScreenWidth(), GetScreenHeight());
    return min_screen_dim / max_world_dim;
}

Rectangle gui_get_drawable_rect(const Vec2i16 *world_size) {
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

Rectangle gui_get_cell_rect(Vec2i16 *pos, const Vec2i16 *world_size) {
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
            return (Color) {0, 0, 0, 0};
        case 1:
            return RED;
        case 2:
            return GREEN;
        case 3:
            return DARKBLUE;
        case 4:
            return VIOLET;
        default:
            return BLACK;
    }
}


// App state
enum AppState {
    AS_MAIN_MENU,
    AS_SINGLEPLAYER,
    AS_GAMEOVER,
    AS_SERVER_SEARCH,
    AS_CONNECTING,
    AS_LOBBY,
    AS_MULTIPLAYER,
    AS_EXIT,
};

struct FoundServer {
    char name[32];
    uint32_t id;
    struct sockaddr_in addr;
};

// App
struct App {
    enum AppState state;
    union {
        struct AppSinglePlayer {
            struct SnakeGame snakegame;
            double last_update_time;
        } singleplayer;
        struct AppServerSearch {
            int udp_socket;
            size_t server_counter;
            struct FoundServer *servers;
            double last_broadcast;
            Vector2 scroll;
            char *manual_ip_field;
        } server_search;
        struct AppConnecting {
            int tcp_socket, udp_socket;
            struct sockaddr_in addr;
            char server_name[32];
        } connecting;
        struct AppLobby {
            int udp_socket;
            struct TCPBuffer tcp_buffer;
            struct sockaddr_in server_addr;
            size_t self_id, clients_num;
            bool *clients_ready;
            char server_name[32], *client_names;
            Vector2 scroll;
        } lobby;
        struct AppMultiplayer {
            struct History history;
            uint16_t tick;
            struct sockaddr_in serv_addr;
            struct TCPBuffer tcp_buffer;
            int udp_socket;
            size_t self_id;
            double last_update_time;
        } multiplayer;
    };
};

void app_mainmenu(struct App *self) {
    int half_width = GetScreenWidth() / 2, half_height = GetScreenHeight() / 2;
    BeginDrawing();
        ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));
        gui_draw_centred_text("multisnake", half_width, (half_height - 45) / 3, 50, RED);
        gui_draw_centred_text("school project written in c, using raylib+raygui, and bsd sockets",
                              half_width, (half_height - 45) * 2 / 3, 20, GRAY);
        if (GuiButton(gui_center_rect((Rectangle){half_width, half_height - 60, 180, 30}), "#131#singleplayer")) {
            self->state = AS_SINGLEPLAYER;
            self->singleplayer.snakegame = snakegame_init(1, 3);
            self->singleplayer.last_update_time = GetTime();
        }
        if (GuiButton(gui_center_rect((Rectangle){half_width, half_height, 180, 30}), "#172#multiplayer")) {
            self->server_search = (struct AppServerSearch) {
                .scroll = {0, 0},
                .udp_socket = socks_udp_new(0),
                .servers = malloc(0),
                .server_counter = 0,
                .last_broadcast = 0,
                .manual_ip_field = malloc(1024),
            };
            self->server_search.manual_ip_field[0] = '\0';
            if (self->server_search.udp_socket >= 0) {
                socks_set_nonblocking(self->server_search.udp_socket);
                socks_udp_allow_broadcast(self->server_search.udp_socket);
                self->state = AS_SERVER_SEARCH;
            } else {
                fprintf(stderr, "failed to create udp socket\n");
            }
        }
        if (GuiButton(gui_center_rect((Rectangle){half_width, half_height + 60, 80, 30}), "#159#exit")) {
            self->state = AS_EXIT;
        }
        gui_draw_centred_text("lspvpsko game", half_width, GetScreenHeight() - 70, 10, LIGHTGRAY);
        char version_label[64];
        sprintf(version_label, "protocol version 0x%02x", PROTOCOL_VERSION);
        gui_draw_centred_text(version_label, half_width, GetScreenHeight() - 50, 10, LIGHTGRAY);
    EndDrawing();
}

void update_server_search(struct AppServerSearch *self) {
    if (GetTime() - self->last_broadcast > SERVER_SEARCH_BROADCAST_UPDATE) {
        protocol_cts_broadcast_event(self->udp_socket, SERVER_PORT, (struct CtSEvent) { .type = CSET_SERVER_SEARCH });
        self->last_broadcast = GetTime();
    }
    struct StCEvent event;
    if (protocol_stc_recieve_event(self->udp_socket, &event) == 1 && event.type == SCET_IDENTIFICATION) {
        for (size_t i = 0; i < self->server_counter; i++) {
            if (self->servers[i].id == event.identification.id) {
                return;
            }
        }
        self->servers = realloc(self->servers, (self->server_counter + 1) * sizeof(struct FoundServer));
        self->servers[self->server_counter].addr = event.address;
        strcpy(self->servers[self->server_counter].name, event.identification.name);
        self->servers[self->server_counter].id = event.identification.id;
        self->server_counter += 1;
    }
}

void app_server_search(struct App *self) {
    update_server_search(&self->server_search);
    int width = GetScreenWidth(), height = GetScreenHeight();
    BeginDrawing();
        if (GuiButton((Rectangle) {4, height - 34, 150, 32}, "#100#mainmenu")) {
            self->state = AS_MAIN_MENU;
            socks_udp_destroy(self->server_search.udp_socket);
            free(self->server_search.servers);
            free(self->server_search.manual_ip_field);
        }
        bool text_box_pressed = GuiTextBox((Rectangle) {(float) width - 428, height - 34, 200, 32},
                                           self->server_search.manual_ip_field, 20, true);
        if (strlen(self->server_search.manual_ip_field) == 0) {
            GuiDrawText("<address>", (Rectangle) {(float) width - 428, height - 34, 200, 32}, TEXT_ALIGN_CENTER, BLUE);
        }
        if (socks_address_ip4_from_str(self->server_search.manual_ip_field, NULL)) {
            GuiSetState(STATE_NORMAL);
        } else {
            GuiSetState(STATE_DISABLED);
        }
        if (text_box_pressed | GuiButton((Rectangle) {(float) width - 224, height - 34, 220, 32}, "connect manually")) {
            struct sockaddr_in address;
            socks_address_ip4_from_str(self->server_search.manual_ip_field, &address);
            protocol_cts_send_event(self->server_search.udp_socket, address,
                                    (struct CtSEvent) { .type = CSET_SERVER_SEARCH });
            struct StCEvent resp_event;
            char serv_name_buf[32];
            for (int i = 0; i < 1000; i++) {
                if (protocol_stc_recieve_event(self->server_search.udp_socket, &resp_event)
                    && resp_event.type == SCET_IDENTIFICATION
                    && memcmp(&resp_event.address, &address, sizeof(struct sockaddr_in))) {
                    memcpy(serv_name_buf, resp_event.identification.name, 32);
                    break;
                }
                usleep(1000);
            }

            free(self->server_search.servers);
            free(self->server_search.manual_ip_field);
            int udp_socket = self->server_search.udp_socket;
            self->state = AS_CONNECTING;
            self->connecting = (struct AppConnecting) {
                .tcp_socket = socks_tcp_client_new(address),
                .udp_socket = udp_socket,
                .addr = address,
            };
            memcpy(self->connecting.server_name, serv_name_buf, 32);
            socks_udp_disallow_broadcast(self->connecting.udp_socket);
        }
        GuiSetState(STATE_NORMAL);
        ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));
        Rectangle view;
        GuiScrollPanel((Rectangle) {0, 0, width, height - 36}, "servers",
                       (Rectangle) {0, 0, width - 2, 32 * self->server_search.server_counter + 8},
                       &self->server_search.scroll, &view);
        if (self->server_search.server_counter == 0) {
            gui_draw_centred_text("LOOKING FOR SERVERS", width / 2, height / 2, 30, GRAY);
        } else {
            Vector2 offset = {view.x + self->server_search.scroll.x + 4, view.y + self->server_search.scroll.y + 4};
            for (size_t i = 0; i < self->server_search.server_counter; i++) {
                if (GuiButton((Rectangle) {offset.x, offset.y + (34 * i), 128, 32}, "#131#connect")) {
                    char serv_name_buf[32];
                    memcpy(serv_name_buf, self->server_search.servers[i].name, 32);
                    free(self->server_search.servers);
                    free(self->server_search.manual_ip_field);
                    struct sockaddr_in address = self->server_search.servers[i].addr;
                    int udp_socket = self->server_search.udp_socket;
                    self->state = AS_CONNECTING;
                    self->connecting = (struct AppConnecting) {
                        .tcp_socket = socks_tcp_client_new(address),
                        .udp_socket = udp_socket,
                        .addr = address,
                    };
                    memcpy(self->connecting.server_name, serv_name_buf, 32);
                    socks_udp_disallow_broadcast(self->connecting.udp_socket);
                    break;
                }
                char ip_string[24];
                socks_address_get_ip4_str(self->server_search.servers[i].addr, ip_string);
                GuiDrawText(self->server_search.servers[i].name, (Rectangle) {offset.x, offset.y + (34 * i),
                            view.width - 4, 32}, TEXT_ALIGN_CENTER, GRAY);
                GuiDrawText(ip_string, (Rectangle) {offset.x, offset.y + (34 * i), view.width - 4, 32},
                            TEXT_ALIGN_RIGHT, GRAY);
            }
        }
    EndDrawing();
}

void app_connecting(struct App *self) {
    BeginDrawing();
        ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));
        gui_draw_centred_text("connecting...", GetScreenWidth() / 2, GetScreenHeight() / 2, 40, GRAY);
    EndDrawing();

    struct sockaddr_in udp_addr;
    socklen_t len = sizeof(udp_addr);
    getsockname(self->connecting.udp_socket, (struct sockaddr *) &udp_addr, &len);
    int udp_port = ntohs(udp_addr.sin_port);
    char buffer[24];
    sprintf(buffer, "udp_port=%hu\n", udp_port);
    if (socks_tcp_send(self->connecting.tcp_socket, buffer, strlen(buffer) + 1) != 1) {
        fprintf(stderr, "failed to send connection request\n");
        goto fail; // single one goto to avoid boilerplate is no bad, right?
    }

    int tcp_socket = self->connecting.tcp_socket, udp_socket = self->connecting.udp_socket;
    socks_set_nonblocking(tcp_socket);
    struct sockaddr_in serv_addr = self->connecting.addr;
    struct StCEvent event;
    for (int i = 0; i < 1000; i++) {
        if (protocol_stc_recieve_event(udp_socket, &event)) {
            if (event.type == SCET_ACCEPT) {
                char serv_name_buf[32];
                memcpy(serv_name_buf, self->connecting.server_name, 32);
                self->state = AS_LOBBY;
                self->lobby = (struct AppLobby) {
                    .udp_socket = udp_socket,
                    .tcp_buffer = protocol_tcp_buffer_new(tcp_socket),
                    .server_addr = serv_addr,
                    .self_id = event.accept.id,
                    .clients_num = 0,
                    .clients_ready = malloc(0),
                    .client_names = malloc(0),
                    .scroll = {0, 0},
                };
                memcpy(self->lobby.server_name, serv_name_buf, 32);
                printf("handshake success\n");
                return; // Success
            }
        } else {
            usleep(1000);
        }
    }
    fail:
    fprintf(stderr, "connection failed\n");
    socks_tcp_destroy(self->multiplayer.tcp_buffer.sock);
    self->state = AS_SERVER_SEARCH;
    self->server_search = (struct AppServerSearch) {
        .udp_socket = self->connecting.udp_socket,
        .server_counter = 0,
        .servers = malloc(0),
        .last_broadcast = 0,
        .scroll = {0, 0},
        .manual_ip_field = malloc(1024),
    };
    socks_udp_allow_broadcast(self->server_search.udp_socket);
}

bool protocol_recieve_lobby_state(const char *buffer, struct AppLobby *app) {
    const char *bufpos = buffer;
    int buf_advance;
    size_t clients_num_buf;
    if (sscanf(bufpos, "clients_num=%zu\nclient_names=[\n%n", &clients_num_buf, &buf_advance) != 1) {
        return false;
    }
    bufpos += buf_advance;
    if (clients_num_buf != app->clients_num) {
        app->clients_num = clients_num_buf;
        app->client_names = realloc(app->client_names, clients_num_buf * 32);
        app->clients_ready = realloc(app->clients_ready, clients_num_buf * sizeof(bool));
    }
    for (size_t i = 0; i < app->clients_num; i++) {
        char *next_line = strstr(bufpos, "\n");
        memcpy(&app->client_names[i], bufpos, MIN(next_line - bufpos, 32));
        (&app->client_names[i])[MIN(next_line - bufpos, 31)] = '\0';
        bufpos = next_line + 1;
    }
    sscanf(bufpos, "]\nclients_ready=[\n%n", &buf_advance);
    bufpos += buf_advance;
    for (size_t i = 0; i < app->clients_num; i++) {
        char ready_buf;
        if (sscanf(bufpos, "%hhu\n%n", &ready_buf, &buf_advance) != 1) {
            return false;
        }
        bufpos += buf_advance;
        app->clients_ready[i] = ready_buf != 0;
    }
    sscanf(bufpos, "]\n");
    return true;
}

void app_lobby(struct App *self) {
    int width = GetScreenWidth(), height = GetScreenHeight(), half_width = width / 2, half_height = height / 2;
    BeginDrawing();
        ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));
        Rectangle view;
        GuiScrollPanel((Rectangle) {0, 0, width, height - 36}, self->lobby.server_name,
                       (Rectangle) {0, 0, width - 2, 32 * self->lobby.clients_num + 8},
                       &self->lobby.scroll, &view);
        if (GuiButton((Rectangle) {2, height - 34, half_width - 4, 32}, "disconnect")) {
            free(self->lobby.client_names);
            free(self->lobby.clients_ready);
            socks_tcp_destroy(self->lobby.tcp_buffer.sock);
            socks_udp_destroy(self->lobby.udp_socket);
            self->state = AS_SERVER_SEARCH;
            self->server_search = (struct AppServerSearch) {
                .udp_socket = 0,
                .server_counter = 0,
                .servers = malloc(0),
                .last_broadcast = 0,
                .scroll = {0, 0},
                .manual_ip_field = malloc(1024),
            };
            return;
        }
        if (GuiButton((Rectangle) {half_width + 2, height - 34, half_width - 4, 32},
                      self->lobby.clients_ready[self->lobby.self_id] ? "you are READY" : "you are NOT ready")) {
            self->lobby.clients_ready[self->lobby.self_id] = !self->lobby.clients_ready[self->lobby.self_id];
            struct CtSEvent event = {
                .type = CSET_READY,
                .ready.ready = self->lobby.clients_ready[self->lobby.self_id],
            };
            protocol_cts_send_event(self->lobby.udp_socket, self->lobby.server_addr, event);
        }
        DrawLine(view.x + view.width / 2, view.y + 40, view.x + view.width / 2, height - 76, LIGHTGRAY);
        GuiSetStyle(DEFAULT, TEXT_SIZE, 30);
        GuiLabel((Rectangle) {view.x, view.y + self->lobby.scroll.y + 4, view.width / 2, 64}, "not ready:");
        GuiLabel((Rectangle) {view.x + view.width / 2, view.y + self->lobby.scroll.y + 4, view.width / 2, 64},
                 "ready:");
        GuiSetStyle(DEFAULT, TEXT_SIZE, 20);
        int notready_num = 1, ready_num = 1;
        for (size_t i = 0; i < self->lobby.clients_num; i++) {
            if (!self->lobby.clients_ready[i]) {
                GuiLabel(
                    (Rectangle) {view.x, view.y + self->lobby.scroll.y + notready_num * 36 + 4, view.width / 2, 64},
                    &self->lobby.client_names[i]
                );
                notready_num += 1;
            } else {
                GuiLabel((Rectangle) {view.x + view.width / 2, view.y + self->lobby.scroll.y + ready_num * 36 + 4,
                                      view.width / 2, 64},
                         &self->lobby.client_names[i]);
                ready_num += 1;
            }
        }
    EndDrawing();

    char *message;
    if ((message = protocol_tcp_buffer_get_message(&self->lobby.tcp_buffer)) != NULL) {
        if (!protocol_recieve_lobby_state(message, &self->lobby)) {
            free(self->lobby.client_names);
            free(self->lobby.clients_ready);
            self->state = AS_MULTIPLAYER;
            self->multiplayer = (struct AppMultiplayer) {
                .self_id = self->lobby.self_id,
                .last_update_time = GetTime(),
                .history = protocol_history_new(),
                .tcp_buffer = self->lobby.tcp_buffer,
                .udp_socket = self->lobby.udp_socket,
                .serv_addr = self->lobby.server_addr,
            };
            protocol_recieve_state(message, &self->multiplayer.history.state);
        }
    }
    struct StCEvent event;
    if (protocol_stc_recieve_event(self->lobby.udp_socket, &event)) {
        switch (event.type) {
            case SCET_CONNECTED:
                self->lobby.client_names = realloc(self->lobby.client_names, (self->lobby.clients_num + 1) * 32);
                memcpy(&self->lobby.client_names[self->lobby.clients_num * 32], event.connected.name, 32);
                self->lobby.clients_ready = realloc(self->lobby.clients_ready,
                                                    (self->lobby.clients_num + 1) * sizeof(bool));
                self->lobby.clients_ready[self->lobby.clients_num] = false;
                self->lobby.clients_num += 1;
                break;
            case SCET_READY:
                self->lobby.clients_ready[event.ready.id] = event.ready.ready;
                break;
            default:
                break;
        }
    }
}

void app_draw_game(struct SnakeGame *game, size_t self_id) {
    BeginDrawing();
        ClearBackground(DARKGRAY);
        DrawRectangleRec(gui_get_drawable_rect(&game->world_size), LIGHTGRAY);
        for (int x = 0; x < game->world_size.x; x++)
            for (int y = 0; y < game->world_size.y; y++) {
                Vec2i16 pos = {x, y};
                Rectangle rect = gui_get_cell_rect(&pos, &game->world_size);
                DrawRectangleRec((Rectangle){rect.x, rect.y, rect.width - 1, rect.height - 1}, RAYWHITE);
            }
        for (size_t i = 0; i < game->snake_num; i++) {
            for (size_t j = 0; j < game->snakes[i].len; j++) {
                float perc = (float) j / (game->snakes[i].len - 1);
                Color seg_color;
                if (self_id == i) {
                    seg_color = color_linterp((Color) {0, 56, 168, 255}, (Color) {214, 2, 112, 255}, perc);
                } else {
                    seg_color = color_linterp((Color) {239, 118, 39, 255}, (Color) {181, 86, 144, 255}, perc);
                }
                DrawRectangleRec(gui_get_cell_rect(&game->snakes[i].pos[j], &game->world_size), seg_color);
            }
        }
        for (size_t i = 0; i < game->apple_num; i++) {
            DrawRectangleRec(gui_get_cell_rect(&game->apples[i].pos, &game->world_size),
                             color_get_apple_color(&game->apples[i]));
        }
    EndDrawing();
}

void app_multiplayer(struct App *self) {
    cimple_start_segment("INPUT"); // Input <<
    enum Dir keyboard_dir;
    if (get_keyboard_dir(&keyboard_dir)) {
        struct CtSEvent server_event = {
            .type = CSET_CHANGE_DIR,
            .change_dir.dir = keyboard_dir,
        };
        protocol_cts_send_event(self->multiplayer.udp_socket, self->multiplayer.serv_addr, server_event);
        struct StCEvent event = {
            .type = SCET_DIR_CHANGED,
            .dir_changed.dir = server_event.change_dir.dir,
            .dir_changed.tick = self->multiplayer.tick,
            .dir_changed.snake_id = self->multiplayer.self_id,
        };
        protocol_history_add_event(&self->multiplayer.history, &event);
    }
    cimple_end_segment(); // Input >>
    if (GetTime() - self->multiplayer.last_update_time >= TARGET_UPDATE_TIME) {
        cimple_start_segment("GAME UPDATE"); // GameUpdate <<
        struct SnakeGame predicted_game = protocol_history_predict_untill(&self->multiplayer.history,
                                                                          self->multiplayer.tick);
        app_draw_game(&predicted_game, self->multiplayer.self_id);
        snakegame_destroy(&predicted_game);
        self->multiplayer.tick += 1;
        self->multiplayer.last_update_time = GetTime();
        cimple_end_segment(); // GameUpdate >>
    } else {
        cimple_start_segment("NETWORK"); // Network <<
        if (self->multiplayer.tcp_buffer.dead) {
            protocol_tcp_buffer_destroy(&self->multiplayer.tcp_buffer);
            protocol_history_destroy(&self->multiplayer.history);
            self->state = AS_SERVER_SEARCH;
            self->server_search = (struct AppServerSearch) {
                .udp_socket = self->multiplayer.udp_socket,
                .server_counter = 0,
                .servers = malloc(0),
                .last_broadcast = 0,
                .scroll = {0, 0},
                .manual_ip_field = malloc(1024),
            };
            socks_udp_allow_broadcast(self->server_search.udp_socket);
            return;
        }
        cimple_start_segment("TCP"); // Network.TCP <<
        char *message;
        while ((message = protocol_tcp_buffer_get_message(&self->multiplayer.tcp_buffer)) != NULL) {
            if (!protocol_recieve_state(message, &self->multiplayer.history.state)) {
                printf("state sync failed\n");
            }
        }
        cimple_end_segment(); // Network.TCP >>
        cimple_start_segment("UDP"); // Network.UDP <<
        struct StCEvent event;
        while (protocol_stc_recieve_event(self->multiplayer.udp_socket, &event)) {
            switch (event.type) {
                case SCET_TICK_SYNC:
                    self->multiplayer.tick = event.sync.tick; // TODO time since tick
                    break;
                case SCET_DIR_CHANGED:
                    if (event.dir_changed.snake_id != self->multiplayer.self_id) {
                        protocol_history_add_event(&self->multiplayer.history, &event);
                    }
                    break;
                case SCET_APPLE_EATEN:
                    protocol_history_add_event(&self->multiplayer.history, &event);
                    break;
                case SCET_DIED: // TODO aftergame screen
                    if (event.died.snake_id == self->multiplayer.self_id) {
                        printf("died\n");
                        protocol_tcp_buffer_destroy(&self->multiplayer.tcp_buffer);
                        protocol_history_destroy(&self->multiplayer.history);
                        self->state = AS_SERVER_SEARCH;
                        self->server_search = (struct AppServerSearch) {
                            .udp_socket = self->multiplayer.udp_socket,
                            .server_counter = 0,
                            .servers = malloc(0),
                            .last_broadcast = 0,
                            .scroll = {0, 0},
                            .manual_ip_field = malloc(1024),
                        };
                        socks_udp_allow_broadcast(self->server_search.udp_socket);
                        return;
                    }
                    break;
                default:
                    printf("invalid event\n");
                    break;
                }
        }
        cimple_end_segment(); // Network.UDP >>
        cimple_end_segment(); // Network >>
        usleep(1000);
        PollInputEvents();
    }
}

void app_gameover(struct App *self) {
    int half_width = GetScreenWidth() / 2, half_height = GetScreenHeight() / 2;
    BeginDrawing();
        ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));
        if (GuiButton(gui_center_rect((Rectangle){half_width, half_height - 30, 180, 30}), "#211#restart")
            || IsKeyPressed(KEY_ENTER)) {
            self->state = AS_SINGLEPLAYER;
            self->singleplayer.last_update_time = GetTime();
            self->singleplayer.snakegame = snakegame_init(1, 3);
        }
        if (GuiButton(gui_center_rect((Rectangle){half_width, half_height + 30, 180, 30}), "#100#mainmenu")) {
            self->state = AS_MAIN_MENU;
        }
    EndDrawing();
}


int main() {
    socks_init();
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "snake");
    SetTargetFPS(TARGET_FPS);
    SetWindowMinSize(480, 360);
    srand(time(NULL));
    struct App app = {AS_MAIN_MENU};
    GuiSetStyle(DEFAULT, TEXT_SIZE, 20);
    GuiSetStyle(DEFAULT, TEXT_SPACING, 4);

    while (!WindowShouldClose()) {
        cimple_start_segment("ROOT");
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
            case AS_SINGLEPLAYER: {
                enum Dir keyboard_dir;
                if (get_keyboard_dir(&keyboard_dir)) {
                    snake_update_dir(&app.singleplayer.snakegame.snakes[0], keyboard_dir);
                }
                if (GetTime() - app.singleplayer.last_update_time >= TARGET_UPDATE_TIME) {
                    struct SnakeGame *game = &app.singleplayer.snakegame;
                    snake_move(&game->snakes[0]);
                    for (size_t i = 0; i < game->apple_num; i++) {
                        if (vec2i16_eq(&game->snakes[0].pos[0], &game->apples[i].pos)) {
                            apple_init(&game->apples[i], game);
                            snake_make_longer(&game->snakes[0]);
                        }
                    }
                    if (snake_is_eating_snake(0, game->snakes, 1)
                        || snake_is_eating_wall(&game->snakes[0], game->world_size)) {
                        snakegame_destroy(&app.singleplayer.snakegame);
                        app.state = AS_GAMEOVER;
                        continue;
                    }
                    game->snakes[0].prev_dir = game->snakes[0].dir;
                    app_draw_game(game, 0);
                    game->tick += 1;
                    app.singleplayer.last_update_time = GetTime();
                } else {
                    usleep(1000);
                    PollInputEvents();
                }
                break;
            }
            case AS_LOBBY:
                app_lobby(&app);
                break;
            case AS_MULTIPLAYER: {
                app_multiplayer(&app);
                break;
            }
            case AS_GAMEOVER:
                app_gameover(&app);
                break;
            case AS_EXIT:
                goto exit;
        }
        cimple_end_segment();
    }

    exit:
    CloseWindow();
    socks_destroy();
    return 0;
}
