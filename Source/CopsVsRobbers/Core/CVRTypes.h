#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "CVRTypes.generated.h"

UENUM(BlueprintType)
enum class ECVRTeam : uint8
{
	None    UMETA(DisplayName = "Sin equipo"),
	Police  UMETA(DisplayName = "Policía"),
	Robbers UMETA(DisplayName = "Ladrones")
};

UENUM(BlueprintType)
enum class ECVRHeistType : uint8
{
	ConvenienceStore UMETA(DisplayName = "Tienda pequeña"),
	GasStation       UMETA(DisplayName = "Gasolinera"),
	Jewelry          UMETA(DisplayName = "Joyería"),
	Bank             UMETA(DisplayName = "Banco"),
	Museum           UMETA(DisplayName = "Museo"),
	Electronics      UMETA(DisplayName = "Tienda de electrónica")
};

UENUM(BlueprintType)
enum class ECVRHeistState : uint8
{
	Available,
	InProgress,
	Escaping,   // botín recogido, los ladrones huyen
	Cooldown
};

/** Mecánica de cada fase: así cada atraco se juega distinto. */
UENUM(BlueprintType)
enum class ECVRHeistStageType : uint8
{
	/** Mantener pulsado interactuar (amenazar al cajero, abrir caja registradora). */
	HoldInteract,
	/** Minijuego en Blueprint (hackeo de cámaras/caja fuerte); el BP llama a CompleteCurrentStage. */
	Hack,
	/** Taladro autónomo: avanza solo mientras haya un ladrón cerca defendiéndolo; se atasca a veces. */
	Drill,
	/** Recoger botín por ticks mientras se permanece dentro de la zona. */
	LootZone
};

USTRUCT(BlueprintType)
struct FCVRHeistStage
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ECVRHeistStageType Type = ECVRHeistStageType::HoldInteract;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText Objective;

	/** Segundos de interacción / taladro / recogida. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.5"))
	float Duration = 5.f;

	/** Objeto necesario (p.ej. "Drill", "Thermite", "Hacker"). NAME_None = ninguno. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName RequiredTool = NAME_None;

	/** Si al empezar esta fase salta la alarma (independiente del retardo general). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bTriggersAlarm = false;
};

/** Fila de DataTable: diseño de cada establecimiento, editable sin recompilar. */
USTRUCT(BlueprintType)
struct FCVRHeistDefinition : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ECVRHeistType Type = ECVRHeistType::ConvenienceStore;

	/** 1 (fácil) - 5 (muy difícil). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "1", ClampMax = "5"))
	int32 Difficulty = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FCVRHeistStage> Stages;

	/** Dinero total disponible en el establecimiento. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 CashPool = 2000;

	/** Segundos desde el inicio hasta que suena la alarma silenciosa. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float AlarmDelay = 20.f;

	/** Nivel de búsqueda que gana cada ladrón participante. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "1", ClampMax = "5"))
	int32 WantedLevelGained = 1;

	/** Tiempo hasta que el establecimiento vuelve a ser atracable. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float CooldownTime = 300.f;

	/** Policías conectados mínimos para poder empezar (evita atracos sin oposición). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 MinPoliceOnline = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 RequiredLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 XPReward = 100;
};

/** Aviso para los policías (radio / mapa). */
USTRUCT(BlueprintType)
struct FCVRPoliceAlert
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FText Description;
	UPROPERTY(BlueprintReadOnly) FVector Location = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly) int32 Severity = 1;
	UPROPERTY(BlueprintReadOnly) float ServerTime = 0.f;
	UPROPERTY() TWeakObjectPtr<AActor> Source;
};

UENUM(BlueprintType)
enum class ECVRItemCategory : uint8
{
	Weapon, Tool, Vehicle, VehicleSkin, VehicleEngine, VehicleArmor, Outfit, Armor
};

/** Catálogo de tienda (DataTable). La personalización y el equipo se compran con dinero del banco. */
USTRUCT(BlueprintType)
struct FCVRShopItem : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) ECVRItemCategory Category = ECVRItemCategory::Weapon;
	/** None = disponible para ambos equipos. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) ECVRTeam Team = ECVRTeam::None;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Price = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 RequiredLevel = 1;
	/** Pintura (VehicleSkin) o nivel de mejora (VehicleEngine/VehicleArmor: 1-3) / chaleco (Armor: puntos). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor Color = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Value = 0;
	/** Armas: clase de ACVRWeapon. Vehículos: clase de ACVRVehicle. Ropa: malla. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftClassPtr<AActor> ActorClass;
};
