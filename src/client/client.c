#include <raylib.h>
#include <raymath.h>
#if PLATFORM == PLATFORM_UNIX
    #include "../../deps/raylib-5.5_linux_amd64/include/raylib.h"
#else
    #include "../../deps/raylib-5.5_win64_mingw-w64/include/raylib.h"
#endif

#define CLAY_IMPLEMENTATION
#include "../../deps/clay/clay.h"
#include "../../deps/clay/clay_renderer_raylib.c"


#include "../snake.c"
#include "../network/socks.c"
#include "../network/protocol-udp.c"


#define FONT_ID_MAIN16 0
#define FONT_ID_MAIN32 1
#define FONT_ID_MAIN64 2


#define COLOR_BLACK (Clay_Color) { 0, 0, 0, 255 }
#define COLOR_BACKGROUND_WHITE (Clay_Color) { 240, 240, 240, 255 }
#define COLOR_WHITE (Clay_Color) { 255, 255, 255, 255 }
#define COLOR_GRAY (Clay_Color) { 120, 120, 120, 255 }
#define COLOR_ACENT_RED (Clay_Color) { 240, 20, 40, 255 }
#define COLOR_ACENT_BLUE (Clay_Color) { 80, 40, 255, 255 }


struct ColorHSL {
    double h, s, l, a;
};

struct ColorHSL color_hsl_from_rgb(Clay_Color rgb) {
    double r = rgb.r / 255, g = rgb.g / 255, b = rgb.b / 255, a = rgb.a / 255;
    double maxv = fmax(fmax(r, g), b), minv = fmin(fmin(r, g), b), d = maxv - minv;
    struct ColorHSL hsl = {
        .h = 0,
        .s = 0,
        .l = (maxv + minv) / 2,
        .a = a,
    };
    if (maxv != minv) {
        hsl.s = hsl.l > 0.5 ? d / (2 - maxv - minv) : d / (maxv + minv);
        if (maxv == r) {
            hsl.h = (g - b) / d + (g < b ? 6 : 0);
        }
        else if (maxv == g) {
            hsl.h = (b - r) / d + 2;
        }
        else if (maxv == b) {
            hsl.h = (r - g) / d + 4;
        }
        hsl.h /= 6;
    }
    return hsl;
}

float color_hsl_hue_to_rgb(float p, float q, float t) {
    if (t < 0) { // TODO: Try out clamp or while
        t += 1;
    } else if (t > 1) {
        t -= 1;
    }
    if (t < 1.0 / 6) {
        return p + (q - p) * 6 * t;
    } else if (t < 0.5) {
        return q;
    } else if (t < 2.0 / 3) {
        return p + (q - p) * (2.0 / 3 - t) * 6;
    }
    return p;
}

Clay_Color color_hsl_to_rgb(struct ColorHSL hsl){
    if (hsl.s == 0) {
        return (Clay_Color) {
            .r = 255 * hsl.l,
            .g = 255 * hsl.l,
            .b = 255 * hsl.l,
            .a = 255 * hsl.a
        };
    }
    float q;
    if (hsl.l < 0.5) {
        q = hsl.l * (1 + hsl.s);
    } else {
        q = hsl.l + hsl.s - (hsl.l * hsl.s);
    }
    float p = 2 * hsl.l - q;
    return (Clay_Color) {
        .r = 255 * color_hsl_hue_to_rgb(p, q, hsl.h + 1. / 3),
        .g = 255 * color_hsl_hue_to_rgb(p, q, hsl.h),
        .b = 255 * color_hsl_hue_to_rgb(p, q, hsl.h - 1. / 3),
        .a = 255 * hsl.a
    };
}

Clay_Color color_interpolate(Clay_Color a, Clay_Color b, float percent) {
    return (Clay_Color) {
        .r = (a.r * percent) + (b.r * (1 - percent)),
        .g = (a.g * percent) + (b.g * (1 - percent)),
        .b = (a.b * percent) + (b.b * (1 - percent)),
        .a = 255,
    };
}

Clay_Color color_brighter(Clay_Color color, float percent) {
    struct ColorHSL hsl = color_hsl_from_rgb(color);
    hsl.l *= percent;
    return color_hsl_to_rgb(hsl);
}


void button(Clay_ElementId id, Clay_String button_text, Clay_Color base_color,
            void (*hover_callback)(Clay_ElementId, Clay_PointerData, intptr_t), intptr_t usr_data) {
    CLAY({
        .id = id,
        .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
        .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_BOTTOM },
    }) {
        Clay_OnHover(hover_callback, usr_data);
        bool root_hovered = Clay_Hovered();
        Clay_Color hover_base_color = root_hovered ? color_brighter(base_color, 1.25) : base_color;
        if (root_hovered) {
            CLAY({
                .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(4) },
            }) {}
        }
        CLAY({
            .backgroundColor = color_brighter(hover_base_color, 0.5),
            .layout.padding = { 0, 0, 0, root_hovered ? 4 : 8 },
            .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_TOP },
            .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
            .cornerRadius = CLAY_CORNER_RADIUS(8),
        }) {
            CLAY({
                .backgroundColor = hover_base_color,
                .layout.padding = { 16, 16, 8, 8 },
                .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
                .cornerRadius = CLAY_CORNER_RADIUS(8),
            }) {
                CLAY_TEXT(button_text, CLAY_TEXT_CONFIG({
                    .fontId = FONT_ID_MAIN32,
                    .fontSize = 32,
                    .textColor = COLOR_WHITE,
                }));
            }
        }
    }
}


struct App {
    enum AppType {
        AT_MAIN_MENU,
    } type;

    Font fonts[3];
    struct {
        struct AppMainMenu {
            size_t active_button;
        } main_menu;
    };
};

void app_init_main_menu(struct App *self) {
    *self = (struct App) {
        .type = AT_MAIN_MENU,
        .main_menu = {
        },
    };
}

void app_main_menu_callbacks(Clay_ElementId id, Clay_PointerData pointer, intptr_t usr_data) {
    struct App *app = (struct App *) usr_data;
    if (pointer.state == CLAY_POINTER_DATA_RELEASED_THIS_FRAME) {
        if (id.id == CLAY_ID("button-singeplayer").id) {
            printf("single!\n");
        } else if (id.id == CLAY_ID("button-multiplayer").id) {
            printf("multi!\n");
        } else if (id.id == CLAY_ID("button-settings").id) {
            printf("settings!\n");
        } else if (id.id == CLAY_ID("button-exit").id) {
            printf("exit!\n");
        } else {
            fprintf(stderr, "app_main_menu_callbacks(): cannot match id \"%s\"\n", id.stringId.chars);
        }
    }
};

void app_update_as_main_menu(struct App *self) {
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
                button(CLAY_ID("button-singeplayer"), CLAY_STRING("singleplayer"), COLOR_ACENT_BLUE,
                       app_main_menu_callbacks, (intptr_t) self);
                button(CLAY_ID("button-multiplayer"), CLAY_STRING("multiplayer"), COLOR_ACENT_BLUE,
                       app_main_menu_callbacks, (intptr_t) self);
                button(CLAY_ID("button-settings"), CLAY_STRING("settings"), COLOR_ACENT_BLUE, app_main_menu_callbacks,
                       (intptr_t) self);
                button(CLAY_ID("button-exit"), CLAY_STRING("exit"), COLOR_ACENT_RED, app_main_menu_callbacks,
                       (intptr_t) self);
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
    //     if (GuiButton(gui_center_rect((Rectangle){half_width, half_height - 60, 180, 30}), "#131#singleplayer")) {
    //         self->state = AS_SINGLEPLAYER;
    //         self->singleplayer.snakegame = snakegame_init(1, 3);
    //         self->singleplayer.last_update_time = GetTime();
    //     }
    //     if (GuiButton(gui_center_rect((Rectangle){half_width, half_height, 180, 30}), "#172#multiplayer")) {
    //         self->server_search = (struct AppServerSearch) {
    //             .scroll = {0, 0},
    //             .udp_socket = socks_udp_new(0),
    //             .servers = malloc(0),
    //             .server_counter = 0,
    //             .last_broadcast = 0,
    //             .manual_ip_field = malloc(1024),
    //         };
    //         self->server_search.manual_ip_field[0] = '\0';
    //         if (self->server_search.udp_socket >= 0) {
    //             socks_set_nonblocking(self->server_search.udp_socket);
    //             socks_udp_allow_broadcast(self->server_search.udp_socket);
    //             self->state = AS_SERVER_SEARCH;
    //         } else {
    //             fprintf(stderr, "failed to create udp socket\n");
    //         }
    //     }
}

void app_mainloop(struct App *self) {
    while (!WindowShouldClose()) {
        Clay_SetLayoutDimensions((Clay_Dimensions) { GetScreenWidth(), GetScreenHeight() });
        Vector2 mouse_position = GetMousePosition();
        Clay_SetPointerState((Clay_Vector2) { mouse_position.x, mouse_position.y }, IsMouseButtonDown(0));
        switch (self->type) {
            case AT_MAIN_MENU:
                app_update_as_main_menu(self);
                break;
        }
    }
}

int main() {
    Clay_Raylib_Initialize(1080, 720, "snake", FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI | FLAG_MSAA_4X_HINT
                                               | FLAG_VSYNC_HINT);
    uint64_t clay_min_memory = Clay_MinMemorySize();
    Clay_Arena clay_arena = Clay_CreateArenaWithCapacityAndMemory(clay_min_memory, malloc(clay_min_memory));
    Clay_ErrorHandler clay_error_handler = { Clay__ErrorHandlerFunctionDefault };
    Clay_Initialize(clay_arena, (Clay_Dimensions) { GetScreenWidth(), GetScreenHeight() }, clay_error_handler);

    struct App self;
    app_init_main_menu(&self);
    self.fonts[FONT_ID_MAIN16] = LoadFontEx("resources/good-matcha-font/good-matcha.otf", 16, NULL, 0);
    SetTextureFilter(self.fonts[FONT_ID_MAIN16].texture, TEXTURE_FILTER_TRILINEAR);
    self.fonts[FONT_ID_MAIN32] = LoadFontEx("resources/good-matcha-font/good-matcha.otf", 32, NULL, 0);
    SetTextureFilter(self.fonts[FONT_ID_MAIN32].texture, TEXTURE_FILTER_TRILINEAR);
    self.fonts[FONT_ID_MAIN64] = LoadFontEx("resources/good-matcha-font/good-matcha.otf", 64, NULL, 0);
    SetTextureFilter(self.fonts[FONT_ID_MAIN64].texture, TEXTURE_FILTER_TRILINEAR);
    Clay_SetMeasureTextFunction(Raylib_MeasureText, self.fonts);
    app_mainloop(&self);
    return 0;
}
