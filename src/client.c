#include "snake.c"


int main(void) {
    double prev_upd_time = GetTime();
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "snake");
    SetTargetFPS(TARGET_FPS);
    SetWindowMinSize(480, 360);
    srand(time(NULL));
    struct App app = app_new();
    GuiSetStyle(DEFAULT, TEXT_SIZE, 20);
    GuiSetStyle(DEFAULT, TEXT_SPACING, 4);

    while (!WindowShouldClose()) {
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
            case appstate_main_menu:
                app_mainmenu(&app);
                break;
            case appstate_game:
                snake_update_dir(&app.game.snake);
                if (GetTime() - prev_upd_time >= TARGET_UPDATE_TIME) {
                    if (snakegame_update(&app.game)) {
                        app.state = appstate_gameover;
                    }
                    snakegame_draw(&app.game);
                    prev_upd_time = GetTime();
                } else {
                    PollInputEvents();
                }
                break;
            case appstate_gameover:
                app_gameover(&app);
                break;
            case appstate_exit:
                goto exit;
        }
    }

    exit:
    app_destroy(&app);
    CloseWindow();
    return 0;
}
