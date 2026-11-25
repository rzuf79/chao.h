#define RGFWDEF

#ifdef PLATFORM_DESKTOP_IMPLEMENTATION

#ifdef _WIN32
#include <direct.h>
#else
#include <time.h>
#include <sys/stat.h>
#endif

#define RGFW_IMPLEMENTATION
#include "../3rd_party/RGFW.h"

uint32_t desktop_time_ms(void) {
#ifdef _WIN32
    static LARGE_INTEGER frequency;
    if (frequency.QuadPart == 0) {
        QueryPerformanceFrequency(&frequency);
    }
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (uint32_t)(counter.QuadPart * 1000 / frequency.QuadPart);
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
#endif
}

void desktop_make_dir(const char* path) {
#ifdef _WIN32
    _mkdir(path);
#else
    mkdir(path, 0755);
#endif
}

void desktop_setup_scaling(RGFW_window* window) {
#ifdef __APPLE__
    id ns_window = (id)RGFW_window_getWindow_OSX(window);
    id view = ((id (*)(id, SEL))objc_msgSend)(ns_window, sel_registerName("contentView"));
    ((void (*)(id, SEL, BOOL))objc_msgSend)(view, sel_registerName("setWantsLayer:"), YES);
    ((void (*)(id, SEL, long))objc_msgSend)(view, sel_registerName("setLayerContentsPlacement:"), 0);
    id layer = ((id (*)(id, SEL))objc_msgSend)(view, sel_registerName("layer"));
    id ns_string = (id)objc_getClass("NSString");
    SEL from_utf8 = sel_registerName("stringWithUTF8String:");
    id gravity = ((id (*)(id, SEL, const char*))objc_msgSend)(ns_string, from_utf8, "resize");
    id filter = ((id (*)(id, SEL, const char*))objc_msgSend)(ns_string, from_utf8, "nearest");
    ((void (*)(id, SEL, id))objc_msgSend)(layer, sel_registerName("setContentsGravity:"), gravity);
    ((void (*)(id, SEL, id))objc_msgSend)(layer, sel_registerName("setMagnificationFilter:"), filter);
#else
    (void)window;
#endif
}

#elif !defined(PLATFORM_DESKTOP_H)
#define PLATFORM_DESKTOP_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "../3rd_party/RGFW.h"
#include "../input.h"

#ifdef __APPLE__
#define DESKTOP_PIXEL_FORMAT RGFW_formatRGBA8
#else
#define DESKTOP_PIXEL_FORMAT RGFW_formatBGRA8
#endif

uint32_t desktop_time_ms(void);
void desktop_make_dir(const char* path);
void desktop_setup_scaling(RGFW_window* window);

RGFW_window* desktop_window;
RGFW_surface* desktop_surface;
uint32_t* desktop_surface_pixels;
int* desktop_column_map;
int desktop_surface_w;
int desktop_surface_h;
int desktop_canvas_w;
int desktop_canvas_h;
int desktop_notified_w;
int desktop_notified_h;
float desktop_wheel_remainder;

int desktop_to_custom_key(RGFW_key key);

void(*platform_window_resized)(int width, int height) = NULL;

void desktop_notify_resized(int width, int height) {
    if (width == desktop_notified_w && height == desktop_notified_h) {
        return;
    }
    desktop_notified_w = width;
    desktop_notified_h = height;
    if (platform_window_resized) {
        (*platform_window_resized)(width, height);
    }
}

void platform_resize(int width, int height) {
    desktop_canvas_w = width;
    desktop_canvas_h = height;
}

void platform_init(const char* window_name, int width, int height) {
    desktop_window = RGFW_createWindow(window_name, 0, 0, width, height, RGFW_windowCenter);
    desktop_notified_w = width;
    desktop_notified_h = height;
    desktop_setup_scaling(desktop_window);
    platform_resize(width, height);
}

void platform_set_window_size(int width, int height) {
    RGFW_window_resize(desktop_window, width, height);
    RGFW_window_center(desktop_window);
    desktop_notify_resized(width, height);
}

void desktop_free_surface() {
    if (desktop_surface) {
        RGFW_surface_free(desktop_surface);
        desktop_surface = NULL;
    }
    free(desktop_surface_pixels);
    free(desktop_column_map);
    desktop_surface_pixels = NULL;
    desktop_column_map = NULL;
    desktop_surface_w = 0;
    desktop_surface_h = 0;
}

void desktop_create_surface(int width, int height) {
    desktop_free_surface();
    desktop_surface_pixels = (uint32_t*)malloc(width * height * sizeof(uint32_t));
    desktop_column_map = (int*)malloc(width * sizeof(int));
    desktop_surface = RGFW_window_createSurface(desktop_window, (u8*)desktop_surface_pixels, width, height, DESKTOP_PIXEL_FORMAT);
    desktop_surface_w = width;
    desktop_surface_h = height;
}

static inline uint32_t desktop_convert_pixel(uint32_t rgba) {
#ifdef __APPLE__
    return __builtin_bswap32(rgba) | 0xFF000000;
#else
    return (rgba >> 8) | 0xFF000000;
#endif
}

// Cocoa stretches the surface to the window itself; Windows and X11 blit it 1:1.
void platform_set_pixels(uint32_t* pixels, int width, int height) {
    int window_w, window_h;
    RGFW_window_getSize(desktop_window, &window_w, &window_h);
    if (window_w <= 0 || window_h <= 0 || width <= 0 || height <= 0) {
        return;
    }

#ifdef __APPLE__
    int surface_w = width < window_w ? width : window_w;
    int surface_h = height < window_h ? height : window_h;
#else
    int surface_w = window_w;
    int surface_h = window_h;
#endif

    if (surface_w != desktop_surface_w || surface_h != desktop_surface_h) {
        desktop_create_surface(surface_w, surface_h);
    }

    for (int x = 0; x < surface_w; ++x) {
        desktop_column_map[x] = x * width / surface_w;
    }

    int last_src_y = -1;
    for (int y = 0; y < surface_h; ++y) {
        uint32_t* dst = desktop_surface_pixels + y * surface_w;
        int src_y = y * height / surface_h;
        if (src_y == last_src_y) {
            memcpy(dst, dst - surface_w, surface_w * sizeof(uint32_t));
            continue;
        }
        uint32_t* src = pixels + src_y * width;
        for (int x = 0; x < surface_w; ++x) {
            dst[x] = desktop_convert_pixel(src[desktop_column_map[x]]);
        }
        last_src_y = src_y;
    }

    RGFW_window_blitSurface(desktop_window, desktop_surface);
}

bool platform_update() {

    RGFW_event event;

    input.mouse.dx = 0;
    input.mouse.dy = 0;
    input.mouse.wheel_delta = 0;
    input.mouse.just_pressed = false;
    input.mouse.just_released = false;
    input.mouse.just_pressed_right = false;
    input.mouse.just_released_right = false;
    input.mouse.just_pressed_middle = false;
    input.mouse.just_repeased_middle = false;
    chao_input_reset_keys(input.just_pressed);
    chao_input_reset_keys(input.just_released);

    bool should_quit = false;

    while (RGFW_window_checkEvent(desktop_window, &event)) {
        switch (event.type) {
            case RGFW_quit: {
                should_quit = true;
                break;
            }
            case RGFW_windowResized: {
                int width, height;
                RGFW_window_getSize(desktop_window, &width, &height);
                desktop_notify_resized(width, height);
                break;
            }
            case RGFW_keyPressed: {
                int code = desktop_to_custom_key(event.key.value);
                if (!event.key.repeat && code >= 0 && code < CHAO_MAX_KEYS) {
                    input.pressed[code] = true;
                    input.just_pressed[code] = true;
                }
                break;
            }
            case RGFW_keyReleased: {
                int code = desktop_to_custom_key(event.key.value);
                if (code >= 0 && code < CHAO_MAX_KEYS) {
                    input.pressed[code] = false;
                    input.just_released[code] = true;
                }
                break;
            }
            case RGFW_mousePosChanged: {
                int window_w, window_h;
                RGFW_window_getSize(desktop_window, &window_w, &window_h);
                if (window_w > 0 && window_h > 0) {
                    input.mouse.x = event.mouse.x * desktop_canvas_w / window_w;
                    input.mouse.y = event.mouse.y * desktop_canvas_h / window_h;
                }
                input.mouse.dx += (int)event.mouse.vecX;
                input.mouse.dy += (int)event.mouse.vecY;
                break;
            }
            case RGFW_mouseButtonPressed: {
                if (event.button.value == RGFW_mouseLeft) {
                    input.mouse.pressed = true;
                    input.mouse.just_pressed = true;
                } else if (event.button.value == RGFW_mouseRight) {
                    input.mouse.pressed_right = true;
                    input.mouse.just_pressed_right = true;
                } else if (event.button.value == RGFW_mouseMiddle) {
                    input.mouse.pressed_middle = true;
                    input.mouse.just_pressed_middle = true;
                }
                break;
            }
            case RGFW_mouseButtonReleased: {
                if (event.button.value == RGFW_mouseLeft) {
                    input.mouse.pressed = false;
                    input.mouse.just_released = true;
                } else if (event.button.value == RGFW_mouseRight) {
                    input.mouse.pressed_right = false;
                    input.mouse.just_released_right = true;
                } else if (event.button.value == RGFW_mouseMiddle) {
                    input.mouse.pressed_middle = false;
                    input.mouse.just_repeased_middle = true;
                }
                break;
            }
            case RGFW_mouseScroll: {
                desktop_wheel_remainder += event.scroll.y;
                int steps = (int)desktop_wheel_remainder;
                desktop_wheel_remainder -= steps;
                input.mouse.wheel_delta += steps;
                break;
            }
            default: break;
        }
    }

    return !should_quit;
}

// Hides the cursor and keeps it inside the window; use input.mouse.dx/dy for movement.
void platform_set_mouse_locked(bool locked) {
    if (locked) {
        RGFW_window_holdMouse(desktop_window);
    } else {
        RGFW_window_unholdMouse(desktop_window);
    }
    RGFW_window_showMouse(desktop_window, !locked);
}

bool platform_is_mouse_locked() {
    return RGFW_window_isHoldingMouse(desktop_window);
}

uint32_t platform_get_time() {
    return desktop_time_ms();
}

char* platform_load_file(const char* path) {
    FILE* file = fopen(path, "rb");
    if (!file) return NULL;

    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    fseek(file, 0, SEEK_SET);
    if (file_size < 0) {
        fclose(file);
        return NULL;
    }

    char* buffer = (char*)malloc(file_size + 1);
    if (!buffer) {
        fclose(file);
        return NULL;
    }

    size_t bytes_read = fread(buffer, 1, file_size, file);
    fclose(file);
    if (bytes_read != (size_t)file_size) {
        free(buffer);
        return NULL;
    }
    buffer[file_size] = '\0';

    return buffer;
}

bool desktop_get_pref_path(char* out, size_t size) {
#if defined(_WIN32)
    const char* base = getenv("APPDATA");
    if (!base) return false;
    snprintf(out, size, "%s\\%s\\%s\\", base, COMPANY_NAME, GAME_NAME);
#elif defined(__APPLE__)
    const char* home = getenv("HOME");
    if (!home) return false;
    snprintf(out, size, "%s/Library/Application Support/%s/%s/", home, COMPANY_NAME, GAME_NAME);
#else
    const char* data_home = getenv("XDG_DATA_HOME");
    const char* home = getenv("HOME");
    if (data_home && data_home[0]) {
        snprintf(out, size, "%s/%s/%s/", data_home, COMPANY_NAME, GAME_NAME);
    } else if (home) {
        snprintf(out, size, "%s/.local/share/%s/%s/", home, COMPANY_NAME, GAME_NAME);
    } else {
        return false;
    }
#endif
    for (char* c = out + 1; *c; ++c) {
        if (*c == '/' || *c == '\\') {
            char separator = *c;
            *c = '\0';
            desktop_make_dir(out);
            *c = separator;
        }
    }
    return true;
}

bool platform_save(const char* file_name, const char* data) {
    char full_path[1024];
    if (!desktop_get_pref_path(full_path, sizeof(full_path))) {
        fprintf(stderr, "Failed to get pref path\n");
        return false;
    }
    strncat(full_path, file_name, sizeof(full_path) - strlen(full_path) - 1);

    FILE* file = fopen(full_path, "wb");
    if (!file) {
        return false;
    }

    size_t data_len = strlen(data);
    size_t bytes_written = fwrite(data, 1, data_len, file);
    fclose(file);

    if (bytes_written != data_len) {
        fprintf(stderr, "Failed to write all data to file: %s\n", full_path);
        return false;
    }

    return true;
}

char* platform_load(const char* file_name) {
    char full_path[1024];
    if (!desktop_get_pref_path(full_path, sizeof(full_path))) {
        fprintf(stderr, "Failed to get pref path\n");
        return NULL;
    }
    strncat(full_path, file_name, sizeof(full_path) - strlen(full_path) - 1);

    char* data = platform_load_file(full_path);
    if (!data) {
        fprintf(stderr, "Failed to read file: %s\n", full_path);
    }
    return data;
}

void platform_quit() {
    desktop_free_surface();
    RGFW_window_close(desktop_window);
    desktop_window = NULL;
}


int desktop_to_custom_key(RGFW_key key) {
    switch (key) {
        case RGFW_a: return KEY_A;
        case RGFW_b: return KEY_B;
        case RGFW_c: return KEY_C;
        case RGFW_d: return KEY_D;
        case RGFW_e: return KEY_E;
        case RGFW_f: return KEY_F;
        case RGFW_g: return KEY_G;
        case RGFW_h: return KEY_H;
        case RGFW_i: return KEY_I;
        case RGFW_j: return KEY_J;
        case RGFW_k: return KEY_K;
        case RGFW_l: return KEY_L;
        case RGFW_m: return KEY_M;
        case RGFW_n: return KEY_N;
        case RGFW_o: return KEY_O;
        case RGFW_p: return KEY_P;
        case RGFW_q: return KEY_Q;
        case RGFW_r: return KEY_R;
        case RGFW_s: return KEY_S;
        case RGFW_t: return KEY_T;
        case RGFW_u: return KEY_U;
        case RGFW_v: return KEY_V;
        case RGFW_w: return KEY_W;
        case RGFW_x: return KEY_X;
        case RGFW_y: return KEY_Y;
        case RGFW_z: return KEY_Z;

        case RGFW_0: return KEY_0;
        case RGFW_1: return KEY_1;
        case RGFW_2: return KEY_2;
        case RGFW_3: return KEY_3;
        case RGFW_4: return KEY_4;
        case RGFW_5: return KEY_5;
        case RGFW_6: return KEY_6;
        case RGFW_7: return KEY_7;
        case RGFW_8: return KEY_8;
        case RGFW_9: return KEY_9;

        case RGFW_up: return KEY_UP;
        case RGFW_down: return KEY_DOWN;
        case RGFW_left: return KEY_LEFT;
        case RGFW_right: return KEY_RIGHT;

        case RGFW_shiftL: return KEY_LSHIFT;
        case RGFW_shiftR: return KEY_RSHIFT;

        case RGFW_controlL: return KEY_LCONTROL;
        case RGFW_controlR: return KEY_RCONTROL;

        case RGFW_F1: return KEY_F1;
        case RGFW_F2: return KEY_F2;
        case RGFW_F3: return KEY_F3;
        case RGFW_F4: return KEY_F4;
        case RGFW_F5: return KEY_F5;
        case RGFW_F6: return KEY_F6;
        case RGFW_F7: return KEY_F7;
        case RGFW_F8: return KEY_F8;
        case RGFW_F9: return KEY_F9;
        case RGFW_F10: return KEY_F10;
        case RGFW_F11: return KEY_F11;
        case RGFW_F12: return KEY_F12;

        case RGFW_escape: return KEY_ESC;
        case RGFW_tab: return KEY_TAB;
        case RGFW_backSpace: return KEY_BACKSPACE;
        case RGFW_return: return KEY_ENTER;

        case RGFW_space: return KEY_SPACE;
        case RGFW_minus: return KEY_MINUS;
        case RGFW_equals: return KEY_EQUALS;
        case RGFW_comma: return KEY_COMMA;
        case RGFW_period: return KEY_STOP;
        case RGFW_slash: return KEY_SLASH;
        case RGFW_semicolon: return KEY_COLON;
        case RGFW_apostrophe: return KEY_QUOTE;
        case RGFW_bracket: return KEY_OPENBRACE;
        case RGFW_closeBracket: return KEY_CLOSEBRACE;
        case RGFW_backSlash: return KEY_BACKSLASH;

        case RGFW_kp0: return KEY_0_KEY_PAD;
        case RGFW_kp1: return KEY_1_KEY_PAD;
        case RGFW_kp2: return KEY_2_KEY_PAD;
        case RGFW_kp3: return KEY_3_KEY_PAD;
        case RGFW_kp4: return KEY_4_KEY_PAD;
        case RGFW_kp5: return KEY_5_KEY_PAD;
        case RGFW_kp6: return KEY_6_KEY_PAD;
        case RGFW_kp7: return KEY_7_KEY_PAD;
        case RGFW_kp8: return KEY_8_KEY_PAD;
        case RGFW_kp9: return KEY_9_KEY_PAD;

        default: return -1;
    }
}

#endif //PLATFORM_DESKTOP_H
