#pragma once

class Timer
{
public:

	// Iniciamos la cuenta al crear el temporizador.
	Timer();

	void Start();
	int ReadSec() const;
	float ReadMSec() const;

private:
	int startTime;
};