#include "CVRArrestRules.h"
#include <algorithm>
#include <cmath>

namespace CVR
{
	std::vector<FArrestPayout> ComputeArrestPayouts(Money Loot, int32_t Stars, PlayerId Arrester,
		const std::vector<FAssistScore>& Assists, const FArrestConfig& Config)
	{
		std::vector<FArrestPayout> Out;
		if (Arrester == NoPlayer) return Out;
		Loot = std::max<Money>(Loot, 0);
		Stars = std::max(Stars, 1);

		FArrestPayout Main;
		Main.Player = Arrester;
		Main.bArrester = true;
		Main.LootTransferred = Loot;
		Main.Bounty = Config.BountyPerStar * Stars;
		Main.XP = Config.XPArrestPerStar * Stars;
		Out.push_back(Main);

		// Unificar asistencias por jugador, sin el arrestador ni contribuciones pequeñas.
		std::map<PlayerId, double> Merged;
		for (const FAssistScore& A : Assists)
		{
			if (A.Player == Arrester || A.Player == NoPlayer || !(A.Score > 0.0)) continue;
			Merged[A.Player] += A.Score;
		}
		std::vector<FAssistScore> Valid;
		double Total = 0.0;
		for (const auto& P : Merged)
		{
			if (P.second >= Config.MinAssistScore)
			{
				Valid.push_back({ P.first, P.second });
				Total += P.second;
			}
		}
		if (Valid.empty()) return Out;

		const Money Pool = Config.AssistBountyPerStar * Stars + static_cast<Money>(std::floor(double(Loot) * Config.AssistLootBonus));

		// Reparto proporcional por "mayor resto" para que la suma sea exactamente Pool.
		struct FShare { size_t Index; Money Floor; double Remainder; };
		std::vector<FShare> Shares;
		Money Assigned = 0;
		for (size_t i = 0; i < Valid.size(); ++i)
		{
			const double Exact = double(Pool) * Valid[i].Score / Total;
			const Money Floor = static_cast<Money>(std::floor(Exact));
			Shares.push_back({ i, Floor, Exact - double(Floor) });
			Assigned += Floor;
		}
		std::stable_sort(Shares.begin(), Shares.end(), [](const FShare& A, const FShare& B) { return A.Remainder > B.Remainder; });
		for (size_t i = 0; Assigned < Pool && i < Shares.size(); ++i, ++Assigned) Shares[i].Floor += 1;
		std::sort(Shares.begin(), Shares.end(), [](const FShare& A, const FShare& B) { return A.Index < B.Index; });

		for (const FShare& S : Shares)
		{
			FArrestPayout P;
			P.Player = Valid[S.Index].Player;
			P.Bounty = S.Floor;
			P.XP = Config.XPAssistPerStar * Stars;
			Out.push_back(P);
		}
		return Out;
	}

	void FAssistTracker::Record(PlayerId Robber, PlayerId Officer, EAssistKind Kind, double Amount, double Now, bool bSiren)
	{
		if (Robber == NoPlayer || Officer == NoPlayer || Robber == Officer) return;
		double Score = 0.0;
		switch (Kind)
		{
		case EAssistKind::Damage:        Score = Amount; break;
		case EAssistKind::Taser:         Score = Config.TaserScore; break;
		case EAssistKind::PursuitSecond: Score = Config.PursuitScorePerSecond * Amount * (bSiren ? Config.SirenMultiplier : 1.0); break;
		case EAssistKind::Roadblock:     Score = Config.RoadblockScore; break;
		}
		if (Score <= 0.0) return;
		Entries[Robber].push_back({ Officer, Score, Now });
	}

	std::vector<FAssistScore> FAssistTracker::Collect(PlayerId Robber, double Now) const
	{
		std::map<PlayerId, double> Sum;
		auto It = Entries.find(Robber);
		if (It != Entries.end())
		{
			for (const FEntry& E : It->second)
			{
				if (Now - E.Time <= Config.WindowSeconds) Sum[E.Officer] += E.Score;
			}
		}
		std::vector<FAssistScore> Out;
		for (const auto& P : Sum) Out.push_back({ P.first, P.second });
		return Out;
	}

	void FAssistTracker::Clear(PlayerId Robber) { Entries.erase(Robber); }

	void FAssistTracker::RemovePlayer(PlayerId Player)
	{
		Entries.erase(Player);
		for (auto& Pair : Entries)
		{
			auto& V = Pair.second;
			V.erase(std::remove_if(V.begin(), V.end(), [Player](const FEntry& E) { return E.Officer == Player; }), V.end());
		}
	}
}
