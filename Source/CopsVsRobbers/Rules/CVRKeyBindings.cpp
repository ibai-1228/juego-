#include "CVRKeyBindings.h"
#include <algorithm>
#include <set>
#include <sstream>

namespace CVR
{
	FKeyBindings FKeyBindings::Defaults()
	{
		using C = EInputContext;
		FKeyBindings B;
		auto Add = [&B](const char* Action, C Ctx, const char* Key) { B.Bindings.push_back({ Action, Ctx, Key, Key }); };

		// A pie
		Add("OnFoot.MoveForward",  C::OnFoot, "W");
		Add("OnFoot.MoveBackward", C::OnFoot, "S");
		Add("OnFoot.MoveLeft",     C::OnFoot, "A");
		Add("OnFoot.MoveRight",    C::OnFoot, "D");
		Add("OnFoot.Jump",         C::OnFoot, "SpaceBar");
		Add("OnFoot.Sprint",       C::OnFoot, "LeftShift");
		Add("OnFoot.Interact",     C::OnFoot, "E");   // atracos, arrestar, reanimar, entrar/salir de vehículos
		Add("OnFoot.Use",          C::OnFoot, "F");   // puertas, tiendas, garajes, pisos francos
		Add("OnFoot.Aim",          C::OnFoot, "RightMouseButton");
		Add("OnFoot.Fire",         C::OnFoot, "LeftMouseButton");
		Add("OnFoot.Reload",       C::OnFoot, "R");
		Add("OnFoot.Camera",       C::OnFoot, "C");
		Add("OnFoot.ToggleWeapon", C::OnFoot, "Q");
		Add("OnFoot.NextWeapon",   C::OnFoot, "MouseScrollUp");
		Add("OnFoot.ChangeSeat",   C::OnFoot, "X");   // como pasajero: pasar al volante si está libre

		// Vehículo
		Add("Vehicle.Throttle",    C::Vehicle, "W");
		Add("Vehicle.Brake",       C::Vehicle, "S");  // frena y, parado, marcha atrás
		Add("Vehicle.SteerLeft",   C::Vehicle, "A");
		Add("Vehicle.SteerRight",  C::Vehicle, "D");
		Add("Vehicle.Handbrake",   C::Vehicle, "SpaceBar"); // derrapes
		Add("Vehicle.Exit",        C::Vehicle, "E");
		Add("Vehicle.Camera",      C::Vehicle, "C");
		Add("Vehicle.Lights",      C::Vehicle, "L");
		Add("Vehicle.Siren",       C::Vehicle, "Q");
		Add("Vehicle.Horn",        C::Vehicle, "H");
		Add("Vehicle.ChangeSeat",  C::Vehicle, "X");
		return B;
	}

	const FKeyBinding* FKeyBindings::Find(const std::string& Action) const
	{
		for (const FKeyBinding& K : Bindings) { if (K.Action == Action) return &K; }
		return nullptr;
	}

	FKeyBinding* FKeyBindings::FindMutable(const std::string& Action)
	{
		for (FKeyBinding& K : Bindings) { if (K.Action == Action) return &K; }
		return nullptr;
	}

	std::string FKeyBindings::KeyFor(const std::string& Action) const
	{
		const FKeyBinding* K = Find(Action);
		return K ? K->Key : std::string();
	}

	bool FKeyBindings::IsReservedKey(const std::string& Key)
	{
		return Key == "Escape" || Key == "P";   // pausa (P sirve en el editor, donde Escape detiene el PIE)
	}

	FRebindResult FKeyBindings::Rebind(const std::string& Action, const std::string& NewKey)
	{
		FRebindResult R;
		FKeyBinding* Target = FindMutable(Action);
		if (!Target) { R.Error = ERebindError::UnknownAction; return R; }
		if (NewKey.empty()) { R.Error = ERebindError::EmptyKey; return R; }
		if (IsReservedKey(NewKey)) { R.Error = ERebindError::ReservedKey; return R; }
		if (Target->Key == NewKey) return R;

		for (FKeyBinding& Other : Bindings)
		{
			if (&Other != Target && Other.Context == Target->Context && Other.Key == NewKey)
			{
				Other.Key = Target->Key;  // intercambio
				R.SwappedAction = Other.Action;
				break;
			}
		}
		Target->Key = NewKey;
		return R;
	}

	void FKeyBindings::ResetAction(const std::string& Action)
	{
		if (const FKeyBinding* K = Find(Action)) Rebind(Action, K->DefaultKey);
	}

	void FKeyBindings::ResetToDefaults()
	{
		for (FKeyBinding& K : Bindings) K.Key = K.DefaultKey;
	}

	std::string FKeyBindings::Serialize() const
	{
		std::string Out;
		for (const FKeyBinding& K : Bindings)
		{
			if (K.Key == K.DefaultKey) continue;
			if (!Out.empty()) Out += ';';
			Out += K.Action + '=' + K.Key;
		}
		return Out;
	}

	bool FKeyBindings::Deserialize(const std::string& Data)
	{
		ResetToDefaults();
		std::stringstream SS(Data);
		std::string Entry;
		while (std::getline(SS, Entry, ';'))
		{
			const size_t Eq = Entry.find('=');
			if (Eq == std::string::npos) continue;
			FKeyBinding* K = FindMutable(Entry.substr(0, Eq));
			const std::string Key = Entry.substr(Eq + 1);
			if (K && !Key.empty() && !IsReservedKey(Key)) K->Key = Key;
		}
		if (!IsValid())
		{
			ResetToDefaults();
			return false;
		}
		return true;
	}

	bool FKeyBindings::IsValid() const
	{
		std::set<std::pair<int, std::string>> Seen;
		for (const FKeyBinding& K : Bindings)
		{
			if (K.Key.empty() || IsReservedKey(K.Key)) return false;
			if (!Seen.insert({ int(K.Context), K.Key }).second) return false;
		}
		return true;
	}

	FInputPreferences FKeyBindings::ClampPreferences(FInputPreferences P)
	{
		P.MouseSensitivity = std::clamp(P.MouseSensitivity, 0.1f, 5.0f);
		return P;
	}
}
