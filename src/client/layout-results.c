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


void app_results_disconnect_button_callback(Clay_ElementId id, Clay_PointerData pointer, intptr_t usr_data) {
    if (pointer.state != CLAY_POINTER_DATA_RELEASED_THIS_FRAME) {
        return;
    }
    struct App *app = (struct App *) usr_data;
    protocol_tcp_buffer_destroy(&app->results.server.tcp_buffer);
    free(app->results.client_names);
    app_init_server_search(app, app->results.udp_socket);
}

void app_results_play_again_callback(Clay_ElementId id, Clay_PointerData pointer, intptr_t usr_data) {
    if (pointer.state != CLAY_POINTER_DATA_RELEASED_THIS_FRAME) {
        return;
    }
    struct App *app = (struct App *) usr_data;
    free(app->results.client_names);
    app_init_lobby(app, app->results.udp_socket, app->results.server, app->results.self_id);
}

void app_results_process_header(struct App *self) {
    CLAY({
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
            process_little_button(back_button, app_results_disconnect_button_callback, (intptr_t) self);
        }
        CLAY({
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
            .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
        }) {
            Clay_String server_name = { .length = strlen(self->results.server.name), .chars = self->results.server.name };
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
        }) {}
    }
}

void app_results_process_body(struct App *self) {
    Clay_TextElementConfig *text_config = CLAY_TEXT_CONFIG({
        .textColor = COLOR_BLACK,
        .fontId = FONT_ID_MAIN32,
        .fontSize = 24,
    });
    CLAY({
        .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIT() },
        .layout.childGap = 16,
        .border.width = { 0, 0, 0, 2, 0 },
        .border.color = COLOR_LIGHT_GRAY,
    }) {
        CLAY({ .layout.sizing.width = CLAY_SIZING_GROW() }) {
            CLAY_TEXT(CLAY_STRING("name"), text_config);
        }
        CLAY({ .layout.sizing.width = CLAY_SIZING_GROW() }) {
            CLAY_TEXT(CLAY_STRING("lived"), text_config);
        }
        CLAY({ .layout.sizing.width = CLAY_SIZING_GROW() }) {
            CLAY_TEXT(CLAY_STRING("length"), text_config);
        }
    }
    for (size_t i = 0; i < self->results.results.players_num; i++) {
        CLAY({
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIT() },
            .layout.childGap = 16,
            .border.width = { 0, 0, 0, 2, 0 },
            .border.color = COLOR_LIGHT_GRAY,
        }) {
            CLAY({ .layout.sizing.width = CLAY_SIZING_GROW() }) {
                Clay_String name_string = {
                    .length = strlen(&self->results.client_names[i * 32]),
                    .chars = &self->results.client_names[i * 32],
                };
                CLAY_TEXT(name_string, text_config);
            }
            CLAY({ .layout.sizing.width = CLAY_SIZING_GROW() }) {
                char *lived_chars = malloc(32);
                sprintf(lived_chars, "%d", self->results.results.players[i].ticks_lived);
                freeing_query_add(&freeing_query, lived_chars);
                Clay_String lived_string = {
                    .length = strlen(lived_chars),
                    .chars = lived_chars,
                };
                CLAY_TEXT(lived_string, text_config);
            }
            CLAY({ .layout.sizing.width = CLAY_SIZING_GROW() }) {
                char *length_chars = malloc(32);
                sprintf(length_chars, "%d", self->results.results.players[i].length);
                freeing_query_add(&freeing_query, length_chars);
                Clay_String length_string = {
                    .length = strlen(length_chars),
                    .chars = length_chars,
                };
                CLAY_TEXT(length_string, text_config);
            }
        }
    }
}

void app_update_as_results(struct App *self) {
    char *message = protocol_tcp_buffer_get_message(&self->results.server.tcp_buffer);
    if (message != NULL && memcmp(message, "sync:\n", 6) == 0) {
        struct SnakeGame game = snakegame_init(0, 0);
        if (!protocol_recieve_state(message, &game)) {
            fprintf(stderr, "app_update_as_results(): cannot sync game state\n");
            return;
        }
        free(self->results.client_names);
        app_init_multiplayer(self, self->results.udp_socket, self->results.server, self->results.self_id, game,
                             self->results.client_names);
    }
    Clay_BeginLayout();
    CLAY({
        .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
        .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
        .backgroundColor = COLOR_BACKGROUND_WHITE,
    }) {
        app_results_process_header(self);
        CLAY({
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
            .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_TOP },
            .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
            .layout.padding = { 8, 8, 0, 0 },
            .scroll.vertical = true,
        }) {
            app_results_process_body(self);
        }
        CLAY({
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIT() },
            .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
            .layout.padding = CLAY_PADDING_ALL(8),
        }) {
            struct Button ready_button = {
                .id = CLAY_ID("PlayAgainButton"),
                .text = CLAY_STRING("play again"),
                .color = COLOR_ACENT_BLUE,
                .size = 64,
            };
            process_button(ready_button, app_results_play_again_callback, (intptr_t) self, false);

        }
    }
    Clay_RenderCommandArray commands = Clay_EndLayout();
    BeginDrawing();
        ClearBackground(BLACK);
        Clay_Raylib_Render(commands, self->fonts);
    EndDrawing();
}
