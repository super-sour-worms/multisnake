#ifndef MAIN
    #define MAIN
    #include <stdint.h>

    #include "../../deps/clay/clay.h"
    #include "../../deps/clay/clay_renderer_raylib.c"

    #include "../snake.c"
    #include "../network/socks.c"
    #include "../network/protocol-udp.c"
    #include "../network/protocol-tcp.c"
    #include "ui.c"
    #include "client.h"
#endif


void app_lobby_disconnect_button_callback(Clay_ElementId id, Clay_PointerData pointer, intptr_t usr_data) {
    if (pointer.state != CLAY_POINTER_DATA_RELEASED_THIS_FRAME) {
        return;
    }
    struct App *app = (struct App *) usr_data;
    protocol_tcp_buffer_destroy(&app->lobby.server.tcp_buffer);
    free(app->lobby.clients);
    app_init_server_search(app, app->lobby.udp_socket);
}

void app_lobby_ready_callback(Clay_ElementId id, Clay_PointerData pointer, intptr_t usr_data) {
    if (pointer.state != CLAY_POINTER_DATA_RELEASED_THIS_FRAME) {
        return;
    }
    struct App *app = (struct App *) usr_data;
    app->lobby.clients[app->lobby.self_id].ready = !app->lobby.clients[app->lobby.self_id].ready;
    struct CtSEvent event = {
        .type = CSET_READY,
        .ready.ready = app->lobby.clients[app->lobby.self_id].ready,
    };
    protocol_cts_send_event(app->lobby.udp_socket, app->lobby.server.address, event);
}

bool app_lobby_recieve_state(const char *message, struct AppLobby *lobby) {
    const char *bufpos = message;
    int buf_advance;
    size_t clients_num_buf;
    if (sscanf(bufpos, "lobby_sync:\nclients_num=%zu\nclient_names=[\n%n", &clients_num_buf, &buf_advance) != 1) {
        return false;
    }
    bufpos += buf_advance;
    if (clients_num_buf != lobby->clients_num) {
        lobby->clients_num = clients_num_buf;
        lobby->clients = realloc(lobby->clients, lobby->clients_num * sizeof(struct AppLobbyClient));
        printf("clients realloc\n");
    }
    for (size_t i = 0; i < lobby->clients_num; i++) {
        char *next_line = strstr(bufpos, "\n");
        memcpy(&lobby->clients[i].name, bufpos, MIN(next_line - bufpos, 32));
        lobby->clients[i].name[MIN(next_line - bufpos, 31)] = '\0';
        bufpos = next_line + 1;
    }
    sscanf(bufpos, "]\nclients_ready=[\n%n", &buf_advance);
    bufpos += buf_advance;
    for (size_t i = 0; i < lobby->clients_num; i++) {
        char ready_buf;
        if (sscanf(bufpos, "%hhu\n%n", &ready_buf, &buf_advance) != 1) {
            return false;
        }
        bufpos += buf_advance;
        lobby->clients[i].ready = ready_buf != 0;
    }
    sscanf(bufpos, "]\n");
    return true;
    
}


void app_lobby_process_header(struct App *self) {
    CLAY({
        .id = CLAY_ID("Header"),
        .backgroundColor = COLOR_GRAY,
        .layout = {
            .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(32)},
            .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
            .childGap = 8,
            .padding = { 8, 8, 0, 0 },
        },
    }) {
        CLAY({
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
            .layout.childAlignment = { CLAY_ALIGN_X_LEFT, CLAY_ALIGN_Y_CENTER },
        }) {
            struct LittleButton back_button = {
                .id = CLAY_ID("DisconnectButton"),
                .text = CLAY_STRING("disconnect"),
                .color = COLOR_WHITE,
            };
            process_little_button(back_button, app_lobby_disconnect_button_callback, (intptr_t) self);
        }
        CLAY({
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
            .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
        }) {
            Clay_String server_name = { .length = strlen(self->lobby.server.name), .chars = self->lobby.server.name };
            CLAY_TEXT(server_name, CLAY_TEXT_CONFIG({
                .fontSize = 24,
                .fontId = FONT_ID_MAIN32,
                .textColor = COLOR_WHITE,
            }));
        }
        CLAY({
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
            .layout.childAlignment = { CLAY_ALIGN_X_RIGHT, CLAY_ALIGN_Y_CENTER },
            .layout.childGap = 8,
        }) {
            // bool self_ready = self->lobby.clients_num != 0 && self->lobby.clients[self->lobby.self_id].ready;
            // CLAY_TEXT(CLAY_STRING("you are "), CLAY_TEXT_CONFIG({
            //     .fontSize = 12,
            //     .fontId = FONT_ID_MAIN16,
            //     .textColor = COLOR_LIGHT_GRAY,
            // }));
            // struct LittleButton ready_button = {
            //     .id = CLAY_ID("ReadyButton"),
            //     .text = self_ready ? CLAY_STRING("ready") : CLAY_STRING("not ready"),
            //     .color = self_ready ? COLOR_WHITE : COLOR_LIGHT_GRAY,
            // };
            // process_little_button(ready_button, app_lobby_ready_callback, (intptr_t) self);
        }
    }
}

void app_lobby_process_body(struct App *self) {
    CLAY({
        .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
        .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_TOP },
        .layout.layoutDirection = CLAY_TOP_TO_BOTTOM
    }) {
        CLAY_TEXT(CLAY_STRING("not ready:"), CLAY_TEXT_CONFIG({
            .fontSize = 48,
            .fontId = FONT_ID_MAIN64,
            .textColor = COLOR_BLACK,
        }));
        for (size_t i = 0; i < self->lobby.clients_num; i++) {
            if (self->lobby.clients[i].ready) {
                continue;
            }
            Clay_String name_string = {
                .length = strlen(self->lobby.clients[i].name),
                .chars = self->lobby.clients[i].name,
            };
            CLAY_TEXT(name_string, CLAY_TEXT_CONFIG({
                .fontSize = 32,
                .fontId = FONT_ID_MAIN32,
                .textColor = COLOR_LIGHT_BLACK,
            }));
        }
    }
    CLAY({
        .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
        .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_TOP },
        .layout.layoutDirection = CLAY_TOP_TO_BOTTOM
    }) {
        CLAY_TEXT(CLAY_STRING("ready:"), CLAY_TEXT_CONFIG({
            .fontSize = 48,
            .fontId = FONT_ID_MAIN64,
            .textColor = COLOR_BLACK,
        }));
        for (size_t i = 0; i < self->lobby.clients_num; i++) {
            if (!self->lobby.clients[i].ready) {
                continue;
            }
            Clay_String name_string = {
                .length = strlen(self->lobby.clients[i].name),
                .chars = self->lobby.clients[i].name,
            };
            CLAY_TEXT(name_string, CLAY_TEXT_CONFIG({
                .fontSize = 32,
                .fontId = FONT_ID_MAIN32,
                .textColor = COLOR_LIGHT_BLACK,
            }));
        }
    }
}

void app_update_as_lobby(struct App *self) {
    char *message = protocol_tcp_buffer_get_message(&self->lobby.server.tcp_buffer);
    if (message != NULL) {
        if (!app_lobby_recieve_state(message, &self->lobby)) {
            struct SnakeGame game = snakegame_init(0, 0);
            if (!protocol_recieve_state(message, &game)) {
                fprintf(stderr, "app_update_as_lobby(): cannot sync game state\n");
                return;
            }
            char *client_names = malloc(self->lobby.clients_num * 32);
            for (size_t i = 0; i < self->lobby.clients_num; i++) {
                memcpy(&client_names[i * 32], self->lobby.clients[i].name, 32);
            }
            free(self->lobby.clients);
            app_init_multiplayer(self, self->lobby.udp_socket, self->lobby.server, self->lobby.self_id, game,
                                 client_names);
        }
    }
    struct StCEvent event;
    if (protocol_stc_recieve_event(self->lobby.udp_socket, &event)) {
        switch (event.type) {
            // case SCET_CONNECTED:
                // TODO
                // break;
            case SCET_READY:
                self->lobby.clients[event.ready.id].ready = event.ready.ready;
                break;
            // case SCET_TICK_SYNC:
                // TODO
                // break;
            default:
                break;
        }
    }
    Clay_BeginLayout();
    CLAY({
        .id = CLAY_ID("Root"),
        .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
        .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
        .backgroundColor = COLOR_BACKGROUND_WHITE,
    }) {
        app_lobby_process_header(self);
        CLAY({
            .id = CLAY_ID("Body"),
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
            .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
            .scroll.vertical = true,
        }) {
            app_lobby_process_body(self);
        }
        CLAY({
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIT() },
            .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
            .layout.padding = CLAY_PADDING_ALL(8),
        }) {
            bool self_ready = self->lobby.clients_num != 0 && self->lobby.clients[self->lobby.self_id].ready;
            CLAY_TEXT(CLAY_STRING("you are "), CLAY_TEXT_CONFIG({
                .fontSize = 24,
                .fontId = FONT_ID_MAIN32,
                .textColor = COLOR_LIGHT_GRAY,
            }));
            struct Button ready_button = {
                .id = CLAY_ID("ReadyButton"),
                .text = self_ready ? CLAY_STRING("ready") : CLAY_STRING("not ready"),
                .color = self_ready ? COLOR_ACENT_BLUE : COLOR_ACENT_RED,
                .size = 64,
            };
            process_button(ready_button, app_lobby_ready_callback, (intptr_t) self, false);
            CLAY_TEXT(CLAY_STRING("you are "), CLAY_TEXT_CONFIG({
                .fontSize = 24,
                .fontId = FONT_ID_MAIN32,
                .textColor = COLOR_BACKGROUND_WHITE,
            }));

        }
    }
    Clay_RenderCommandArray commands = Clay_EndLayout();
    BeginDrawing();
        ClearBackground(BLACK);
        Clay_Raylib_Render(commands, self->fonts);
    EndDrawing();
}
