#include "CVRProgressionRules.h"
#include <algorithm>
#include <cmath>

namespace CVR
{
	int64_t XPForLevel(int32_t Level)
	{
		Level = std::clamp(Level, 1, MaxLevel);
		// Curva suave: 250 × (L-1)^1.6 → nivel 2: 250, nivel 10: ~8.400, nivel 50: ~127.000
		return static_cast<int64_t>(std::llround(250.0 * std::pow(double(Level - 1), 1.6)));
	}

	int32_t LevelForXP(int64_t XP)
	{
		int32_t Level = 1;
		while (Level < MaxLevel && XP >= XPForLevel(Level + 1)) ++Level;
		return Level;
	}

	int32_t XPFor(EXPEvent Event, int64_t Magnitude)
	{
		Magnitude = std::max<int64_t>(Magnitude, 0);
		switch (Event)
		{
		case EXPEvent::Arrest:         return int32_t(100 * std::max<int64_t>(Magnitude, 1));
		case EXPEvent::ArrestAssist:   return int32_t(40 * std::max<int64_t>(Magnitude, 1));
		case EXPEvent::PursuitMinute:  return 30;
		case EXPEvent::ReviveTeammate: return 60;
		case EXPEvent::HeistStage:     return int32_t(25 * std::max<int64_t>(Magnitude, 1));
		case EXPEvent::HeistCompleted: return int32_t(Magnitude);
		case EXPEvent::EscapedPursuit: return int32_t(80 * Magnitude);
		case EXPEvent::LootLaundered:  return int32_t(std::min<int64_t>(Magnitude / 50, 2000)); // 1 XP cada 50 €, máx. 2000
		case EXPEvent::Purchase:       return 0;
		}
		return 0;
	}

	EPurchaseResult CheckPurchase(const FItemRequirements& Item, const FBuyerContext& Buyer)
	{
		if (Buyer.bAlreadyOwned) return EPurchaseResult::AlreadyOwned;
		if (Item.Team != ETeamReq::Any && Item.Team != Buyer.Team) return EPurchaseResult::WrongTeam;
		if (Buyer.Level < Item.RequiredLevel) return EPurchaseResult::LevelTooLow;
		if (Item.bHasPrerequisite && !Item.bOwnsPrerequisite) return EPurchaseResult::MissingPrerequisite;
		if (Item.Price < 0 || Buyer.Bank < Item.Price) return EPurchaseResult::NotEnoughMoney;
		return EPurchaseResult::Ok;
	}
}
