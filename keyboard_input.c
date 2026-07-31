#include <furi.h>
#include <gui/gui.h>
#include <gui/view.h>
#include <gui/view_dispatcher.h>
#include <gui/elements.h>
#include <furi_hal.h>
#include <furi_hal_usb.h>
#include <furi_hal_usb_hid.h>

#include <stdlib.h>
#include <string.h>

typedef struct {
    const char* label;
    uint16_t code; // Either a HID_KEYBOARD_* usage code or a KEY_MOD_* modifier bit
} KeyDef;

// Keys useful to hold rather than tap: WASD/arrows for games, modifiers for combos
static const KeyDef key_defs[] = {
    {"W", HID_KEYBOARD_W},
    {"A", HID_KEYBOARD_A},
    {"S", HID_KEYBOARD_S},
    {"D", HID_KEYBOARD_D},
    {"F", HID_KEYBOARD_F},
    {"Space", HID_KEYBOARD_SPACEBAR},
    {"Enter", HID_KEYBOARD_RETURN},
    {"Tab", HID_KEYBOARD_TAB},
    {"Esc", HID_KEYBOARD_ESCAPE},
    {"Shift", KEY_MOD_LEFT_SHIFT},
    {"Ctrl", KEY_MOD_LEFT_CTRL},
    {"Alt", KEY_MOD_LEFT_ALT},
    {"Up", HID_KEYBOARD_UP_ARROW},
    {"Down", HID_KEYBOARD_DOWN_ARROW},
    {"Left", HID_KEYBOARD_LEFT_ARROW},
    {"Right", HID_KEYBOARD_RIGHT_ARROW},
};
#define KEY_COUNT (sizeof(key_defs) / sizeof(key_defs[0]))

typedef struct {
    uint8_t selected;
    bool held[KEY_COUNT];
} KeyboardInputModel;

typedef struct {
    ViewDispatcher* view_dispatcher;
    View* view;
    Gui* gui;
    FuriHalUsbInterface* usb_mode_prev;
} KeyboardInputApp;

static void keyboard_input_draw_callback(Canvas* canvas, void* ctx) {
    KeyboardInputModel* model = ctx;
    canvas_clear(canvas);

    // Header: title + live USB HID connection state
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str(canvas, 2, 9, "Keyboard Hold");

    canvas_set_font(canvas, FontSecondary);
    bool connected = furi_hal_hid_is_connected();
    canvas_draw_str_aligned(
        canvas, 121, 9, AlignRight, AlignBottom, connected ? "USB" : "...");

    // Scrollable key list
    const uint8_t row_h = 11;
    const uint8_t visible_rows = 4;
    const uint8_t list_top = 14;

    uint8_t offset = 0;
    if(model->selected >= visible_rows) {
        offset = model->selected - visible_rows + 1;
    }
    if(offset > KEY_COUNT - visible_rows) {
        offset = KEY_COUNT - visible_rows;
    }

    for(uint8_t row = 0; row < visible_rows; row++) {
        uint8_t idx = offset + row;
        if(idx >= KEY_COUNT) break;
        uint8_t y = list_top + row * row_h;
        bool selected = idx == model->selected;

        if(selected) {
            canvas_draw_box(canvas, 0, y, 122, row_h);
            canvas_set_color(canvas, ColorWhite);
        }

        canvas_draw_str(canvas, 4, y + 8, key_defs[idx].label);
        if(model->held[idx]) {
            canvas_draw_str_aligned(canvas, 121, y + 8, AlignRight, AlignBottom, "HELD");
        }

        if(selected) {
            canvas_set_color(canvas, ColorBlack);
        }
    }

    elements_scrollbar(canvas, model->selected, KEY_COUNT);

    // Footer hint
    canvas_draw_str_aligned(canvas, 60, 63, AlignCenter, AlignBottom, "OK:hold  Back:exit");
}

static bool keyboard_input_input_callback(InputEvent* event, void* context) {
    KeyboardInputApp* app = context;
    bool consumed = false;

    with_view_model(
        app->view,
        KeyboardInputModel * model,
        {
            bool repeatable = (event->type == InputTypeShort || event->type == InputTypeRepeat);
            if(repeatable && event->key == InputKeyUp) {
                if(model->selected == 0) {
                    model->selected = KEY_COUNT - 1;
                } else {
                    model->selected--;
                }
                consumed = true;
            } else if(repeatable && event->key == InputKeyDown) {
                model->selected = (model->selected + 1) % KEY_COUNT;
                consumed = true;
            } else if(event->type == InputTypeShort && event->key == InputKeyOk) {
                uint8_t i = model->selected;
                model->held[i] = !model->held[i];
                if(model->held[i]) {
                    furi_hal_hid_kb_press(key_defs[i].code);
                } else {
                    furi_hal_hid_kb_release(key_defs[i].code);
                }
                consumed = true;
            }
        },
        consumed);

    return consumed;
}

static bool keyboard_input_navigation_callback(void* context) {
    KeyboardInputApp* app = context;
    view_dispatcher_stop(app->view_dispatcher);
    return true;
}

static uint32_t keyboard_input_previous_callback(void* context) {
    UNUSED(context);
    return VIEW_NONE;
}

static KeyboardInputApp* keyboard_input_alloc(void) {
    KeyboardInputApp* app = malloc(sizeof(KeyboardInputApp));
    memset(app, 0, sizeof(KeyboardInputApp));

    app->gui = furi_record_open(RECORD_GUI);
    app->view_dispatcher = view_dispatcher_alloc();
    view_dispatcher_attach_to_gui(app->view_dispatcher, app->gui, ViewDispatcherTypeFullscreen);
    view_dispatcher_set_event_callback_context(app->view_dispatcher, app);
    view_dispatcher_set_navigation_event_callback(
        app->view_dispatcher, keyboard_input_navigation_callback);

    app->view = view_alloc();
    view_set_context(app->view, app);
    view_allocate_model(app->view, ViewModelTypeLocking, sizeof(KeyboardInputModel));
    view_set_draw_callback(app->view, keyboard_input_draw_callback);
    view_set_input_callback(app->view, keyboard_input_input_callback);
    view_set_previous_callback(app->view, keyboard_input_previous_callback);

    view_dispatcher_add_view(app->view_dispatcher, 0, app->view);
    view_dispatcher_switch_to_view(app->view_dispatcher, 0);

    // Claim the USB port for HID keyboard, remembering the previous mode so it can be restored
    app->usb_mode_prev = furi_hal_usb_get_config();
    furi_hal_usb_set_config(&usb_hid, NULL);

    return app;
}

static void keyboard_input_free(KeyboardInputApp* app) {
    // Release every key still held so nothing stays stuck pressed on the target computer
    furi_hal_hid_kb_release_all();
    furi_hal_usb_set_config(app->usb_mode_prev, NULL);

    view_dispatcher_remove_view(app->view_dispatcher, 0);
    view_free(app->view);
    view_dispatcher_free(app->view_dispatcher);

    furi_record_close(RECORD_GUI);

    free(app);
}

int32_t keyboard_input_app(void* p) {
    UNUSED(p);

    KeyboardInputApp* app = keyboard_input_alloc();
    view_dispatcher_run(app->view_dispatcher);
    keyboard_input_free(app);

    return 0;
}
