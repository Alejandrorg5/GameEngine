// Medimos el tiempo transcurrido a partir del reloj de SDL.

#include "Timer.h"
#include <SDL3\SDL_timer.h>

// Guardamos el instante inicial para consultar la duración en segundos o milisegundos (L2).
Timer::Timer()
{
	Start();
}

void Timer::Start()
{
	startTime = SDL_GetTicks();
}

int Timer::ReadSec() const
{
	return (SDL_GetTicks() - startTime) / 1000;
}

float Timer::ReadMSec() const
{
	return (float)(SDL_GetTicks() - startTime);
}