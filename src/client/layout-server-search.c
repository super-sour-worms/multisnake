#ifndef MAIN
    #define MAIN
    #include <stdint.h>

    #include <raylib.h>
    #include <raymath.h>
#include <string.h>
    #include "../../deps/clay/clay.h"
    #include "../../deps/clay/clay_renderer_raylib.c"


    #include "../snake.c"
    #include "../network/socks.c"
    #include "../network/protocol-udp.c"
    #include "ui.c"
    #include "client.h"
#endif


void app_server_search_broadcast(struct App *self) {
    struct CtSEvent event = { .type = CSET_SERVER_SEARCH, .server_search.time = GetTime() };
    protocol_cts_broadcast_event(self->server_search.udp_socket, SERVER_PORT, event);
    self->server_search.last_broadcast_time = event.server_search.time;
}

void app_server_search_recieve_responses(struct App *self) {
    struct StCEvent event;
    if (!protocol_stc_recieve_event(self->server_search.udp_socket, &event)) {
        return;
    }
    double response_time = GetTime();
    if (event.type != SCET_IDENTIFICATION) {
        return;
    }
    for (size_t i = 0; i < self->server_search.responses_number; i++) {
        if (self->server_search.responses[i].id == event.identification.id) {
            self->server_search.responses[i].ping_time = response_time - event.identification.time;
            return;
        }
    }
    struct ServerSearchResponse response = {
        .id = event.identification.id,
        .address = event.address,
        .ping_time = response_time - event.identification.time,
        .player_number = 0,
    };
    memcpy(response.name, event.identification.name, 32);
    self->server_search.responses = realloc(
        self->server_search.responses,
        sizeof(struct ServerSearchResponse) * (self->server_search.responses_number + 1)
    );
    self->server_search.responses[self->server_search.responses_number] = response;
    self->server_search.responses_number += 1;
}

void app_server_search_back_button_callback(Clay_ElementId id, Clay_PointerData pointer, intptr_t usr_data) {
    if (pointer.state != CLAY_POINTER_DATA_RELEASED_THIS_FRAME) {
        return;
    }
    struct App *app = (struct App *) usr_data;
    socks_udp_destroy(app->server_search.udp_socket);
    app->type = AT_MAIN_MENU;
    app_init_main_menu(app);
}

void app_server_search_connect_callback(Clay_ElementId id, Clay_PointerData pointer, intptr_t usr_data) {
    if (pointer.state != CLAY_POINTER_DATA_RELEASED_THIS_FRAME) {
        return;
    }
    struct App *app = (struct App *) usr_data;
    printf("connecting...\n");
}

void app_server_search_process_header(struct App *self) {
    CLAY({
        .id = CLAY_ID("Header"),
        .backgroundColor = COLOR_GRAY,
        .layout = {
            .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(32)},
            .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
            .childGap = 8,
            .padding = { 8, 8, 0, 0},
        },
    }) {
        CLAY({
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
            .layout.childAlignment = { CLAY_ALIGN_X_LEFT, CLAY_ALIGN_Y_CENTER },
        }) {
            struct LittleButton back_button = {
                .id = CLAY_ID("BackButton"),
                .text = CLAY_STRING("back"),
                .color = COLOR_WHITE,
            };
            process_little_button(back_button, app_server_search_back_button_callback, (intptr_t) self);
        }
        CLAY({
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
            .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
        }) {
            if (self->server_search.responses_number != 0) {
                CLAY_TEXT(CLAY_STRING("looking for servers"), CLAY_TEXT_CONFIG({
                    .fontSize = 24,
                    .fontId = FONT_ID_MAIN32,
                    .textColor = COLOR_WHITE,
                }));
            }
        }
        CLAY({
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
            .layout.childAlignment = { CLAY_ALIGN_X_RIGHT, CLAY_ALIGN_Y_CENTER },
            .layout.childGap = 8,
        }) {
            struct LittleButton manual_button = {
                .id = CLAY_ID("ManualButton"),
                .text = CLAY_STRING("connect manually"),
                .color = COLOR_WHITE,
            };
            struct LittleButton host_button = {
                .id = CLAY_ID("HostButton"),
                .text = CLAY_STRING("host"),
                .color = COLOR_WHITE,
            };
            process_little_button(manual_button, app_server_search_back_button_callback, (intptr_t) self);
            process_little_button(host_button, app_server_search_back_button_callback, (intptr_t) self);
        }
    }
}

void app_server_search_process_table(struct App *self) {
    CLAY({
        .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
        .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
        .layout.childAlignment.y = CLAY_ALIGN_Y_TOP,
        .scroll.vertical = true,
    }) {
        for (size_t i = 0; i < self->server_search.responses_number; i++) {
            struct ServerSearchResponse response = self->server_search.responses[i];
            CLAY({
                .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(48) },
                .layout.childAlignment.y = CLAY_ALIGN_Y_CENTER,
                .layout.padding = { 16, 16, 8, 8 },
                .layout.childGap = 16,
                .border.width = { 0, 0, 0, 2, 0, },
                .border.color = COLOR_GRAY,
            }) {
                struct Button connect_button = {
                    .color = COLOR_ACENT_BLUE,
                    .id = CLAY_IDI("ConnectButton", i),
                    .text = CLAY_STRING("connect"),
                    .size = 32,
                };
                process_button(connect_button, app_server_search_connect_callback, (intptr_t) self, false);
                CLAY() {
                    Clay_String server_name = (Clay_String) {
                        .length = strlen(response.name),
                        .chars = malloc(32),
                    };
                    memcpy((char *) server_name.chars, response.name, 32);
                    freeing_query_add(&freeing_query, (void *) server_name.chars);
                    CLAY_TEXT(server_name, CLAY_TEXT_CONFIG({
                        .textColor = COLOR_BLACK,
                        .fontId = 1,
                        .fontSize = 24,
                    }));
                }
            }
        }
    }
}

void app_update_as_server_search(struct App *self) {
    if (GetTime() - self->server_search.last_broadcast_time > self->config.target_ping_time) {
        app_server_search_broadcast(self);
    }
    app_server_search_recieve_responses(self);

    Clay_BeginLayout();
    CLAY({
        .id = CLAY_ID("Root"),
        .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
        .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
        .backgroundColor = COLOR_BACKGROUND_WHITE,
    }) {
        app_server_search_process_header(self);
        CLAY({
            .id = CLAY_ID("Body"),
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
            .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
        }) {
            if (self->server_search.responses_number == 0) {
                CLAY_TEXT(CLAY_STRING("looking for servers.."), CLAY_TEXT_CONFIG({
                    .textColor = COLOR_GRAY,
                    .fontId = FONT_ID_MAIN64,
                    .fontSize = 48,
                }));
            } else {
                app_server_search_process_table(self);
            }
        }
    }
    Clay_RenderCommandArray commands = Clay_EndLayout();
    BeginDrawing();
        ClearBackground(BLACK);
        Clay_Raylib_Render(commands, self->fonts);
    EndDrawing();
}
