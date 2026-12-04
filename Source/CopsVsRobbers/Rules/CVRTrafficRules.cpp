#include "CVRTrafficRules.h"
#include <algorithm>
#include <cmath>

namespace CVR
{
	double LightCycleLength(const FLightTiming& T)
	{
		return 2.0 * (T.Green + T.Yellow + T.AllRed);
	}

	ELightState LightStateFor(double Time, bool bAxisX, const FLightTiming& T, double Offset)
	{
		const double Cycle = LightCycleLength(T);
		if (Cycle <= 0.0) return ELightState::Red;
		double Phase = std::fmod(Time + Offset, Cycle);
		if (Phase < 0.0) Phase += Cycle;
		const double Half = Cycle / 2.0;
		// La primera mitad del ciclo es del eje X; la segunda, del eje Y.
		const bool bMyHalf = bAxisX ? Phase < Half : Phase >= Half;
		if (!bMyHalf) return ELightState::Red;
		const double Local = bAxisX ? Phase : Phase - Half;
		if (Local < T.Green) return ELightState::Green;
		if (Local < T.Green + T.Yellow) return ELightState::Yellow;
		return ELightState::Red;
	}

	int32_t PolicePursuersWanted(int32_t Stars)
	{
		return std::clamp(Stars, 0, 3);
	}
}
