#pragma once
// Ajuste de vehículos (C++ puro, probado en /Tests).
// Traduce las 7 mejoras compradas a valores físicos concretos que se aplican a Chaos Vehicles,
// calcula las estadísticas 0-100 que enseña la tienda y el precio/requisito de cada mejora.

#include <array>
#include <cstddef>
#include <cstdint>

namespace CVR
{
	enum class EVehicleSlot : uint8_t
	{
		Engine,        // par motor
		Acceleration,  // aligerado: menos masa
		TopSpeed,      // velocidad punta + aerodinámica
		Brakes,        // par de frenado
		Tires,         // agarre
		Suspension,    // estabilidad (anti-vuelco / balanceo)
		Armor,         // resistencia (y algo más de peso)
		Count
	};
	constexpr int32_t NumVehicleSlots = static_cast<int32_t>(EVehicleSlot::Count);
	constexpr int32_t MaxUpgradeLevel = 3;

	/** Valores de fábrica de un modelo (vienen de DT_Shop, columna Stats). */
	struct FVehicleBaseStats
	{
		double TorqueNm = 500.0;
		double TopSpeedKmh = 200.0;
		double MassKg = 1500.0;
		double BrakeTorque = 1500.0;
		double TireGrip = 1.0;         // multiplicador de fricción de neumático
		double DragCoefficient = 0.3;
		double Durability = 1000.0;    // vida del vehículo
		double Stability = 1.0;        // 1 = normal; furgonetas < 1, deportivos > 1
	};

	struct FVehicleUpgrades
	{
		std::array<int32_t, NumVehicleSlots> Levels{};   // 0..3
		int32_t Get(EVehicleSlot S) const { return S < EVehicleSlot::Count ? Levels[static_cast<std::size_t>(S)] : 0; }
		void Set(EVehicleSlot S, int32_t L);
	};

	/** Resultado final aplicado al vehículo. */
	struct FVehicleTuning
	{
		double TorqueNm = 0, TopSpeedKmh = 0, MassKg = 0, BrakeTorque = 0, TireGrip = 0, DragCoefficient = 0;
		double MaxHealth = 0;
		double AntiRollStrength = 0;       // ganancia del asistente de estabilidad
		double CollisionDamageScale = 1;   // daño recibido por choques (blindaje lo reduce)
	};

	FVehicleTuning ComputeTuning(const FVehicleBaseStats& Base, const FVehicleUpgrades& Upgrades);

	/** Estadísticas 0..100 para las barras de la tienda/garaje. */
	struct FVehicleRatings
	{
		int32_t Speed = 0, Acceleration = 0, Handling = 0, Braking = 0, Durability = 0;
	};
	FVehicleRatings ComputeRatings(const FVehicleTuning& T);

	/** Precio de pasar una ranura al nivel NextLevel (1..3): fracción del precio del coche, con mínimo. */
	int64_t UpgradePrice(int64_t VehiclePrice, EVehicleSlot Slot, int32_t NextLevel);
	/** Nivel de jugador necesario para comprar el nivel NextLevel de cualquier mejora. */
	int32_t UpgradeRequiredPlayerLevel(int32_t NextLevel);
}
