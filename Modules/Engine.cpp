#include <iostream>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <filesystem>

#include "Engine.h"
#include "Window.h"
#include "Input.h"
#include "Render.h"
#include "Scene.h"
#include "Log.h"

// Preparamos los temporizadores y los módulos del motor.
Engine::Engine() {

    LOG("Constructor Engine::Engine");

    // Medimos cuánto tardamos en construir el motor (L2).
    Timer timer = Timer();
    startupTime = Timer();
    frameTime = PerfTimer();
    lastSecFrameTime = PerfTimer();
    frames = 0;

    // Creamos los módulos que comparten el editor y el juego.
    // Gestionamos la jerarquía desde Scene, sin un EntityManager aparte (L4).
    window = std::make_shared<Window>();
    input = std::make_shared<Input>();
    render = std::make_shared<Render>();
    scene = std::make_shared<Scene>();

    // Inicializamos y actualizamos los módulos en el orden en que los registramos.
    // Al cerrar, los liberamos en orden inverso para conservar el contexto de OpenGL.
    AddModule(std::static_pointer_cast<Module>(window));
    AddModule(std::static_pointer_cast<Module>(input));
    AddModule(std::static_pointer_cast<Module>(scene));

    // Registramos el renderizado después de la escena.
    AddModule(std::static_pointer_cast<Module>(render));

    // Anotamos el tiempo de construcción en milisegundos.
    LOG("Timer App Constructor: %f", timer.ReadMSec());
}

// Compartimos una única instancia del motor entre los módulos.
Engine& Engine::GetInstance() {
    static Engine instance;  // La creamos en la primera llamada.
    return instance;
}

void Engine::AddModule(std::shared_ptr<Module> module) {
    module->Init();
    moduleList.push_back(module);
}

// Leemos la configuración antes de inicializar los módulos.
bool Engine::Awake() {

    // Medimos la duración de la fase de inicialización (L2).
    Timer timer = Timer();

    LOG("Engine::Awake");

    // Cargamos el XML antes de consultar sus valores (L05).
    if (!LoadConfig()) return false;
    // Leemos el título de la ventana y el límite de fotogramas por segundo.
    gameTitle = configFile.child("config").child("engine").child("title").child_value();
    targetFrameRate = configFile.child("config")
                          .child("engine")
                          .child("targetFrameRate")
                          .attribute("value")
                          .as_int();

    // Inicializamos los módulos hasta que terminamos o encontramos un error.
    bool result = true;
    for (const auto& module : moduleList) {
        // Pasamos a cada módulo el nodo del XML que corresponde a su nombre.
        module->LoadParameters(configFile.child("config").child(module.get()->name.c_str()));
        result = module->Awake();

        if (!result) {
            break;
        }
    }

    // Registramos cuánto ha durado la inicialización.
    LOG("Timer App Awake(): %f", timer.ReadMSec());

    return result;
}

// Arrancamos los módulos antes de dibujar el primer fotograma.
bool Engine::Start() {

    // Medimos la fase de arranque por separado (L2).
    Timer timer = Timer();

    LOG("Engine::Start");

    // Interrumpimos el arranque si falla algún módulo.
    bool result = true;
    for (const auto& module : moduleList) {
        result = module->Start();
        if (!result) {
            break;
        }
    }

    // Registramos cuánto ha durado el arranque.
    LOG("Engine Start: %.2f ms", timer.ReadMSec());

    return result;
}

// Procesamos un fotograma y comprobamos si debemos salir.
bool Engine::Update() {

    bool ret = true;
    PrepareUpdate();

    if (input->GetWindowEvent(WE_QUIT) == true) ret = false;

    if (ret == true) ret = PreUpdate();

    if (ret == true) ret = DoUpdate();

    if (ret == true) ret = PostUpdate();

    FinishUpdate();
    return ret;
}

// Liberamos los recursos del motor antes de salir.
bool Engine::CleanUp() {

    // Medimos el tiempo de cierre con un reloj que no depende de SDL.
    const auto cleanupStart = std::chrono::steady_clock::now();

    LOG("Engine::CleanUp");

    // Recorremos los módulos en orden inverso y seguimos aunque falle alguno.
    bool result = true;
    for (auto it = moduleList.rbegin(); it != moduleList.rend(); ++it) {
        result = (*it)->CleanUp() && result;
    }

    // Registramos la duración del cierre en milisegundos.
    LOG("Engine cleanup: %.2f ms", std::chrono::duration<double, std::milli>(
                                       std::chrono::steady_clock::now() - cleanupStart)
                                       .count());

    return result;
}

// Empezamos a medir el fotograma actual.
void Engine::PrepareUpdate() {
    frameTime.Start();
}

// Ajustamos la duración del fotograma y actualizamos las estadísticas.
void Engine::FinishUpdate() {
    // Esperamos solo el tiempo que falta para respetar el límite de FPS (L03).
    double currentDt = frameTime.ReadMs();
    float maxFrameDuration = targetFrameRate > 0 ? 1000.0f / targetFrameRate : 0.0f;
    if (targetFrameRate > 0 && currentDt < maxFrameDuration) {
        const auto delay = static_cast<Uint64>((maxFrameDuration - currentDt) * 1000000.0);
        SDL_DelayPrecise(delay);
    }

    // Actualizamos los contadores después de la espera (L2).

    // Contamos los fotogramas desde el arranque.
    frameCount++;

    // Consultamos los segundos que han pasado desde el inicio.
    secondsSinceStartup = startupTime.ReadSec();

    // Incluimos la espera en el tiempo que pasamos a los módulos.
    dt = (float)frameTime.ReadMs();

    // Acumulamos los fotogramas del intervalo actual.
    lastSecFrameCount++;

    // Cada segundo hacemos la media entre el recuento actual y la media anterior.
    if (lastSecFrameTime.ReadMs() > 1000) {
        lastSecFrameTime.Start();
        averageFps = (averageFps + lastSecFrameCount) / 2;
        framesPerSecond = lastSecFrameCount;
        lastSecFrameCount = 0;
    }

    // Mostramos el rendimiento en el título de la ventana.
    std::stringstream ss;
    ss << gameTitle << ": Av.FPS: " << std::fixed << std::setprecision(2) << averageFps
       << " Last sec frames: " << framesPerSecond << " Last dt: " << std::fixed
       << std::setprecision(3) << dt << " Time since startup: " << secondsSinceStartup
       << " Frame Count: " << frameCount;

    std::string titleStr = ss.str();

    window.get()->SetTitle(titleStr.c_str());
}

// Preparamos los módulos antes de actualizar la escena.
bool Engine::PreUpdate() {
    // Detenemos esta fase si un módulo devuelve false.
    bool result = true;
    for (const auto& module : moduleList) {
        result = module->PreUpdate();
        if (!result) {
            break;
        }
    }

    return result;
}

// Actualizamos los módulos con el mismo intervalo de tiempo.
bool Engine::DoUpdate() {
    // Respetamos el orden en el que registramos los módulos.
    bool result = true;
    for (const auto& module : moduleList) {
        result = module->Update(dt);
        if (!result) {
            break;
        }
    }

    return result;
}

// Completamos el fotograma después de actualizar los módulos.
bool Engine::PostUpdate() {
    // Interrumpimos la última fase si un módulo solicita salir.
    bool result = true;
    for (const auto& module : moduleList) {
        result = module->PostUpdate();
        if (!result) {
            break;
        }
    }

    return result;
}

// Cargamos la configuración del motor desde config.xml.
bool Engine::LoadConfig() {
    bool ret = true;

    // Buscamos el archivo a partir de la ubicación del ejecutable (L05).
    // Si no podemos leerlo, registramos el error y mostramos un aviso.
    pugi::xml_parse_result result =
        configFile.load_file(std::filesystem::u8path(Scene::AssetPath("config.xml")).c_str());
    if (result) {
        LOG("config.xml parsed without errors");
    } else {
        LOG("Error loading config.xml: %s", result.description());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "GameEngine - Missing configuration",
            "Cannot read config.xml. Extract the complete ZIP before running GameEngine.exe; "
            "keep config.xml and Assets next to it.",
            nullptr);
        ret = false;
    }

    return ret;
}
