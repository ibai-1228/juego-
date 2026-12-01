#include "Input/CVRInputSubsystem.h"
#include "Input/CVRInputSaveGame.h"
#include "CopsVsRobbers.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "CVRInput"

namespace
{
	struct FActionDef { const TCHAR* Name; EInputActionValueType Type; };
	// Acciones lógicas a las que se enlaza el código de juego.
	const FActionDef GActionDefs[] = {
		{ TEXT("Move"), EInputActionValueType::Axis2D },     { TEXT("Look"), EInputActionValueType::Axis2D },
		{ TEXT("Jump"), EInputActionValueType::Boolean },    { TEXT("Sprint"), EInputActionValueType::Boolean },
		{ TEXT("Interact"), EInputActionValueType::Boolean },{ TEXT("Use"), EInputActionValueType::Boolean },
		{ TEXT("Aim"), EInputActionValueType::Boolean },     { TEXT("Fire"), EInputActionValueType::Boolean },
		{ TEXT("Reload"), EInputActionValueType::Boolean },  { TEXT("Camera"), EInputActionValueType::Boolean },
		{ TEXT("ToggleWeapon"), EInputActionValueType::Boolean }, { TEXT("NextWeapon"), EInputActionValueType::Boolean },
		{ TEXT("ChangeSeat"), EInputActionValueType::Boolean },
		{ TEXT("Throttle"), EInputActionValueType::Axis1D }, { TEXT("Brake"), EInputActionValueType::Axis1D },
		{ TEXT("Steer"), EInputActionValueType::Axis1D },    { TEXT("Handbrake"), EInputActionValueType::Boolean },
		{ TEXT("Exit"), EInputActionValueType::Boolean },    { TEXT("Lights"), EInputActionValueType::Boolean },
		{ TEXT("Siren"), EInputActionValueType::Boolean },   { TEXT("Horn"), EInputActionValueType::Boolean },
		{ TEXT("Pause"), EInputActionValueType::Boolean },
	};

	FText ActionDisplayName(const FString& Id)
	{
		static const TMap<FString, FText> Names = {
			{ TEXT("OnFoot.MoveForward"), LOCTEXT("MF", "Avanzar") }, { TEXT("OnFoot.MoveBackward"), LOCTEXT("MB", "Retroceder") },
			{ TEXT("OnFoot.MoveLeft"), LOCTEXT("ML", "Izquierda") },  { TEXT("OnFoot.MoveRight"), LOCTEXT("MR", "Derecha") },
			{ TEXT("OnFoot.Jump"), LOCTEXT("J", "Saltar") },          { TEXT("OnFoot.Sprint"), LOCTEXT("Sp", "Correr") },
			{ TEXT("OnFoot.Interact"), LOCTEXT("I", "Interactuar / entrar en vehículo") }, { TEXT("OnFoot.Use"), LOCTEXT("U", "Usar elemento") },
			{ TEXT("OnFoot.Aim"), LOCTEXT("A", "Apuntar") },          { TEXT("OnFoot.Fire"), LOCTEXT("F", "Disparar") },
			{ TEXT("OnFoot.Reload"), LOCTEXT("R", "Recargar") },      { TEXT("OnFoot.Camera"), LOCTEXT("C", "Cambiar cámara") },
			{ TEXT("OnFoot.ToggleWeapon"), LOCTEXT("TW", "Desenfundar / enfundar") }, { TEXT("OnFoot.NextWeapon"), LOCTEXT("NW", "Siguiente arma") },
			{ TEXT("OnFoot.ChangeSeat"), LOCTEXT("CS", "Cambiar de asiento (pasajero)") },
			{ TEXT("Vehicle.Throttle"), LOCTEXT("VT", "Acelerar") },  { TEXT("Vehicle.Brake"), LOCTEXT("VB", "Frenar / marcha atrás") },
			{ TEXT("Vehicle.SteerLeft"), LOCTEXT("VL", "Girar izquierda") }, { TEXT("Vehicle.SteerRight"), LOCTEXT("VR", "Girar derecha") },
			{ TEXT("Vehicle.Handbrake"), LOCTEXT("VH", "Freno de mano") }, { TEXT("Vehicle.Exit"), LOCTEXT("VE", "Salir del vehículo") },
			{ TEXT("Vehicle.Camera"), LOCTEXT("VC", "Cambiar cámara") }, { TEXT("Vehicle.Lights"), LOCTEXT("VLi", "Luces") },
			{ TEXT("Vehicle.Siren"), LOCTEXT("VS", "Sirena (policía)") }, { TEXT("Vehicle.Horn"), LOCTEXT("VHo", "Claxon") },
			{ TEXT("Vehicle.ChangeSeat"), LOCTEXT("VCS", "Cambiar de asiento") },
		};
		const FText* T = Names.Find(Id);
		return T ? *T : FText::FromString(Id);
	}

	FString ToF(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
	std::string ToS(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }
}

void UCVRInputSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Bindings = CVR::FKeyBindings::Defaults();
	Load();
	CreateActions();
	RebuildMappings();
}

void UCVRInputSubsystem::CreateActions()
{
	for (const FActionDef& D : GActionDefs)
	{
		UInputAction* IA = NewObject<UInputAction>(this, FName(FString(TEXT("IA_")) + D.Name));
		IA->ValueType = D.Type;
		Actions.Add(D.Name, IA);
	}
	OnFootContext = NewObject<UInputMappingContext>(this, TEXT("IMC_OnFoot"));
	VehicleContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Vehicle"));
}

UInputAction* UCVRInputSubsystem::GetAction(FName Name) const
{
	const TObjectPtr<UInputAction>* Found = Actions.Find(Name);
	if (!Found) UE_LOG(LogCVR, Error, TEXT("Acción de input desconocida: %s"), *Name.ToString());
	return Found ? Found->Get() : nullptr;
}

void UCVRInputSubsystem::MapSimple(UInputMappingContext* IMC, const char* Binding, FName ActionName)
{
	const FKey Key(FName(*ToF(Bindings.KeyFor(Binding))));
	if (Key.IsValid()) IMC->MapKey(GetAction(ActionName), Key);
	else UE_LOG(LogCVR, Warning, TEXT("Tecla no válida para %hs"), Binding);
}

void UCVRInputSubsystem::MapComposite(UInputMappingContext* IMC, const char* Binding, FName ActionName, bool bNegate, bool bSwizzle)
{
	const FKey Key(FName(*ToF(Bindings.KeyFor(Binding))));
	if (!Key.IsValid()) return;
	FEnhancedActionKeyMapping& M = IMC->MapKey(GetAction(ActionName), Key);
	if (bSwizzle)
	{
		UInputModifierSwizzleAxis* Sw = NewObject<UInputModifierSwizzleAxis>(IMC);
		Sw->Order = EInputAxisSwizzle::YXZ;   // la tecla aporta al eje Y (adelante/atrás)
		M.Modifiers.Add(Sw);
	}
	if (bNegate) M.Modifiers.Add(NewObject<UInputModifierNegate>(IMC));
}

void UCVRInputSubsystem::RebuildMappings()
{
	OnFootContext->UnmapAll();
	VehicleContext->UnmapAll();

	// Ratón: sensibilidad y eje Y (por defecto mover el ratón hacia arriba mira hacia arriba).
	auto MapLook = [this](UInputMappingContext* IMC)
	{
		FEnhancedActionKeyMapping& M = IMC->MapKey(GetAction("Look"), EKeys::Mouse2D);
		UInputModifierScalar* Scale = NewObject<UInputModifierScalar>(IMC);
		Scale->Scalar = FVector(Prefs.MouseSensitivity, Prefs.MouseSensitivity, 1.0);
		M.Modifiers.Add(Scale);
		if (!Prefs.bInvertY)
		{
			UInputModifierNegate* N = NewObject<UInputModifierNegate>(IMC);
			N->bX = false; N->bY = true; N->bZ = false;
			M.Modifiers.Add(N);
		}
	};

	// --- A pie ---
	MapComposite(OnFootContext, "OnFoot.MoveForward", "Move", false, true);
	MapComposite(OnFootContext, "OnFoot.MoveBackward", "Move", true, true);
	MapComposite(OnFootContext, "OnFoot.MoveLeft", "Move", true, false);
	MapComposite(OnFootContext, "OnFoot.MoveRight", "Move", false, false);
	MapLook(OnFootContext);
	MapSimple(OnFootContext, "OnFoot.Jump", "Jump");
	MapSimple(OnFootContext, "OnFoot.Sprint", "Sprint");
	MapSimple(OnFootContext, "OnFoot.Interact", "Interact");
	MapSimple(OnFootContext, "OnFoot.Use", "Use");
	MapSimple(OnFootContext, "OnFoot.Aim", "Aim");
	MapSimple(OnFootContext, "OnFoot.Fire", "Fire");
	MapSimple(OnFootContext, "OnFoot.Reload", "Reload");
	MapSimple(OnFootContext, "OnFoot.Camera", "Camera");
	MapSimple(OnFootContext, "OnFoot.ToggleWeapon", "ToggleWeapon");
	MapSimple(OnFootContext, "OnFoot.NextWeapon", "NextWeapon");
	MapSimple(OnFootContext, "OnFoot.ChangeSeat", "ChangeSeat");

	// --- Vehículo ---
	MapSimple(VehicleContext, "Vehicle.Throttle", "Throttle");
	MapSimple(VehicleContext, "Vehicle.Brake", "Brake");
	MapComposite(VehicleContext, "Vehicle.SteerLeft", "Steer", true, false);
	MapComposite(VehicleContext, "Vehicle.SteerRight", "Steer", false, false);
	MapLook(VehicleContext);
	MapSimple(VehicleContext, "Vehicle.Handbrake", "Handbrake");
	MapSimple(VehicleContext, "Vehicle.Exit", "Exit");
	MapSimple(VehicleContext, "Vehicle.Camera", "Camera");
	MapSimple(VehicleContext, "Vehicle.Lights", "Lights");
	MapSimple(VehicleContext, "Vehicle.Siren", "Siren");
	MapSimple(VehicleContext, "Vehicle.Horn", "Horn");
	MapSimple(VehicleContext, "Vehicle.ChangeSeat", "ChangeSeat");

	// Pausa: Escape (reservada, no reasignable) y P (en el editor Escape detiene el PIE).
	for (UInputMappingContext* IMC : { OnFootContext.Get(), VehicleContext.Get() })
	{
		IMC->MapKey(GetAction("Pause"), EKeys::Escape);
		IMC->MapKey(GetAction("Pause"), EKeys::P);
	}

	if (bHasActiveContext)
	{
		if (auto* EI = GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			EI->RequestRebuildControlMappings();
		}
	}
	OnBindingsChanged.Broadcast();
}

void UCVRInputSubsystem::ActivateContext(ECVRInputContext Context)
{
	auto* EI = GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
	if (!EI) return;
	EI->ClearAllMappings();
	EI->AddMappingContext(Context == ECVRInputContext::Vehicle ? VehicleContext : OnFootContext, 0);
	ActiveContext = Context;
	bHasActiveContext = true;
}

TArray<FCVRBindingRow> UCVRInputSubsystem::GetBindings() const
{
	TArray<FCVRBindingRow> Rows;
	for (const CVR::FKeyBinding& B : Bindings.All())
	{
		FCVRBindingRow& R = Rows.AddDefaulted_GetRef();
		R.Action = FName(*ToF(B.Action));
		R.DisplayName = ActionDisplayName(ToF(B.Action));
		R.Context = B.Context == CVR::EInputContext::Vehicle ? ECVRInputContext::Vehicle : ECVRInputContext::OnFoot;
		R.Key = FKey(FName(*ToF(B.Key)));
		R.bIsDefault = B.Key == B.DefaultKey;
	}
	return Rows;
}

bool UCVRInputSubsystem::RebindAction(FName Action, FKey NewKey, FName& OutSwappedAction)
{
	OutSwappedAction = NAME_None;
	// No se aceptan ejes analógicos (ratón 2D, sticks) como tecla de acción.
	if (!NewKey.IsValid() || NewKey.IsAxis1D() || NewKey.IsAxis2D() || NewKey.IsAxis3D()) return false;

	const CVR::FRebindResult R = Bindings.Rebind(ToS(Action.ToString()), ToS(NewKey.GetFName().ToString()));
	if (!R.Ok()) return false;
	if (!R.SwappedAction.empty()) OutSwappedAction = FName(*ToF(R.SwappedAction));
	RebuildMappings();
	Save();
	return true;
}

void UCVRInputSubsystem::ResetAction(FName Action)
{
	Bindings.ResetAction(ToS(Action.ToString()));
	RebuildMappings();
	Save();
}

void UCVRInputSubsystem::ResetAllBindings()
{
	Bindings.ResetToDefaults();
	RebuildMappings();
	Save();
}

void UCVRInputSubsystem::SetMouseSensitivity(float Value)
{
	Prefs.MouseSensitivity = Value;
	Prefs = CVR::FKeyBindings::ClampPreferences(Prefs);
	RebuildMappings();
	Save();
}

void UCVRInputSubsystem::SetInvertY(bool bInvert)
{
	Prefs.bInvertY = bInvert;
	RebuildMappings();
	Save();
}

FKey UCVRInputSubsystem::GetKeyFor(FName Action) const
{
	return FKey(FName(*ToF(Bindings.KeyFor(ToS(Action.ToString())))));
}

void UCVRInputSubsystem::Save() const
{
	UCVRInputSaveGame* S = Cast<UCVRInputSaveGame>(UGameplayStatics::CreateSaveGameObject(UCVRInputSaveGame::StaticClass()));
	S->Bindings = ToF(Bindings.Serialize());
	S->MouseSensitivity = Prefs.MouseSensitivity;
	S->bInvertY = Prefs.bInvertY;
	UGameplayStatics::AsyncSaveGameToSlot(S, UCVRInputSaveGame::Slot, 0);
}

void UCVRInputSubsystem::Load()
{
	if (const UCVRInputSaveGame* S = Cast<UCVRInputSaveGame>(UGameplayStatics::LoadGameFromSlot(UCVRInputSaveGame::Slot, 0)))
	{
		if (!Bindings.Deserialize(ToS(S->Bindings)))
		{
			UE_LOG(LogCVR, Warning, TEXT("Controles guardados con conflictos: restablecidos a los valores por defecto"));
		}
		Prefs.MouseSensitivity = S->MouseSensitivity;
		Prefs.bInvertY = S->bInvertY;
		Prefs = CVR::FKeyBindings::ClampPreferences(Prefs);
	}
}

#undef LOCTEXT_NAMESPACE
