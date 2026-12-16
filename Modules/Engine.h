#pragma once

#include <memory>
#include <list>
class Module;
#include "Timer.h"
#include "PerfTimer.h"
#include "pugixml.hpp"

// Declaramos los módulos sin incluir aquí todas sus cabeceras.
class Window;
class Input;
class Render;
class Scene;

class Engine
{
public:

	// Accedemos a la instancia compartida del motor.
	static Engine& GetInstance();

	// Registramos cada módulo en el orden en que vamos a ejecutarlo.
	void AddModule(std::shared_ptr<Module> module);

	// Cargamos la configuración e inicializamos los módulos.
	bool Awake();

	// Arrancamos los módulos antes del primer fotograma.
	bool Start();

	// Procesamos un fotograma.
	bool Update();

	// Liberamos los recursos antes de salir.
	bool CleanUp();

	int GetFrameLimit() const { return targetFrameRate; }
    void SetFrameLimit(int value) { targetFrameRate = value < 0 ? 0 : value; }

	float GetDt() const {
		return dt;
	}

private:

	// Reservamos la creación del motor para GetInstance().
	Engine();

	// Evitamos que se copie la instancia del motor.
	Engine(const Engine&) = delete;
	Engine& operator=(const Engine&) = delete;

	// Ponemos en marcha el contador del fotograma.
	void PrepareUpdate();

	// Aplicamos el límite de FPS y actualizamos las estadísticas.
	void FinishUpdate();

	// Procesamos la entrada antes de actualizar la escena.
	bool PreUpdate();

	// Actualizamos los módulos con el tiempo del fotograma anterior.
	bool DoUpdate();

	// Terminamos las tareas pendientes del fotograma.
	bool PostUpdate();

	// Leemos la configuración del motor desde el XML.
	bool LoadConfig();

	std::list<std::shared_ptr<Module>> moduleList;

public:

	enum EngineState
	{
		CREATE = 1,
		AWAKE,
		START,
		LOOP,
		CLEAN,
		FAIL,
		EXIT
	};

    Window& GetWindow() const { return *window; }
    Input& GetInput() const { return *input; }
    Render& GetRender() const { return *render; }
    Scene& GetScene() const { return *scene; }

private:
    std::shared_ptr<Window> window;
    std::shared_ptr<Input> input;
    std::shared_ptr<Render> render;
    std::shared_ptr<Scene> scene;

	// Guardamos la duración del último fotograma en milisegundos.
	float dt = 0.0f;
	// Inicializamos este contador a cero. Usamos frameCount para contar los fotogramas.
	int frames;

	// Medimos por separado el tiempo total, cada fotograma y el intervalo de los FPS.
	Timer startupTime;
	PerfTimer frameTime;
	PerfTimer lastSecFrameTime;

	int frameCount = 0;
	int framesPerSecond = 0;
	int lastSecFrameCount = 0;

	float averageFps = 0.0f;
	int secondsSinceStartup = 0;

	// Fijamos el límite de FPS. Con cero lo desactivamos.
	int targetFrameRate = 60;

	std::string gameTitle = "Platformer Game";

	// Conservamos el documento XML mientras los módulos usan sus nodos (L05).
	pugi::xml_document configFile;

};