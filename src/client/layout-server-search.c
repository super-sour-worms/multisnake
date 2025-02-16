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
    if (event.type != SCET_IDENTIFICATION) {
        return;
    }
    double response_time = GetTime();
    double ping_time = response_time - event.identification.time;
    for (size_t i = 0; i < self->server_search.responses_number; i++) {
        if (self->server_search.responses[i].id != event.identification.id) {
            continue;
        }
        self->server_search.responses[i].player_number = event.identification.players_num;
        if (ping_time > self->server_search.responses[i].ping_time
            && event.address.sin_addr.s_addr != self->server_search.responses[i].address.sin_addr.s_addr) {
            return;
        }
        self->server_search.responses[i].ping_time = ping_time;
        self->server_search.responses[i].address = event.address;
        return;
    }
    struct AppServerSearchResponse response = {
        .id = event.identification.id,
        .address = event.address,
        .player_number = event.identification.players_num,
        .ping_time = ping_time,
    };
    memcpy(response.name, event.identification.name, 32);
    self->server_search.responses = realloc(
        self->server_search.responses,
        sizeof(struct AppServerSearchResponse) * (self->server_search.responses_number + 1)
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
    free(app->server_search.responses);
    app_init_main_menu(app);
}

void app_server_search_connect_callback(Clay_ElementId id, Clay_PointerData pointer, intptr_t usr_data) {
    if (pointer.state != CLAY_POINTER_DATA_RELEASED_THIS_FRAME) {
        return;
    }
    struct App *app = (struct App *) usr_data;
    printf("connecting...\n");
    struct AppServer server;
    struct sockaddr_in *server_addr = NULL;
    for (size_t i = 0; i < app->server_search.responses_number; i++) {
        if (id.id == CLAY_IDI("ConnectButton", i).id) {
            server_addr = &app->server_search.responses[i].address;
            memcpy(server.name, app->server_search.responses[i].name, 32);
            server.address = *server_addr;
        }
    }
    if (server_addr == NULL) {
        fprintf(stderr, "app_server_search_connect_callback(): failed to match %s with button id\n",
                id.stringId.chars);
        return;
    }
    int tcp_socket = socks_tcp_client_new(*server_addr);
    socks_set_nonblocking(tcp_socket);
    struct TCPBuffer tcp_buffer = protocol_tcp_buffer_new(tcp_socket);
    struct sockaddr_in self_udp_addr;
    socks_address_from_socket(app->server_search.udp_socket, &self_udp_addr);
    char message[64];
    sprintf(message, "udp_port=%u\nname=%s\n", socks_address_get_port(self_udp_addr), "client name placeholder");
    if (socks_tcp_send(tcp_buffer.sock, message, strlen(message) + 1) != 1) {
        fprintf(stderr, "app_server_search_connect_callback(): failed to send connection request\n");
        return;
    }
    struct StCEvent accepted_event;
    bool recivied_event = false;
    for (int i = 0; i < 1000; i++) {
        if (protocol_stc_recieve_event(app->server_search.udp_socket, &accepted_event)
            && accepted_event.type == SCET_ACCEPT) {
            recivied_event = true;
            break;
        }
        usleep(1000);
    }
    if (!recivied_event) {
        fprintf(stderr, "app_server_search_connect_callback(): connect acception timed out\n");
        return;
    }
    free(app->server_search.responses);
    app_init_lobby(app, app->server_search.udp_socket, tcp_buffer, server, accepted_event.accept.id);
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
                .color = COLOR_LIGHT_GRAY,
            };
            struct LittleButton host_button = {
                .id = CLAY_ID("HostButton"),
                .text = CLAY_STRING("host"),
                .color = COLOR_LIGHT_GRAY,
            };
            process_little_button(manual_button, NULL, (intptr_t) self);
            process_little_button(host_button, NULL, (intptr_t) self);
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
            struct AppServerSearchResponse response = self->server_search.responses[i];
            CLAY({
                .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(48) },
                .layout.childAlignment.y = CLAY_ALIGN_Y_CENTER,
                .layout.padding = { 16, 16, 8, 8 },
                .layout.childGap = 16,
                .border.width = { 0, 0, 0, 2, 0, },
                .border.color = COLOR_GRAY,
            }) {
                CLAY({
                    .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
                    .layout.childAlignment = { CLAY_ALIGN_X_LEFT, CLAY_ALIGN_Y_CENTER },
                    .layout.childGap = 16
                }) {
                    struct Button connect_button = {
                        .color = COLOR_ACENT_BLUE,
                        .id = CLAY_IDI("ConnectButton", i),
                        .text = CLAY_STRING("connect"),
                        .size = 32,
                    };
                    process_button(connect_button, app_server_search_connect_callback, (intptr_t) self, false);
                    char *player_num_chars = malloc(64);
                    sprintf(player_num_chars, "%zu players", response.player_number);
                    Clay_String player_num_string = {
                        .length = strlen(player_num_chars),
                        .chars = player_num_chars,
                    };
                    CLAY_TEXT(player_num_string, CLAY_TEXT_CONFIG({
                        .textColor = COLOR_LIGHT_BLACK,
                        .fontId = FONT_ID_MAIN32,
                        .fontSize = 24,
                    }));
                    freeing_query_add(&freeing_query, (void *) player_num_string.chars);
                }
                CLAY({
                    .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
                    .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
                }) {
                    Clay_String server_name = (Clay_String) {
                        .length = strlen(response.name),
                        .chars = malloc(32),
                    };
                    memcpy((char *) server_name.chars, response.name, 32);
                    CLAY_TEXT(server_name, CLAY_TEXT_CONFIG({
                        .textColor = COLOR_LIGHT_BLACK,
                        .fontId = FONT_ID_MAIN32,
                        .fontSize = 24,
                    }));
                    freeing_query_add(&freeing_query, (void *) server_name.chars);
                }
                CLAY({
                    .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
                    .layout.childAlignment = { CLAY_ALIGN_X_RIGHT, CLAY_ALIGN_Y_CENTER },
                    .layout.childGap = 16,
                }) {
                    char *ping_chars = malloc(32);
                    sprintf(ping_chars, "%.3fms", response.ping_time);
                    Clay_String ping_string = (Clay_String) {
                        .length = strlen(ping_chars),
                        .chars = ping_chars,
                    };
                    CLAY_TEXT(ping_string, CLAY_TEXT_CONFIG({
                        .textColor = COLOR_LIGHT_BLACK,
                        .fontId = FONT_ID_MAIN32,
                        .fontSize = 24,
                    }));
                    freeing_query_add(&freeing_query, (void *) ping_string.chars);

                    char *ip_chars = malloc(32);
                    socks_address_ip4_as_str(response.address, ip_chars);
                    Clay_String ip_string = (Clay_String) {
                        .length = strlen(ip_chars),
                        .chars = ip_chars,
                    };
                    CLAY_TEXT(ip_string, CLAY_TEXT_CONFIG({
                        .textColor = COLOR_LIGHT_BLACK,
                        .fontId = FONT_ID_MAIN32,
                        .fontSize = 24,
                    }));
                    freeing_query_add(&freeing_query, (void *) ip_string.chars);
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
                    .textColor = COLOR_LIGHT_BLACK,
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
