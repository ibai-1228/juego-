#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "CVRTypes.generated.h"

class UTexture2D;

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

/** Posición de cámara seleccionable con la tecla Cámara (C). */
USTRUCT(BlueprintType)
struct FCVRCameraPreset
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ArmLength = 300.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector SocketOffset = FVector(0.f, 60.f, 60.f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float FOV = 90.f;
	/** Si se indica y existe en la malla, la cámara se fija a ese socket (capó, interior). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName AttachSocket = NAME_None;

	static FCVRCameraPreset Make(const FText& InName, float InArm, const FVector& InOffset, float InFOV, FName InSocket = NAME_None)
	{
		FCVRCameraPreset P;
		P.Name = InName; P.ArmLength = InArm; P.SocketOffset = InOffset; P.FOV = InFOV; P.AttachSocket = InSocket;
		return P;
	}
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
	// Vehículos
	Vehicle, VehicleUpgrade, VehiclePaint, VehicleWheels, VehicleCosmetic,
	// Armas
	Weapon, WeaponSkin, WeaponUpgrade,
	// Equipamiento
	Tool, Vest, Uniform, Mask, Accessory, Backpack,
	// Personaje
	Clothing, Appearance
};

/** Pieza mecánica a la que afecta una mejora de vehículo (afecta a la física, ver Fase 8). */
UENUM(BlueprintType)
enum class ECVRVehicleUpgradeSlot : uint8
{
	None, Engine, Acceleration, TopSpeed, Brakes, Tires, Suspension, Armor
};

/**
 * Artículo del catálogo (DataTable DT_Shop). Todo lo que la tienda muestra sale de aquí:
 * precio, descripción, estadísticas, requisitos y la malla para la vista previa 3D.
 */
USTRUCT(BlueprintType)
struct FCVRShopItem : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (MultiLine = true)) FText Description;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) ECVRItemCategory Category = ECVRItemCategory::Weapon;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) ECVRVehicleUpgradeSlot UpgradeSlot = ECVRVehicleUpgradeSlot::None;
	/** None = disponible para ambos equipos. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) ECVRTeam Team = ECVRTeam::None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int64 Price = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 RequiredLevel = 1;
	/** Artículo que hay que poseer antes (p. ej. Motor 2 → Motor 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Prerequisite = NAME_None;
	/** Estadísticas mostradas en la tienda y aplicadas en juego (p. ej. "Damage", "TopSpeedKmh", "ArmorPoints"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, float> Stats;
	/** Pinturas: color. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor Color = FLinearColor::White;
	/** Nivel de la mejora (1-3) o puntos de blindaje del chaleco. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Value = 0;
	/** Armas: ACVRWeapon. Vehículos: ACVRVehicle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftClassPtr<AActor> ActorClass;
	/** Malla (estática o esquelética) para la vista previa 3D de la tienda. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<UObject> PreviewAsset;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<UTexture2D> Icon;
	/** Accesorios de vehículo (alerones, defensas...): socket de la malla donde se coloca PreviewAsset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName AttachSocket = NAME_None;
};

/** Configuración de UN vehículo del jugador (se guarda en el perfil y se replica al coche). */
USTRUCT(BlueprintType)
struct FCVRVehicleConfig
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly) FName VehicleId = NAME_None;
	/** Nivel 0-3 por ranura, en el orden de ECVRVehicleUpgradeSlot sin "None" (Engine..Armor). */
	UPROPERTY(SaveGame, BlueprintReadOnly) TArray<int32> UpgradeLevels;
	UPROPERTY(SaveGame, BlueprintReadOnly) FName Paint = NAME_None;
	UPROPERTY(SaveGame, BlueprintReadOnly) FName Rims = NAME_None;
	UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FName> Cosmetics;

	int32 GetLevel(ECVRVehicleUpgradeSlot Slot) const
	{
		const int32 Index = int32(Slot) - 1;
		return UpgradeLevels.IsValidIndex(Index) ? UpgradeLevels[Index] : 0;
	}
	void SetLevel(ECVRVehicleUpgradeSlot Slot, int32 Level)
	{
		const int32 Index = int32(Slot) - 1;
		if (Index < 0 || Index >= 7) return;
		if (UpgradeLevels.Num() < 7) UpgradeLevels.SetNumZeroed(7);
		UpgradeLevels[Index] = FMath::Clamp(Level, 0, 3);
	}
};

/** Estadísticas 0-100 para las barras de la tienda y el garaje. */
USTRUCT(BlueprintType)
struct FCVRVehicleRatings
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) int32 Speed = 0;
	UPROPERTY(BlueprintReadOnly) int32 Acceleration = 0;
	UPROPERTY(BlueprintReadOnly) int32 Handling = 0;
	UPROPERTY(BlueprintReadOnly) int32 Braking = 0;
	UPROPERTY(BlueprintReadOnly) int32 Durability = 0;
	UPROPERTY(BlueprintReadOnly) float TopSpeedKmh = 0.f;
};
