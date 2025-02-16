#ifndef MAIN
    #define MAIN
    #include <stdint.h>

    #include <raylib.h>
    #include <raymath.h>
    #include <netinet/in.h>
    #include "../../deps/clay/clay.h"
    #include "../../deps/clay/clay_renderer_raylib.c"

    #include "../snake.c"
    #include "../network/protocol-udp.c"
    #include "../network/protocol-tcp.c"
    #include "client.h"
#endif


#define FONT_ID_MAIN16 0
#define FONT_ID_MAIN32 1
#define FONT_ID_MAIN64 2


#define COLOR_BLACK (Clay_Color) { 0, 0, 0, 255 }
#define COLOR_LIGHT_BLACK (Clay_Color) { 16, 16, 16, 255 }
#define COLOR_BACKGROUND_WHITE (Clay_Color) { 240, 240, 240, 255 }
#define COLOR_WHITE (Clay_Color) { 255, 255, 255, 255 }
#define COLOR_LIGHT_GRAY (Clay_Color) { 180, 180, 180, 255 }
#define COLOR_GRAY (Clay_Color) { 120, 120, 120, 255 }
#define COLOR_ACENT_RED (Clay_Color) { 240, 20, 40, 255 }
#define COLOR_ACENT_BLUE (Clay_Color) { 80, 40, 255, 255 }


struct FreeingQuery {
    size_t number, capacity;
    void **pointers;
} freeing_query;

void freeing_query_add(struct FreeingQuery *query, void *pointer) {
    if (query->number + 1 > query->capacity) {
        query->capacity += 16;
        query->pointers = realloc(query->pointers, query->capacity * sizeof(void *));
    }
    query->pointers[query->number] = pointer;
    query->number += 1;
}

void freeing_query_free(struct FreeingQuery *query) {
    for (size_t i = 0; i < query->number; i++) {
        free(query->pointers[i]);
    }
    query->number = 0;
}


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
    if (maxv == minv) {
        return hsl;
    }
    hsl.s = (hsl.l > 0.5) ? d / (2 - maxv - minv) : d / (maxv + minv);
    if (maxv == r) {
        hsl.h = (g - b) / d + ((g < b) ? 6 : 0);
    }
    else if (maxv == g) {
        hsl.h = (b - r) / d + 2;
    }
    else if (maxv == b) {
        hsl.h = (r - g) / d + 4;
    }
    hsl.h /= 6;
    return hsl;
}

double color_hsl_hue_to_rgb(double p, double q, double t) {
    if (t < 0) {
        t += 1;
    } else if (t > 1) {
        t -= 1;
    }
    if (6 * t < 1) {
        return p + (q - p) * 6 * t;
    } else if (2 * t < 1) {
        return q;
    } else if (3 * t < 2) {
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
    double q = (hsl.l < 0.5) ? hsl.l * (1 + hsl.s) : hsl.l + hsl.s - (hsl.l * hsl.s);
    double p = 2 * hsl.l - q;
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

Color color_raylib_from_clay(Clay_Color color) {
    return (Color) { color.r, color.g, color.b, color.a };
}

Clay_Color color_brighter(Clay_Color color, float percent) {
    struct ColorHSL hsl = color_hsl_from_rgb(color);
    hsl.l = Clamp(hsl.l + percent, 0, 1);
    return color_hsl_to_rgb(hsl);
    return color;
}

Clay_Color color_transparenter(Clay_Color color, float percent) {
    color.a = Clamp(color.a + percent * 255, 0, 255);
    return color;
}


typedef void HoverCallback(Clay_ElementId, Clay_PointerData, intptr_t);


struct LittleButton {
    Clay_ElementId id;
    Clay_String text;
    Clay_Color color;
};

void process_little_button(struct LittleButton button, HoverCallback *hover_callback, intptr_t usr_data) {
    CLAY({
        .id = button.id,
        .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
        .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
        .border.width = CLAY_BORDER_OUTSIDE(2),
        .border.color =
            Clay_Hovered() ? color_transparenter(button.color, -0.25) : color_transparenter(button.color, -0.5),
        .cornerRadius = CLAY_CORNER_RADIUS(4),
        .layout.padding = { 8, 8, 2, 2 },
    }) {
        if (hover_callback != NULL) {
            Clay_OnHover(hover_callback, usr_data);
        }
        CLAY_TEXT(button.text, CLAY_TEXT_CONFIG({
            .fontId = FONT_ID_MAIN32,
            .fontSize = 20,
            .textColor = Clay_Hovered() ? color_brighter(button.color, 0.1) : button.color,
        }));
    }
}


struct Button {
    Clay_ElementId id;
    Clay_String text;
    Clay_Color color;
    uint16_t size;
};

void process_button(struct Button button, HoverCallback *hover_callback, intptr_t usr_data, bool is_active) {
    CLAY({
        .id = button.id,
        .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
        .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_BOTTOM },
        .layout.sizing.height = button.size,
    }) {
        if (hover_callback != NULL) {
            Clay_OnHover(hover_callback, usr_data);
        }
        is_active = is_active || Clay_Hovered();
        bool is_pressed = Clay_Hovered() && IsMouseButtonDown(0);
        Clay_Color hover_base_color = is_active ? color_brighter(button.color, 0.1) : button.color;
        if (is_active) {
            CLAY({
                .layout.sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(is_pressed ? 8 : 4) },
            }) {}
        }
        CLAY({
            .backgroundColor = color_brighter(hover_base_color, -0.2),
            .layout.padding = { 0, 0, 0, (is_active ? 0 : 4) + (is_pressed ? 0 : 4) },
            .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_TOP },
            .layout.layoutDirection = CLAY_TOP_TO_BOTTOM,
            .cornerRadius = CLAY_CORNER_RADIUS((float) button.size / 8),
        }) {
            CLAY({
                .backgroundColor = hover_base_color,
                .layout.padding = { button.size / 4, button.size / 4, button.size / 8, button.size / 8 },
                .layout.childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
                .cornerRadius = CLAY_CORNER_RADIUS((float) button.size / 8),
            }) {
                CLAY_TEXT(button.text, CLAY_TEXT_CONFIG({
                    .fontId = FONT_ID_MAIN32,
                    .fontSize = button.size / 2,
                    .textColor = COLOR_WHITE,
                }));
            }
        }
    }
}


typedef void ButtonCallback(Clay_ElementId, intptr_t);

struct ButtonsContainer {
    size_t buttons_number;
    struct Button buttons[];
};

struct WrappedCallback {
    ButtonCallback *callback;
    intptr_t usr_data;
    ssize_t *active_index;
};

void buttons_container_hover_callback(Clay_ElementId id, Clay_PointerData pointer, intptr_t usr_data) {
    struct WrappedCallback *wrapped_callback = (struct WrappedCallback *) usr_data;
    if (wrapped_callback->active_index != NULL) {
        *wrapped_callback->active_index = -1;
    }
    if (pointer.state == CLAY_POINTER_DATA_RELEASED_THIS_FRAME) {
        wrapped_callback->callback(id, wrapped_callback->usr_data);
    }
};

void process_buttons_container(struct ButtonsContainer *container, ButtonCallback *callback, intptr_t usr_data,
                               ssize_t *active_index) {
    if (IsKeyPressed(KEY_DOWN)) {
        if (*active_index == -1) {
            *active_index = 0;
        } else if (*active_index != (ssize_t) container->buttons_number - 1) {
            *active_index += 1;
        }
    }
    if (IsKeyPressed(KEY_UP)) {
        if (*active_index == -1) {
            *active_index = 0;
        } else if (*active_index != 0) {
            *active_index -= 1;
        }
    }
    if (IsKeyPressed(KEY_ENTER) && *active_index != -1) {
        callback(container->buttons[*active_index].id, usr_data);
    }
    for (size_t i = 0; i < container->buttons_number; i++) {
        struct WrappedCallback *wrapped_data = malloc(sizeof(struct WrappedCallback));
        freeing_query_add(&freeing_query, wrapped_data);
        *wrapped_data = (struct WrappedCallback) {
            .callback = callback,
            .usr_data = usr_data,
            .active_index = active_index,
        };
        process_button(container->buttons[i], &buttons_container_hover_callback, (intptr_t) wrapped_data,
                       i == *active_index);
    }
}
