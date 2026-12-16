#pragma once

#include "Module.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_rect.h>

#define NUM_MOUSE_BUTTONS 5

enum EventWindow
{
	WE_QUIT = 0,
	WE_HIDE = 1,
	WE_SHOW = 2,
	WE_COUNT
};

enum KeyState
{
	KEY_IDLE = 0,
	KEY_DOWN,
	KEY_REPEAT,
	KEY_UP
};

class Input : public Module
{

public:

	Input();

    using EventHandler = void (*)(const SDL_Event&);
    void SetEventHandler(EventHandler handler) { eventHandler = handler; }

	// Liberamos los estados del teclado al destruir el módulo.
	virtual ~Input();

	// Inicializamos los eventos de SDL.
	bool Awake();

	// Preparamos la entrada de la ventana antes del primer fotograma.
	bool Start();

	// Actualizamos el estado de los dispositivos al inicio de cada fotograma.
	bool PreUpdate();

	// Cerramos el sistema de eventos.
	bool CleanUp();

	// Consultamos el estado del teclado y los botones del ratón.
	KeyState GetKey(int id) const
	{
		return keyboard[id];
	}

	KeyState GetMouseButtonDown(int id) const
	{
		return mouseButtons[id - 1];
	}

	int GetMouseWheel() const { return mouseWheel; }

	// Comprobamos si hemos recibido el evento de ventana indicado.
	bool GetWindowEvent(EventWindow ev);

	// Consultamos la posición del ratón y cuánto se ha desplazado.
	void GetMousePosition(int& x, int& y);
	void GetMouseMotion(int& x, int& y);

private:
    EventHandler eventHandler = nullptr;
	bool windowEvents[WE_COUNT];
	KeyState* keyboard;
	KeyState mouseButtons[NUM_MOUSE_BUTTONS];
	int	mouseMotionX;
	int mouseMotionY;
	int mouseX;
	int mouseY;
	int mouseWheel = 0;
};
