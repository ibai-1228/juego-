#pragma once
// Reglas de tráfico e IA policial (C++ puro, probado en /Tests).

#include <cstdint>

namespace CVR
{
	enum class ELightState : uint8_t { Green, Yellow, Red };

	struct FLightTiming
	{
		double Green = 12.0;
		double Yellow = 3.0;
		double AllRed = 1.5;   // los dos sentidos en rojo para vaciar el cruce
	};

	/** Estado del semáforo para el eje X (calles este-oeste) o Y (norte-sur) en el instante Time.
	 *  Ciclo: X verde → X ámbar → todo rojo → Y verde → Y ámbar → todo rojo. Offset desfasa cada cruce. */
	ELightState LightStateFor(double Time, bool bAxisX, const FLightTiming& T, double Offset = 0.0);
	double LightCycleLength(const FLightTiming& T);

	/** Patrullas IA que deberían perseguir a un sospechoso según sus estrellas (máx. 3). */
	int32_t PolicePursuersWanted(int32_t Stars);
}
