#include <iostream>
#include "Engine.h"
#include "RunEngine.h"
#include "Log.h"

int RunEngine() {

	LOG("Engine starting ...");

	// Empezamos en la fase de creación del motor.
	Engine::EngineState state = Engine::EngineState::CREATE;
	int result = EXIT_FAILURE;

	while (state != Engine::EngineState::EXIT)
	{
		switch (state)
		{
		// Pasamos de la creación del motor a la inicialización de sus módulos.
		case Engine::EngineState::CREATE:
			LOG("CREATION PHASE ===============================");
			state = Engine::EngineState::AWAKE;

			break;

		// Inicializamos los módulos y comprobamos si podemos continuar.
		case Engine::EngineState::AWAKE:
			LOG("AWAKE PHASE ===============================");
			if (Engine::GetInstance().Awake() == true)
				state = Engine::EngineState::START;
			else
			{
				LOG("ERROR: Awake failed");
				state = Engine::EngineState::FAIL;
			}

			break;

		// Arrancamos los módulos antes del primer fotograma.
		case Engine::EngineState::START:
			LOG("START PHASE ===============================");
			if (Engine::GetInstance().Start() == true)
			{
				state = Engine::EngineState::LOOP;
				LOG("UPDATE PHASE ===============================");
			}
			else
			{
				state = Engine::EngineState::FAIL;
				LOG("ERROR: Start failed");
			}
			break;

		// Actualizamos el motor hasta que recibimos la orden de salir.
		case Engine::EngineState::LOOP:
			if (Engine::GetInstance().Update() == false)
				state = Engine::EngineState::CLEAN;
			break;

		// Liberamos los recursos y comprobamos que el cierre haya terminado bien.
		case Engine::EngineState::CLEAN:
			LOG("CLEANUP PHASE ===============================");
			if (Engine::GetInstance().CleanUp() == true)
			{
				result = EXIT_SUCCESS;
				state = Engine::EngineState::EXIT;
			}
			else
				state = Engine::EngineState::FAIL;

			break;

		// Registramos el fallo y devolvemos un código de error.
		case Engine::EngineState::FAIL:
			LOG("Exiting with errors");
			result = EXIT_FAILURE;
			state = Engine::EngineState::EXIT;
			break;
		}
	}

	LOG("Closing Engine ===============================");

	return result;
}