#ifndef MAIN
    #include <raylib.h>
    #include <raymath.h>
    #include <stdint.h>
    #if PLATFORM == PLATFORM_UNIX
        #include "../../deps/raylib-5.5_linux_amd64/include/raylib.h"
    #else
        #include "../../deps/raylib-5.5_win64_mingw-w64/include/raylib.h"
    #endif

    #include "../../deps/clay/clay.h"
    #include "../../deps/clay/clay_renderer_raylib.c"


    #include "../snake.c"
    #include "../network/socks.c"
    #include "../network/protocol-udp.c"
    #include "ui.c"
    #include "client.h"
#endif

// void app_main_menu_button_actions(Clay_ElementId id, intptr_t usr_data) {
//     struct App *app = (struct App *) usr_data;
//     if (id.id == CLAY_ID("button-singeplayer").id) {
//         printf("single!\n");
//     } else if (id.id == CLAY_ID("button-multiplayer").id) {
//         printf("multi!\n");
//     } else if (id.id == CLAY_ID("button-settings").id) {
//         printf("settings!\n");
//     } else if (id.id == CLAY_ID("button-exit").id) {
//         app_init_exit(app);
//         printf("exit!\n");
//     } else {
//         fprintf(stderr, "app_main_menu_button_actions(): cannot match id \"%s\"\n", id.stringId.chars);
//     }
// };

void app_update_as_server_search(struct App *self) {
    Clay_Sizing sizing_expand = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() };
    char version_label[64];
    sprintf(version_label, "protocol version 0x%02x", PROTOCOL_VERSION);
    Clay_BeginLayout();
        CLAY({
            .id = CLAY_ID("Root"),
            .layout.sizing = sizing_expand,
            .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
            .backgroundColor = COLOR_BACKGROUND_WHITE,
        }) {
            CLAY({
                .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_PERCENT(0.25)},
                .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
                .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
                .layout.childGap = 16,
            }) {
                CLAY_TEXT(CLAY_STRING("multisnake"), CLAY_TEXT_CONFIG({
                    .textColor = COLOR_ACENT_RED,
                    .fontId = FONT_ID_MAIN64,
                    .fontSize = 64,
                }));
                CLAY_TEXT(CLAY_STRING("school project written in c, using raylib, clay, and bsd sockets"),
                    CLAY_TEXT_CONFIG({
                        .textColor = COLOR_GRAY,
                        .fontId = FONT_ID_MAIN32,
                        .fontSize = 24,
                    })
                );
            }
            CLAY({
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_PERCENT(0.5)},
                    .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
                    .layoutDirection = CLAY_TOP_TO_BOTTOM,
                    .childGap = 8,
                },
            }) {
            }
            CLAY({
                .layout.sizing = sizing_expand,
                .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
                .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
            }) {
                CLAY_TEXT(CLAY_STRING("lspvpsko game"),
                    CLAY_TEXT_CONFIG({
                        .textColor = COLOR_GRAY,
                        .fontId = FONT_ID_MAIN16,
                        .fontSize = 16,
                    })
                );
                Clay_String label_string = { .length = strlen(version_label), .chars = version_label };
                CLAY_TEXT(label_string,
                    CLAY_TEXT_CONFIG({
                        .textColor = COLOR_GRAY,
                        .fontId = FONT_ID_MAIN16,
                        .fontSize = 12,
                    })
                );
            }
        }
    Clay_RenderCommandArray commands = Clay_EndLayout();
    BeginDrawing();
        ClearBackground(BLACK);
        Clay_Raylib_Render(commands, self->fonts);
    EndDrawing();
}
