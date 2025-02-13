struct App {
    enum AppType {
        AT_MAIN_MENU,
        AT_SERVER_SEARCH,
        AT_EXIT,
    } type;

    Font fonts[3];
    struct AppMainMenu {
        ssize_t active_button;
    } main_menu;
    struct AppServerSearch {
        int udp_socket;
    } server_search;
};

void app_init_main_menu(struct App *self);
void app_init_exit(struct App *self);
