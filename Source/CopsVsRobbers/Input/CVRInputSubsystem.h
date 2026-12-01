#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "Rules/CVRKeyBindings.h"
#include "CVRInputSubsystem.generated.h"

class UInputAction;
class UInputMappingContext;

UENUM(BlueprintType)
enum class ECVRInputContext : uint8
{
	OnFoot, Vehicle
};

/** Fila para el menú de controles. */
USTRUCT(BlueprintType)
struct FCVRBindingRow
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FName Action;
	UPROPERTY(BlueprintReadOnly) FText DisplayName;
	UPROPERTY(BlueprintReadOnly) ECVRInputContext Context = ECVRInputContext::OnFoot;
	UPROPERTY(BlueprintReadOnly) FKey Key;
	UPROPERTY(BlueprintReadOnly) bool bIsDefault = true;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCVROnBindingsChanged);

/**
 * Controles del jugador local. Crea en tiempo de ejecución las UInputAction y los
 * UInputMappingContext (no hacen falta assets de input en el editor) a partir de
 * CVR::FKeyBindings (probado en /Tests), y los reconstruye al reasignar teclas.
 */
UCLASS()
class COPSVSROBBERS_API UCVRInputSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Acción lógica: "Move", "Look", "Jump", "Throttle", "Steer"... */
	UInputAction* GetAction(FName Name) const;

	/** Activa el contexto (a pie / vehículo) en el Enhanced Input del jugador. */
	void ActivateContext(ECVRInputContext Context);

	// --- API del menú de configuración (todo funcional) ---
	UFUNCTION(BlueprintCallable, Category = "Controles") TArray<FCVRBindingRow> GetBindings() const;
	/** Devuelve false si la tecla no es válida o está reservada. OutSwappedAction = acción que recibió la tecla anterior. */
	UFUNCTION(BlueprintCallable, Category = "Controles") bool RebindAction(FName Action, FKey NewKey, FName& OutSwappedAction);
	UFUNCTION(BlueprintCallable, Category = "Controles") void ResetAction(FName Action);
	UFUNCTION(BlueprintCallable, Category = "Controles") void ResetAllBindings();
	UFUNCTION(BlueprintCallable, Category = "Controles") void SetMouseSensitivity(float Value);
	UFUNCTION(BlueprintCallable, Category = "Controles") void SetInvertY(bool bInvert);
	UFUNCTION(BlueprintPure, Category = "Controles") float GetMouseSensitivity() const { return Prefs.MouseSensitivity; }
	UFUNCTION(BlueprintPure, Category = "Controles") bool GetInvertY() const { return Prefs.bInvertY; }
	/** Tecla asignada a una acción (para mostrar "[E]" en los avisos de interacción). */
	UFUNCTION(BlueprintPure, Category = "Controles") FKey GetKeyFor(FName Action) const;

	UPROPERTY(BlueprintAssignable) FCVROnBindingsChanged OnBindingsChanged;

private:
	void CreateActions();
	void RebuildMappings();
	void MapComposite(UInputMappingContext* IMC, const char* Binding, FName ActionName, bool bNegate, bool bSwizzle);
	void MapSimple(UInputMappingContext* IMC, const char* Binding, FName ActionName);
	void Save() const;
	void Load();

	CVR::FKeyBindings Bindings;
	CVR::FInputPreferences Prefs;

	UPROPERTY() TMap<FName, TObjectPtr<UInputAction>> Actions;
	UPROPERTY() TObjectPtr<UInputMappingContext> OnFootContext;
	UPROPERTY() TObjectPtr<UInputMappingContext> VehicleContext;
	ECVRInputContext ActiveContext = ECVRInputContext::OnFoot;
	bool bHasActiveContext = false;
};
