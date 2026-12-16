#pragma once

#include "Module.h"
#include <SDL3/SDL.h>

class Window : public Module
{
public:

	Window();

	// Liberamos la ventana y el contexto en CleanUp.
	virtual ~Window();

	// Iniciamos SDL y creamos la ventana de OpenGL.
	bool Awake();

	// Cerramos la ventana y los subsistemas de SDL.
	bool CleanUp();

	// Cambiamos el título de la ventana.
	void SetTitle(const char* title);

	// Consultamos el ancho y el alto que guardamos al crear la ventana.
	void GetWindowSize(int& width, int& height) const;

	// Obtenemos la escala que usamos para ajustar las coordenadas del ratón.
	int GetScale() const;
	

    SDL_Window* Handle() const { return window; }
    SDL_GLContext Context() const { return context; }

private:
	// Conservamos la ventana en la que dibujamos la escena.
	SDL_Window* window;
	SDL_GLContext context = nullptr;

	std::string title;
	int width = 1280;
	int height = 720;
	int scale = 1;
};
