#include "CVRVehicleTuning.h"
#include <algorithm>
#include <cmath>

namespace CVR
{
	void FVehicleUpgrades::Set(EVehicleSlot S, int32_t L)
	{
		if (S == EVehicleSlot::Count) return;
		Levels[static_cast<std::size_t>(S)] = std::clamp(L, 0, MaxUpgradeLevel);
	}

	static double Lv(const FVehicleUpgrades& U, EVehicleSlot S)
	{
		return double(std::clamp(U.Get(S), 0, MaxUpgradeLevel));
	}

	FVehicleTuning ComputeTuning(const FVehicleBaseStats& B, const FVehicleUpgrades& U)
	{
		const double Engine = Lv(U, EVehicleSlot::Engine);
		const double Accel = Lv(U, EVehicleSlot::Acceleration);
		const double Top = Lv(U, EVehicleSlot::TopSpeed);
		const double Brakes = Lv(U, EVehicleSlot::Brakes);
		const double Tires = Lv(U, EVehicleSlot::Tires);
		const double Susp = Lv(U, EVehicleSlot::Suspension);
		const double Armor = Lv(U, EVehicleSlot::Armor);

		FVehicleTuning T;
		T.TorqueNm = B.TorqueNm * (1.0 + 0.12 * Engine);
		T.TopSpeedKmh = B.TopSpeedKmh * (1.0 + 0.03 * Engine + 0.06 * Top);
		// Aligerar (-5 %/nivel) y blindar (+3 %/nivel): el blindaje tiene un coste en prestaciones.
		T.MassKg = B.MassKg * (1.0 - 0.05 * Accel) * (1.0 + 0.03 * Armor);
		T.BrakeTorque = B.BrakeTorque * (1.0 + 0.15 * Brakes);
		T.TireGrip = B.TireGrip * (1.0 + 0.08 * Tires);
		T.DragCoefficient = B.DragCoefficient * (1.0 - 0.06 * Top);
		T.MaxHealth = B.Durability * (1.0 + 0.30 * Armor);
		T.AntiRollStrength = B.Stability * (1.0 + 0.35 * Susp);
		T.CollisionDamageScale = 1.0 - 0.12 * Armor;
		return T;
	}

	static int32_t Rate(double Value, double Min, double Max)
	{
		const double R = (Value - Min) / (Max - Min);
		return static_cast<int32_t>(std::lround(std::clamp(R, 0.0, 1.0) * 100.0));
	}

	FVehicleRatings ComputeRatings(const FVehicleTuning& T)
	{
		// Rangos que cubren desde una furgoneta de serie hasta un deportivo al máximo.
		FVehicleRatings R;
		R.Speed = Rate(T.TopSpeedKmh, 120.0, 330.0);
		R.Acceleration = Rate(T.MassKg > 0 ? T.TorqueNm / T.MassKg : 0.0, 0.10, 0.75);
		R.Handling = Rate(T.TireGrip * std::sqrt(std::max(T.AntiRollStrength, 0.0)), 0.7, 2.4);
		R.Braking = Rate(T.MassKg > 0 ? T.BrakeTorque / T.MassKg : 0.0, 0.6, 2.2);
		R.Durability = Rate(T.MaxHealth / std::max(T.CollisionDamageScale, 0.1), 300.0, 6000.0);
		return R;
	}

	int64_t UpgradePrice(int64_t VehiclePrice, EVehicleSlot Slot, int32_t NextLevel)
	{
		if (NextLevel < 1 || NextLevel > MaxUpgradeLevel || Slot == EVehicleSlot::Count) return -1;
		static constexpr double LevelFraction[] = { 0.0, 0.10, 0.22, 0.40 };
		const double SlotFactor = (Slot == EVehicleSlot::Engine || Slot == EVehicleSlot::Armor) ? 1.25 : 1.0;
		const double Raw = double(std::max<int64_t>(VehiclePrice, 0)) * LevelFraction[NextLevel] * SlotFactor;
		const int64_t Minimum = 1000LL * NextLevel;           // los coches gratuitos también pagan mejoras
		const int64_t Price = std::max<int64_t>(Minimum, static_cast<int64_t>(std::llround(Raw)));
		return (Price + 49) / 50 * 50;                         // redondeo a 50 €
	}

	int32_t UpgradeRequiredPlayerLevel(int32_t NextLevel)
	{
		switch (NextLevel)
		{
		case 1: return 2;
		case 2: return 5;
		case 3: return 9;
		default: return 1000;
		}
	}
}
