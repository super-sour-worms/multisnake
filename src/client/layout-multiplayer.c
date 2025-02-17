#ifndef MAIN
    #define MAIN
    #include <raylib.h>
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


Rectangle app_multiplayer_get_cell_rect(Vec2i16 pos, Vec2i16 offset, int cell_size) {
    return (Rectangle) {
        pos.x * cell_size + offset.x,
        pos.y * cell_size + offset.y,
        cell_size,
        cell_size
    };
}

Color app_multiplayer_get_apple_color(uint8_t color_index) {
    switch (color_index) {
        case 0:
            return (Color) { 0, 0, 0, 0 };
        case 1:
            return (Color) { 245, 183, 0, 255 };
        case 2:
            return (Color) { 220, 0, 115, 255 };
        case 3:
            return (Color) { 0, 139, 248, 255 };
        case 4:
            return (Color) { 137, 252, 0, 255 };
        default:
            return (Color) { 0, 0, 0, 255 };
    }
}

void app_multiplayer_draw_game(struct App *self) {
    Clay_ElementData field_data = Clay_GetElementData(CLAY_ID("GameField"));
    if (!field_data.found) {
        fprintf(stderr, "app_multiplayer_draw_game(): game field clay element not found\n");
        return;
    }
    struct SnakeGame game = protocol_history_predict_untill(&self->multiplayer.history, self->multiplayer.tick);
    Clay_BoundingBox field_rect = field_data.boundingBox;
    int max_world_dim = MAX(game.world_size.x, game.world_size.y);
    int min_screen_dim = MIN(field_rect.width, field_rect.height);
    int cell_size = min_screen_dim / max_world_dim;
    Vector2 field_size = { game.world_size.x * cell_size, game.world_size.y * cell_size };
    Vector2 unused_space = { field_rect.width - field_size.x, field_rect.height - field_size.y };
    Vec2i16 offset = { field_rect.x + unused_space.x / 2, field_rect.y + unused_space.y / 2 };
    Vector2 raylib_offset = { offset.x, offset.y };
    DrawRectangleV(raylib_offset, field_size,  color_raylib_from_clay(COLOR_LIGHT_GRAY));
    for (int x = 0; x < game.world_size.x; x++) {
        for (int y = 0; y < game.world_size.y; y++) {
            Rectangle rect = app_multiplayer_get_cell_rect((Vec2i16) { x, y }, offset, cell_size);
            DrawRectangleRec((Rectangle) { rect.x, rect.y, rect.width - 1, rect.height - 1 }, color_raylib_from_clay(COLOR_BACKGROUND_WHITE));
        }
    }
    for (size_t i = 0; i < game.snake_num; i++) {
        for (size_t j = 0; j < game.snakes[i].len; j++) {
            float perc = (float) j / (game.snakes[i].len - 1);
            Clay_Color seg_color;
            if (self->multiplayer.self_id == i) {
                seg_color =
                    color_interpolate((Clay_Color) { 164, 145, 211, 255 }, (Clay_Color) { 96, 214, 92, 255 }, perc);
            } else {
                seg_color =
                    color_interpolate((Clay_Color) { 0, 56, 168, 255 }, (Clay_Color) { 255, 185, 151, 255 }, perc);
            }
            if (game.snakes[i].died_at != 0) {
                seg_color = color_brighter(seg_color, -0.25);
            }
            Rectangle rect = app_multiplayer_get_cell_rect(game.snakes[i].pos[j], offset, cell_size);
            rect.x -= 1;
            rect.y -= 1;
            rect.width += 1;
            rect.height += 1;
            DrawRectangleRec(rect, color_raylib_from_clay(seg_color));
        }
    }
    for (size_t i = 0; i < game.apple_num; i++) {
        Rectangle rect = app_multiplayer_get_cell_rect(game.apples[i].pos, offset, cell_size);
        rect.width -= 1;
        rect.height -= 1;
        Color apple_color = app_multiplayer_get_apple_color(game.apples[i].color);
        DrawRectangleRec(rect, apple_color);
    }
    snakegame_destroy(&game);

    // im feeling like im writing this in js/css
    // have i really fallen this low
    //
    // CLAY({
    //     .layout.sizing = { CLAY_SIZING_FIT(), CLAY_SIZING_FIT() },
    // }) {
    //     for (int x = 0; x < self->multiplayer.game.world_size.x; x++) {
    //         CLAY({
    //             .layout.layoutDirection = CLAY_LEFT_TO_RIGHT,
    //             .layout.sizing = { CLAY_SIZING_FIT(), CLAY_SIZING_FIT() },
    //         }) {
    //             for (int y = 0; y < self->multiplayer.game.world_size.y; y++) {
    //                 CLAY({
    //                     .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
    //                     .layout.sizing = { CLAY_SIZING_FIT(), CLAY_SIZING_FIT() },
    //                 }) {
    //                 }
    //             }
    //         }
    //     }
    // }
    //
    // fuck it, i am not doing this
}

bool app_multiplayer_get_keyboard_dir(enum Dir *dir) {
    int key;
    bool dir_changed = false;
    while ((key = GetKeyPressed()) != 0) {
        switch (key) {
            case KEY_RIGHT:
                *dir = D_RIGHT;
                dir_changed = true;
                break;
            case KEY_DOWN:
                *dir = D_DOWN;
                dir_changed = true;
                break;
            case KEY_LEFT:
                *dir = D_LEFT;
                dir_changed = true;
                break;
            case KEY_UP:
                *dir = D_UP;
                dir_changed = true;
                break;
        }
    }
    return dir_changed;
}

void app_update_as_multiplayer(struct App *self) {
    struct StCEvent event;
    if (protocol_stc_recieve_event(self->multiplayer.udp_socket, &event)) {
        switch (event.type) {
            case SCET_TICK_SYNC: {
                self->multiplayer.tick = event.time_sync.tick;
                double curr_time = GetTime();
                double ping_time = curr_time - event.time_sync.time_since_tick;
                double aprox_time_since_server_tick = event.time_sync.time_since_tick + ping_time / 2;
                self->multiplayer.last_tick_time = curr_time - aprox_time_since_server_tick;
                while (curr_time - self->multiplayer.last_tick_time > TARGET_UPDATE_TIME) {
                    self->multiplayer.last_tick_time += TARGET_UPDATE_TIME;
                }
                return;
            }
            case SCET_DIR_CHANGED:
                protocol_history_add_event(&self->multiplayer.history, &event);
                break;
            case SCET_APPLE_EATEN:
                protocol_history_add_event(&self->multiplayer.history, &event);
                break;
            case SCET_DIED:
                protocol_history_add_event(&self->multiplayer.history, &event);
                break;
            case SCET_ENDING_GAME:
                protocol_history_destroy(&self->multiplayer.history);
                app_init_results(self, self->multiplayer.udp_socket, self->multiplayer.server,
                                 self->multiplayer.self_id, event.ending_game, self->multiplayer.client_names);
                return;
            default:
                fprintf(stderr, "app_update_as_multiplayer(): unknown stc event\n");
                break;
        }
    }
    char *message = protocol_tcp_buffer_get_message(&self->multiplayer.server.tcp_buffer);
    if (message != NULL) {
        if (!protocol_recieve_state(message, &self->multiplayer.history.state)) {
            fprintf(stderr, "app_update_as_multiplayer(): failed to recieve game state\n");
        }
    }
    if (GetTime() - self->multiplayer.last_tick_time > TARGET_UPDATE_TIME) {
        self->multiplayer.tick += 1;
        self->multiplayer.last_tick_time = GetTime();
    }
    if (GetTime() - self->multiplayer.last_time_sync_time > self->config.target_time_sync_time) {
        struct CtSEvent event = {
            .type = CSET_TIME_SYNC_REQ,
            .time_sync_request.time = GetTime(),
        };
        protocol_cts_send_event(self->multiplayer.udp_socket, self->multiplayer.server.address, event);
        self->multiplayer.last_time_sync_time = GetTime();
    }
    enum Dir dir;
    if (app_multiplayer_get_keyboard_dir(&dir)) {
        struct StCEvent hist_event = {
            .type = SCET_DIR_CHANGED,
            .dir_changed.dir = dir,
            .dir_changed.snake_id = self->multiplayer.self_id,
            .dir_changed.tick = self->multiplayer.tick,
        };
        protocol_history_add_event(&self->multiplayer.history, &hist_event);
        struct CtSEvent serv_event = {
            .type = CSET_CHANGE_DIR,
            .change_dir.dir = dir,
        };
        protocol_cts_send_event(self->multiplayer.udp_socket, self->multiplayer.server.address, serv_event);
    }
    Clay_BeginLayout();
    CLAY({
        .id = CLAY_ID("Root"),
        .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
        .layout.childAlignment.x = CLAY_ALIGN_X_RIGHT,
        .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
        .backgroundColor = COLOR_BLACK,
    }) {
        CLAY({
            .id = CLAY_ID("GameField"),
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
            .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
            .scroll.vertical = true,
            .backgroundColor = COLOR_GRAY,
        }) {}
    }
    Clay_RenderCommandArray commands = Clay_EndLayout();
    BeginDrawing();
        ClearBackground(BLACK);
        Clay_Raylib_Render(commands, self->fonts);
        app_multiplayer_draw_game(self);
    EndDrawing();
}
