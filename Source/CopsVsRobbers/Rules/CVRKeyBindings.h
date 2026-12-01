#pragma once
// Tabla de controles reasignables (C++ puro, probado en /Tests).
// Los nombres de tecla son los de FKey en Unreal ("W", "LeftShift", "SpaceBar", "LeftMouseButton"...).
// Reglas:
//  * Dentro de un mismo contexto (a pie / vehículo) una tecla solo hace una cosa.
//    Si se asigna una tecla ya usada, las dos acciones se INTERCAMBIAN (nunca quedan duplicadas).
//  * La misma tecla puede usarse en contextos distintos (E = interactuar a pie y salir del coche).
//  * Teclas reservadas (Escape y P = menú de pausa) no se pueden asignar.

#include <cstdint>
#include <string>
#include <vector>

namespace CVR
{
	enum class EInputContext : uint8_t { OnFoot, Vehicle };

	struct FKeyBinding
	{
		std::string Action;      // identificador único, p. ej. "OnFoot.Jump"
		EInputContext Context = EInputContext::OnFoot;
		std::string Key;
		std::string DefaultKey;
	};

	enum class ERebindError : uint8_t { None, UnknownAction, EmptyKey, ReservedKey };

	struct FRebindResult
	{
		ERebindError Error = ERebindError::None;
		std::string SwappedAction;  // acción que recibió la tecla anterior (si hubo conflicto)
		bool Ok() const { return Error == ERebindError::None; }
	};

	struct FInputPreferences
	{
		float MouseSensitivity = 1.0f;   // 0.1 – 5
		bool bInvertY = false;
	};

	class FKeyBindings
	{
	public:
		/** Controles por defecto (sección 13 del documento de diseño). */
		static FKeyBindings Defaults();

		const std::vector<FKeyBinding>& All() const { return Bindings; }
		const FKeyBinding* Find(const std::string& Action) const;
		std::string KeyFor(const std::string& Action) const;

		FRebindResult Rebind(const std::string& Action, const std::string& NewKey);
		void ResetAction(const std::string& Action);
		void ResetToDefaults();

		/** Solo guarda lo que difiere de los valores por defecto: "Accion=Tecla;Accion=Tecla". */
		std::string Serialize() const;
		/** Aplica una cadena guardada. Ignora acciones desconocidas; si el resultado tuviera
		 *  conflictos (archivo editado a mano), vuelve a los valores por defecto. Devuelve false en ese caso. */
		bool Deserialize(const std::string& Data);

		/** Sin teclas repetidas dentro de un contexto ni teclas vacías/reservadas. */
		bool IsValid() const;

		static bool IsReservedKey(const std::string& Key);
		static FInputPreferences ClampPreferences(FInputPreferences P);

	private:
		FKeyBinding* FindMutable(const std::string& Action);
		std::vector<FKeyBinding> Bindings;
	};
}
