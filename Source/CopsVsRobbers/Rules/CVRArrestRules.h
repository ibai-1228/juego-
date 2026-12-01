#pragma once
// Reparto de recompensas por arresto (C++ puro, probado en /Tests).
//
// Diseño:
//  * El policía que completa el arresto recibe el 100 % del botín que el ladrón lleva
//    encima (dinero robado en la partida y aún sin blanquear). Se MUEVE con
//    FLedger::Confiscate: no se duplica.
//  * Además, el estado paga recompensas NUEVAS (no salen del botín):
//      - Arrestador: BountyPerStar × estrellas.
//      - Asistentes: un fondo = AssistBountyPerStar × estrellas + AssistLootBonus × botín,
//        repartido en proporción a su contribución (daño, táser, persecución, bloqueos).
//  * Así ayudar compensa y el arrestador nunca pierde parte del botín.

#include "CVREconomyLedger.h"
#include <map>
#include <vector>

namespace CVR
{
	struct FArrestConfig
	{
		Money BountyPerStar = 500;
		Money AssistBountyPerStar = 250;
		double AssistLootBonus = 0.10;      // 10 % del botín, creado aparte, para los asistentes
		double MinAssistScore = 10.0;       // contribución mínima para contar como asistencia
		int32_t XPArrestPerStar = 100;
		int32_t XPAssistPerStar = 40;
	};

	struct FAssistScore
	{
		PlayerId Player = NoPlayer;
		double Score = 0.0;
	};

	struct FArrestPayout
	{
		PlayerId Player = NoPlayer;
		bool bArrester = false;
		Money LootTransferred = 0; // solo el arrestador: viene de Confiscate
		Money Bounty = 0;          // dinero nuevo
		int32_t XP = 0;
	};

	/** Calcula el reparto. Los asistentes repetidos se suman; el arrestador se excluye de la lista de asistencias. */
	std::vector<FArrestPayout> ComputeArrestPayouts(Money Loot, int32_t Stars, PlayerId Arrester,
		const std::vector<FAssistScore>& Assists, const FArrestConfig& Config);

	// ---------------------------------------------------------------------------------

	enum class EAssistKind : uint8_t
	{
		Damage,         // puntos = daño causado
		Taser,          // impacto de táser
		PursuitSecond,  // un segundo persiguiendo con visión
		Roadblock       // embestida / bloqueo con vehículo
	};

	struct FAssistConfig
	{
		double TaserScore = 30.0;
		double PursuitScorePerSecond = 1.0;
		double SirenMultiplier = 1.5;   // persecución con sirena activada
		double RoadblockScore = 25.0;
		double WindowSeconds = 180.0;   // las contribuciones más antiguas no cuentan
	};

	/** Registra quién contribuyó a la captura de cada ladrón. Lo usa el servidor. */
	class FAssistTracker
	{
	public:
		explicit FAssistTracker(FAssistConfig InConfig = FAssistConfig()) : Config(InConfig) {}

		void Record(PlayerId Robber, PlayerId Officer, EAssistKind Kind, double Amount, double Now, bool bSiren = false);
		/** Contribuciones válidas (dentro de la ventana) contra un ladrón. */
		std::vector<FAssistScore> Collect(PlayerId Robber, double Now) const;
		/** Tras arrestar/escapar, se reinicia el historial del ladrón. */
		void Clear(PlayerId Robber);
		/** Al desconectarse un jugador. */
		void RemovePlayer(PlayerId Player);

	private:
		struct FEntry { PlayerId Officer; double Score; double Time; };
		FAssistConfig Config;
		std::map<PlayerId, std::vector<FEntry>> Entries;
	};
}
