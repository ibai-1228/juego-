#pragma once
// Experiencia, niveles y requisitos de compra (C++ puro, probado en /Tests).

#include <cstdint>
#include "CVREconomyLedger.h"

namespace CVR
{
	constexpr int32_t MaxLevel = 100;

	/** XP total necesaria para alcanzar Level (nivel 1 = 0). */
	int64_t XPForLevel(int32_t Level);
	int32_t LevelForXP(int64_t XP);

	enum class EXPEvent : uint8_t
	{
		// Policía
		Arrest,             // magnitud = estrellas (lo calcula ComputeArrestPayouts)
		ArrestAssist,
		PursuitMinute,      // un minuto persiguiendo a un sospechoso con estrellas
		ReviveTeammate,     // ayudar a otros policías
		// Ladrones
		HeistStage,         // completar un objetivo; magnitud = dificultad
		HeistCompleted,     // magnitud = XP base definida en la DataTable
		EscapedPursuit,     // perder a la policía; magnitud = estrellas que tenía
		LootLaundered,      // magnitud = dinero blanqueado
		// Ambos
		Purchase
	};

	int32_t XPFor(EXPEvent Event, int64_t Magnitude);

	enum class ETeamReq : uint8_t { Any, Police, Robbers };

	enum class EPurchaseResult : uint8_t
	{
		Ok,
		AlreadyOwned,
		WrongTeam,
		LevelTooLow,
		MissingPrerequisite,
		NotEnoughMoney
	};

	struct FItemRequirements
	{
		Money Price = 0;
		int32_t RequiredLevel = 1;
		ETeamReq Team = ETeamReq::Any;
		bool bHasPrerequisite = false;   // p. ej. "Motor 2" requiere "Motor 1"
		bool bOwnsPrerequisite = false;
	};

	struct FBuyerContext
	{
		int32_t Level = 1;
		ETeamReq Team = ETeamReq::Any;   // equipo actual (Police/Robbers)
		Money Bank = 0;
		bool bAlreadyOwned = false;
	};

	EPurchaseResult CheckPurchase(const FItemRequirements& Item, const FBuyerContext& Buyer);
}
