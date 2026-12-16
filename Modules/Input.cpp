#include "Engine.h"
#include "Input.h"
#include "Window.h"
#include "Scene.h"
#include "Log.h"

#define MAX_KEYS 300

Input::Input() : Module() {
    name = "input";

    keyboard = new KeyState[MAX_KEYS];
    memset(keyboard, KEY_IDLE, sizeof(KeyState) * MAX_KEYS);
    memset(mouseButtons, KEY_IDLE, sizeof(KeyState) * NUM_MOUSE_BUTTONS);
    memset(windowEvents, 0, sizeof(windowEvents));
    mouseMotionX = mouseMotionY = mouseX = mouseY = 0;
}

// Liberamos la memoria que reservamos para el teclado.
Input::~Input() {
    delete[] keyboard;
}

// Iniciamos el sistema de eventos de SDL.
bool Input::Awake() {
    LOG("Init SDL input event system");
    bool ret = true;

    if (SDL_InitSubSystem(SDL_INIT_EVENTS) != true) {
        LOG("SDL_EVENTS could not initialize! SDL_Error: %s\n", SDL_GetError());
        ret = false;
    }

    return ret;
}

// Desactivamos la entrada de texto al arrancar la ventana.
bool Input::Start() {
    SDL_StopTextInput(Engine::GetInstance().GetWindow().Handle());
    return true;
}

// Leemos el teclado y procesamos los eventos antes de actualizar la escena.
bool Input::PreUpdate() {
    static SDL_Event event;

    int numKeys = 0;
    mouseWheel = 0;
    mouseMotionX = 0;
    mouseMotionY = 0;

    SDL_PumpEvents();
    const bool* keys = SDL_GetKeyboardState(&numKeys);

    for (int i = 0; i < MAX_KEYS; ++i) {
        if (i < numKeys && keys[i]) {
            if (keyboard[i] == KEY_IDLE)
                keyboard[i] = KEY_DOWN;
            else
                keyboard[i] = KEY_REPEAT;
        } else {
            if (keyboard[i] == KEY_REPEAT || keyboard[i] == KEY_DOWN)
                keyboard[i] = KEY_UP;
            else
                keyboard[i] = KEY_IDLE;
        }
    }

    for (int i = 0; i < NUM_MOUSE_BUTTONS; ++i) {
        if (mouseButtons[i] == KEY_DOWN) mouseButtons[i] = KEY_REPEAT;

        if (mouseButtons[i] == KEY_UP) mouseButtons[i] = KEY_IDLE;
    }

    while (SDL_PollEvent(&event)) {
        if (eventHandler) eventHandler(event);

        switch (event.type) {
            case SDL_EVENT_KEY_DOWN:
                if (event.key.scancode < MAX_KEYS && !event.key.repeat)
                    keyboard[event.key.scancode] = KEY_DOWN;
                break;
            case SDL_EVENT_KEY_UP:
                if (event.key.scancode < MAX_KEYS && keyboard[event.key.scancode] != KEY_DOWN)
                    keyboard[event.key.scancode] = KEY_UP;
                break;
            case SDL_EVENT_DROP_FILE:
                if (auto& drop = Engine::GetInstance().GetScene().onDrop) drop(event.drop.data);
                break;

            case SDL_EVENT_QUIT:
                windowEvents[WE_QUIT] = true;
                break;

            case SDL_EVENT_WINDOW_HIDDEN:
            case SDL_EVENT_WINDOW_MINIMIZED:
            case SDL_EVENT_WINDOW_FOCUS_LOST:
                windowEvents[WE_HIDE] = true;
                break;

            case SDL_EVENT_WINDOW_SHOWN:
            case SDL_EVENT_WINDOW_FOCUS_GAINED:
            case SDL_EVENT_WINDOW_MAXIMIZED:
            case SDL_EVENT_WINDOW_RESTORED:
                windowEvents[WE_SHOW] = true;
                break;

            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if (event.button.button >= 1 && event.button.button <= NUM_MOUSE_BUTTONS)
                    mouseButtons[event.button.button - 1] = KEY_DOWN;
                break;

            case SDL_EVENT_MOUSE_BUTTON_UP:
                if (event.button.button >= 1 && event.button.button <= NUM_MOUSE_BUTTONS)
                    mouseButtons[event.button.button - 1] = KEY_UP;
                break;

            case SDL_EVENT_MOUSE_MOTION: {
                int scale = Engine::GetInstance().GetWindow().GetScale();
                mouseMotionX += (int)(event.motion.xrel / scale);
                mouseMotionY += (int)(event.motion.yrel / scale);
                mouseX = (int)(event.motion.x / scale);
                mouseY = (int)(event.motion.y / scale);
                break;
            }
            case SDL_EVENT_MOUSE_WHEEL:
                mouseWheel = (int)event.wheel.y;
                break;
        }
    }

    return true;
}

// Cerramos el sistema de eventos antes de destruir la ventana.
bool Input::CleanUp() {
    LOG("Quitting SDL event subsystem");
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    return true;
}

bool Input::GetWindowEvent(EventWindow ev) {
    return windowEvents[ev];
}

void Input::GetMousePosition(int& x, int& y) {
    x = mouseX;
    y = mouseY;
}

void Input::GetMouseMotion(int& x, int& y) {
    x = mouseMotionX;
    y = mouseMotionY;
}
