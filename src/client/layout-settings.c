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


void app_settings_apply_button_callback(Clay_ElementId id, Clay_PointerData pointer, intptr_t usr_data) {
    if (pointer.state != CLAY_POINTER_DATA_RELEASED_THIS_FRAME) {
        return;
    }
    struct App *app = (struct App *) usr_data;
    // TODO: free
    app_init_main_menu(app);
}

void app_settings_process_header(struct App *self) {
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
            struct LittleButton apply_button = {
                .id = CLAY_ID("ApplyButton"),
                .text = CLAY_STRING("apply changes"),
                .color = COLOR_WHITE,
            };
            process_little_button(apply_button, app_settings_apply_button_callback, (intptr_t) self);
        }
        CLAY({
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
            .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
        }) {
            CLAY_TEXT(CLAY_STRING("settings"), CLAY_TEXT_CONFIG({
                .fontSize = 24,
                .fontId = FONT_ID_MAIN32,
                .textColor = COLOR_WHITE,
            }));
        }
        CLAY({ .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() } }) {}
    }
}

void app_settings_process_body(struct App *self) {
    CLAY({
        .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
        .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
        .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
        .scroll.vertical = true,
    }) {
        CLAY({
            .backgroundColor = COLOR_LIGHT_BLACK,
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIT() },
            .layout.padding = CLAY_PADDING_ALL(16),
        .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
        }) {
            CLAY_TEXT(
                CLAY_STRING(">>> under >>> construction >>>"),
                CLAY_TEXT_CONFIG({
                    .textColor = { 250, 200, 40, 255 },
                    .fontId = FONT_ID_MAIN64,
                    .fontSize = 48,
                })
            );
        }
    }
}

void app_update_as_settings(struct App *self) {
    Clay_BeginLayout();
    CLAY({
        .id = CLAY_ID("Root"),
        .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
        .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
        .backgroundColor = COLOR_BACKGROUND_WHITE,
    }) {
        app_settings_process_header(self);
        CLAY({
            .id = CLAY_ID("Body"),
            .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
            .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
        }) {
            app_settings_process_body(self);
        }
    }
    Clay_RenderCommandArray commands = Clay_EndLayout();
    BeginDrawing();
        ClearBackground(BLACK);
        Clay_Raylib_Render(commands, self->fonts);
    EndDrawing();
}
