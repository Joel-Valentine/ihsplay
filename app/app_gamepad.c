#include "ui/app_ui.h"

#include "lvgl/keypad.h"
#include "app.h"
#include "backend/input_manager.h"
#include "backend/stream_manager.h"

void app_sdl_input_event(app_t *app, const SDL_Event *event) {
    if (stream_manager_is_overlay_opened(app->stream_manager)) {
        switch (event->type) {
            case SDL_CONTROLLERAXISMOTION:
            case SDL_CONTROLLERBUTTONDOWN:
            case SDL_CONTROLLERBUTTONUP:
#if SDL_VERSION_ATLEAST(2, 0, 14)
            case SDL_CONTROLLERTOUCHPADDOWN:
            case SDL_CONTROLLERTOUCHPADMOTION:
            case SDL_CONTROLLERTOUCHPADUP:
#endif
            case SDL_CONTROLLERDEVICEREMOVED: {
                // Dispatch synchronously: the SDL event belongs to the caller.
                app_ui_event_data_t data = {.data1 = (void *) event};
                if (app_ui_dispatch_event(app->ui, APP_UI_CONTROLLER_INPUT, &data) &&
                    event->type != SDL_CONTROLLERDEVICEREMOVED) {
                    return;
                }
                break;
            }
        }
    }
    switch (event->type) {
        case SDL_CONTROLLERDEVICEADDED: {
            input_manager_sdl_gamepad_added(app->input_manager, event->cdevice.which);
            app_post_event(app, APP_UI_GAMEPAD_DEVICE_CHANGED, NULL, NULL);
            break;
        }
        case SDL_CONTROLLERDEVICEREMOVED: {
            input_manager_sdl_gamepad_removed(app->input_manager, event->cdevice.which);
            app_post_event(app, APP_UI_GAMEPAD_DEVICE_CHANGED, NULL, NULL);
            break;
        }
        case SDL_KEYUP:
        case SDL_KEYDOWN: {
            app_indev_keypad_sdl_key_event(app->ui->indev.keypad, &event->key);
            break;
        }
        case SDL_CONTROLLERBUTTONUP:
        case SDL_CONTROLLERBUTTONDOWN: {
            app_indev_keypad_sdl_cbutton_event(app->ui->indev.keypad, &event->cbutton);
            break;
        }
    }
}