#include "CVREconomyLedger.h"
#include <cmath>

namespace CVR
{
	void FLedger::OpenAccount(PlayerId Id, Money InitialBank)
	{
		FAccount& A = Accounts[Id];
		A = FAccount{};
		A.Bank = InitialBank > 0 ? InitialBank : 0;
	}

	FAccount FLedger::CloseAccount(PlayerId Id)
	{
		FAccount Out;
		auto It = Accounts.find(Id);
		if (It != Accounts.end())
		{
			Out = It->second;
			Accounts.erase(It);
		}
		return Out;
	}

	const FAccount* FLedger::Find(PlayerId Id) const
	{
		auto It = Accounts.find(Id);
		return It != Accounts.end() ? &It->second : nullptr;
	}

	bool FLedger::BeginTx(const std::string& Key, ETxResult& OutResult) const
	{
		if (!Key.empty() && ProcessedKeys.count(Key))
		{
			OutResult = ETxResult::Duplicate;
			return false;
		}
		return true;
	}

	void FLedger::Commit(ETxType Type, PlayerId From, PlayerId To, Money Amount, Money Burned, const std::string& Key)
	{
		if (!Key.empty()) ProcessedKeys.insert(Key);
		History.push_back(FTransaction{ NextTxId++, Type, From, To, Amount, Burned, Key });
	}

	ETxResult FLedger::GrantLoot(PlayerId Robber, Money Amount, const std::string& Key)
	{
		ETxResult R = ETxResult::Ok;
		if (!BeginTx(Key, R)) return R;
		if (Amount <= 0) return ETxResult::InvalidAmount;
		auto It = Accounts.find(Robber);
		if (It == Accounts.end()) return ETxResult::UnknownAccount;

		It->second.Carried += Amount;
		It->second.MatchStolen += Amount;
		Commit(ETxType::HeistLoot, NoPlayer, Robber, Amount, 0, Key);
		return ETxResult::Ok;
	}

	ETxResult FLedger::Launder(PlayerId Robber, double FeeFraction, const std::string& Key, Money* OutNet)
	{
		ETxResult R = ETxResult::Ok;
		if (!BeginTx(Key, R)) return R;
		auto It = Accounts.find(Robber);
		if (It == Accounts.end()) return ETxResult::UnknownAccount;
		FAccount& A = It->second;
		if (A.Carried <= 0) return ETxResult::InsufficientFunds;

		if (FeeFraction < 0.0) FeeFraction = 0.0;
		if (FeeFraction > 1.0) FeeFraction = 1.0;
		const Money Gross = A.Carried;
		const Money Fee = static_cast<Money>(std::floor(double(Gross) * FeeFraction));
		const Money Net = Gross - Fee;
		A.Carried = 0;
		A.Bank += Net;
		if (OutNet) *OutNet = Net;
		Commit(ETxType::Launder, Robber, Robber, Net, Fee, Key);
		return ETxResult::Ok;
	}

	ETxResult FLedger::Confiscate(PlayerId Robber, PlayerId Officer, const std::string& Key, Money* OutAmount)
	{
		ETxResult R = ETxResult::Ok;
		if (!BeginTx(Key, R)) return R;
		if (Robber == Officer) return ETxResult::InvalidAmount;
		auto RIt = Accounts.find(Robber);
		auto OIt = Accounts.find(Officer);
		if (RIt == Accounts.end() || OIt == Accounts.end()) return ETxResult::UnknownAccount;

		const Money Amount = RIt->second.Carried;
		RIt->second.Carried = 0;
		OIt->second.Bank += Amount;
		if (OutAmount) *OutAmount = Amount;
		// Se registra aunque sea 0 para que la clave quede consumida (el arresto ya ocurrió).
		Commit(ETxType::Confiscate, Robber, Officer, Amount, 0, Key);
		return ETxResult::Ok;
	}

	ETxResult FLedger::Reward(PlayerId Player, Money Amount, ETxType Type, const std::string& Key)
	{
		ETxResult R = ETxResult::Ok;
		if (!BeginTx(Key, R)) return R;
		if (Amount <= 0) return ETxResult::InvalidAmount;
		auto It = Accounts.find(Player);
		if (It == Accounts.end()) return ETxResult::UnknownAccount;
		It->second.Bank += Amount;
		Commit(Type, NoPlayer, Player, Amount, 0, Key);
		return ETxResult::Ok;
	}

	ETxResult FLedger::Charge(PlayerId Player, Money Amount, ETxType Type, const std::string& Key, bool bAllowPartial, Money* OutCharged)
	{
		ETxResult R = ETxResult::Ok;
		if (!BeginTx(Key, R)) return R;
		if (Amount <= 0) return ETxResult::InvalidAmount;
		auto It = Accounts.find(Player);
		if (It == Accounts.end()) return ETxResult::UnknownAccount;
		FAccount& A = It->second;

		Money Charged = Amount;
		if (A.Bank < Amount)
		{
			if (!bAllowPartial) return ETxResult::InsufficientFunds;
			Charged = A.Bank;
		}
		A.Bank -= Charged;
		if (OutCharged) *OutCharged = Charged;
		Commit(Type, Player, NoPlayer, Charged, Charged, Key);
		return ETxResult::Ok;
	}

	ETxResult FLedger::ForfeitCarried(PlayerId Player, const std::string& Key, Money* OutAmount)
	{
		ETxResult R = ETxResult::Ok;
		if (!BeginTx(Key, R)) return R;
		auto It = Accounts.find(Player);
		if (It == Accounts.end()) return ETxResult::UnknownAccount;
		const Money Amount = It->second.Carried;
		It->second.Carried = 0;
		if (OutAmount) *OutAmount = Amount;
		Commit(ETxType::Forfeit, Player, NoPlayer, Amount, Amount, Key);
		return ETxResult::Ok;
	}

	Money FLedger::TotalInCirculation() const
	{
		Money Sum = 0;
		for (const auto& Pair : Accounts) Sum += Pair.second.Carried + Pair.second.Bank;
		return Sum;
	}
}
