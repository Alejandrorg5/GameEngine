#pragma once

#include <string>
#include "pugixml.hpp"

class Module
{
public:
    virtual ~Module() = default;

	Module() : active(false)
	{
	}

	void Init()
	{
		active = true;
	}

	// Inicializamos el módulo después de leer sus parámetros.
	virtual bool Awake()
	{
		return true;
	}

	// Preparamos el módulo antes del primer fotograma.
	virtual bool Start()
	{
		return true;
	}

	// Procesamos las tareas previas a la actualización.
	virtual bool PreUpdate()
	{
		return true;
	}

	// Actualizamos el módulo con el tiempo transcurrido en milisegundos.
	virtual bool Update(float dt)
	{
		return true;
	}

	// Completamos las tareas del módulo al final del fotograma.
	virtual bool PostUpdate()
	{
		return true;
	}

	// Liberamos los recursos del módulo antes de salir.
	virtual bool CleanUp()
	{
		return true;
	}

	// Recibimos la configuración de este módulo desde el XML (L05).
	virtual bool LoadParameters(pugi::xml_node parameters)
	{
		configParameters = parameters;
		return true;
	}


public:

	std::string name;
	bool active;
	// Guardamos el nodo que consultaremos durante la inicialización.
	pugi::xml_node configParameters;

};