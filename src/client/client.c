#include <raylib.h>
#include <raymath.h>
#include <stdint.h>
#if PLATFORM == PLATFORM_UNIX
    #include "../../deps/raylib-5.5_linux_amd64/include/raylib.h"
#else
    #include "../../deps/raylib-5.5_win64_mingw-w64/include/raylib.h"
#endif

#define CLAY_IMPLEMENTATION
#include "../../deps/clay/clay.h"
#include "../../deps/clay/clay_renderer_raylib.c"


#define MAIN
#include "../snake.c"
#include "../network/socks.c"
#include "../network/protocol-udp.c"
#include "client.h"


void app_init_main_menu(struct App *self) {
    self->type = AT_MAIN_MENU;
    self->main_menu = (struct AppMainMenu) {
        .active_button = -1,
    };
}

void app_init_exit(struct App *self) {
    self->type = AT_EXIT;
}

#include "ui.c"
#include "layout-main-menu.c"
#include "layout-server-search.c"

void app_mainloop(struct App *self) {
    while (!WindowShouldClose()) {
        Clay_SetLayoutDimensions((Clay_Dimensions) { GetScreenWidth(), GetScreenHeight() });
        switch (self->type) {
            case AT_MAIN_MENU:
                app_update_as_main_menu(self);
                break;
            // case AT_SERVER_SEARCH:
            //     app_update_as_server_search(self);
            //     break;
            case AT_EXIT:
                freeing_query_free(&freeing_query);
                return;
                break;
            }
        Vector2 mouse_position = GetMousePosition();
        Clay_SetPointerState((Clay_Vector2) { mouse_position.x, mouse_position.y }, IsMouseButtonDown(0));
        freeing_query_free(&freeing_query);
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
