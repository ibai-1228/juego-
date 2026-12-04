// Pruebas del núcleo de reglas (economía, arrestos, asistencias, progresión, compras).
// Se compilan sin Unreal:  ./Tests/run_tests.sh
#include "../Source/CopsVsRobbers/Rules/CVREconomyLedger.h"
#include "../Source/CopsVsRobbers/Rules/CVRArrestRules.h"
#include "../Source/CopsVsRobbers/Rules/CVRProgressionRules.h"
#include "../Source/CopsVsRobbers/Rules/CVRKeyBindings.h"
#include "../Source/CopsVsRobbers/Rules/CVRVehicleTuning.h"
#include "../Source/CopsVsRobbers/Rules/CVRTrafficRules.h"
#include <cstdio>
#include <functional>
#include <numeric>
#include <string>
#include <vector>

using namespace CVR;

static int Failures = 0, Checks = 0;
#define CHECK(cond) do { ++Checks; if (!(cond)) { ++Failures; std::printf("  FALLO %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { ++Checks; auto _a = (a); auto _b = (b); if (!(_a == _b)) { ++Failures; std::printf("  FALLO %s:%d  %s == %s  (%lld vs %lld)\n", __FILE__, __LINE__, #a, #b, (long long)_a, (long long)_b); } } while (0)

struct FTest { const char* Name; std::function<void()> Fn; };
static std::vector<FTest>& Registry() { static std::vector<FTest> R; return R; }
struct FReg { FReg(const char* N, std::function<void()> F) { Registry().push_back({ N, F }); } };
#define TEST(name) static void name(); static FReg reg_##name(#name, name); static void name()

constexpr PlayerId Robber = 1, Cop = 2, Cop2 = 3, Cop3 = 4;

// ------------------------------------------------------------------ Ledger

TEST(Ejemplo_15000_arresto_transfiere_todo_sin_duplicar)
{
	FLedger L;
	L.OpenAccount(Robber, 0);
	L.OpenAccount(Cop, 1000);
	CHECK(L.GrantLoot(Robber, 10000, "heist:bank:1") == ETxResult::Ok);
	CHECK(L.GrantLoot(Robber, 5000, "heist:jewel:1") == ETxResult::Ok);
	CHECK_EQ(L.Find(Robber)->Carried, 15000);

	const Money Before = L.TotalInCirculation();
	Money Moved = 0;
	CHECK(L.Confiscate(Robber, Cop, "arrest:1:body7", &Moved) == ETxResult::Ok);
	CHECK_EQ(Moved, 15000);
	CHECK_EQ(L.Find(Cop)->Bank, 16000);
	CHECK_EQ(L.Find(Robber)->Carried, 0);
	CHECK_EQ(L.TotalInCirculation(), Before); // se mueve, no se crea

	// El mismo arresto procesado dos veces (RPC repetido, doble llamada) no paga dos veces.
	CHECK(L.Confiscate(Robber, Cop, "arrest:1:body7") == ETxResult::Duplicate);
	CHECK_EQ(L.Find(Cop)->Bank, 16000);
}

TEST(Confiscar_a_uno_mismo_o_cuentas_inexistentes_falla)
{
	FLedger L;
	L.OpenAccount(Robber, 0);
	L.GrantLoot(Robber, 500, "a");
	CHECK(L.Confiscate(Robber, Robber, "x") == ETxResult::InvalidAmount);
	CHECK(L.Confiscate(Robber, 99, "y") == ETxResult::UnknownAccount);
	CHECK_EQ(L.Find(Robber)->Carried, 500);
}

TEST(Blanqueo_aplica_comision_y_no_se_repite)
{
	FLedger L;
	L.OpenAccount(Robber, 100);
	L.GrantLoot(Robber, 1001, "h1");
	Money Net = 0;
	CHECK(L.Launder(Robber, 0.10, "launder:1", &Net) == ETxResult::Ok);
	CHECK_EQ(Net, 901);                // comisión floor(100.1) = 100
	CHECK_EQ(L.Find(Robber)->Bank, 1001);
	CHECK_EQ(L.Find(Robber)->Carried, 0);
	CHECK(L.Launder(Robber, 0.10, "launder:1") == ETxResult::Duplicate);
	CHECK(L.Launder(Robber, 0.10, "launder:2") == ETxResult::InsufficientFunds);
	// Tras blanquear, el arresto ya no confisca nada (el dinero está a salvo).
	L.OpenAccount(Cop, 0);
	Money Moved = -1;
	L.Confiscate(Robber, Cop, "arrest", &Moved);
	CHECK_EQ(Moved, 0);
	CHECK_EQ(L.Find(Robber)->Bank, 1001);
}

TEST(Compras_exigen_saldo_y_multas_cobran_lo_que_hay)
{
	FLedger L;
	L.OpenAccount(Cop, 300);
	CHECK(L.Charge(Cop, 500, ETxType::Purchase, "buy:1") == ETxResult::InsufficientFunds);
	CHECK_EQ(L.Find(Cop)->Bank, 300);
	Money Charged = 0;
	CHECK(L.Charge(Cop, 500, ETxType::Fine, "fine:1", true, &Charged) == ETxResult::Ok);
	CHECK_EQ(Charged, 300);
	CHECK_EQ(L.Find(Cop)->Bank, 0);
	CHECK(L.Charge(Cop, -5, ETxType::Purchase, "buy:2") == ETxResult::InvalidAmount);
}

TEST(Cantidades_invalidas_y_saldos_nunca_negativos)
{
	FLedger L;
	L.OpenAccount(Robber, -50);
	CHECK_EQ(L.Find(Robber)->Bank, 0);
	CHECK(L.GrantLoot(Robber, 0, "z") == ETxResult::InvalidAmount);
	CHECK(L.GrantLoot(Robber, -10, "z2") == ETxResult::InvalidAmount);
	CHECK(L.Reward(Robber, 0, ETxType::ArrestBounty, "r") == ETxResult::InvalidAmount);
	CHECK(L.GrantLoot(42, 10, "nadie") == ETxResult::UnknownAccount);
}

TEST(Una_clave_rechazada_por_error_no_queda_consumida)
{
	FLedger L;
	L.OpenAccount(Cop, 0);
	CHECK(L.Charge(Cop, 100, ETxType::Purchase, "buy:car") == ETxResult::InsufficientFunds);
	L.Reward(Cop, 100, ETxType::ArrestBounty, "bounty");
	CHECK(L.Charge(Cop, 100, ETxType::Purchase, "buy:car") == ETxResult::Ok);
}

TEST(Desconectar_con_botin_lo_pierde_y_cerrar_devuelve_estado)
{
	FLedger L;
	L.OpenAccount(Robber, 200);
	L.GrantLoot(Robber, 800, "h");
	Money Lost = 0;
	CHECK(L.ForfeitCarried(Robber, "dc:1", &Lost) == ETxResult::Ok);
	CHECK_EQ(Lost, 800);
	FAccount Final = L.CloseAccount(Robber);
	CHECK_EQ(Final.Bank, 200);
	CHECK_EQ(Final.MatchStolen, 800);
	CHECK(L.Find(Robber) == nullptr);
}

TEST(Historial_registra_cada_movimiento)
{
	FLedger L;
	L.OpenAccount(Robber, 0);
	L.OpenAccount(Cop, 0);
	L.GrantLoot(Robber, 100, "a");
	L.Confiscate(Robber, Cop, "b");
	L.Confiscate(Robber, Cop, "b"); // duplicado: no se registra
	CHECK_EQ((int)L.GetHistory().size(), 2);
	CHECK(L.GetHistory()[1].Type == ETxType::Confiscate);
	CHECK_EQ(L.GetHistory()[1].Amount, 100);
}

// ------------------------------------------------------------------ Arresto y asistencias

TEST(Arresto_sin_asistentes_todo_al_arrestador)
{
	FArrestConfig C;
	auto P = ComputeArrestPayouts(15000, 3, Cop, {}, C);
	CHECK_EQ((int)P.size(), 1);
	CHECK(P[0].bArrester);
	CHECK_EQ(P[0].LootTransferred, 15000);
	CHECK_EQ(P[0].Bounty, 1500);
	CHECK_EQ(P[0].XP, 300);
}

TEST(Asistentes_cobran_fondo_aparte_y_el_arrestador_conserva_el_100)
{
	FArrestConfig C; // 250/estrella + 10 % del botín
	std::vector<FAssistScore> A = { { Cop2, 60 }, { Cop3, 30 }, { Cop, 500 } /* el arrestador se ignora */ };
	auto P = ComputeArrestPayouts(15000, 2, Cop, A, C);
	CHECK_EQ((int)P.size(), 3);
	CHECK_EQ(P[0].LootTransferred, 15000);
	const Money Pool = 250 * 2 + 1500;
	CHECK_EQ(P[1].Bounty + P[2].Bounty, Pool);
	CHECK_EQ(P[1].Player, Cop2);
	CHECK_EQ(P[1].Bounty, 1333);  // 2000 × 60/90 = 1333,3
	CHECK_EQ(P[2].Bounty, 667);   // 666,6 → recibe el resto
	CHECK_EQ(P[1].LootTransferred + P[2].LootTransferred, 0);
}

TEST(Contribuciones_pequenas_no_cuentan_y_repetidas_se_suman)
{
	FArrestConfig C;
	std::vector<FAssistScore> A = { { Cop2, 6 }, { Cop2, 6 }, { Cop3, 9.9 } };
	auto P = ComputeArrestPayouts(1000, 1, Cop, A, C);
	CHECK_EQ((int)P.size(), 2);
	CHECK_EQ(P[1].Player, Cop2);
	CHECK_EQ(P[1].Bounty, 250 + 100);
}

TEST(Reparto_suma_exacta_con_muchos_asistentes)
{
	FArrestConfig C;
	for (Money Loot : { 0LL, 1LL, 7LL, 999LL, 123457LL })
	{
		std::vector<FAssistScore> A;
		for (int i = 0; i < 7; ++i) A.push_back({ 10 + i, 10.0 + i * 3.7 });
		auto P = ComputeArrestPayouts(Loot, 4, Cop, A, C);
		Money Sum = 0;
		for (size_t i = 1; i < P.size(); ++i) Sum += P[i].Bounty;
		CHECK_EQ(Sum, 250 * 4 + Loot / 10);
	}
}

TEST(Rastreador_de_asistencias_respeta_ventana_y_sirena)
{
	FAssistTracker T;
	T.Record(Robber, Cop2, EAssistKind::Taser, 0, 0.0);
	T.Record(Robber, Cop3, EAssistKind::PursuitSecond, 10, 100.0, true);  // 10 s × 1.5
	T.Record(Robber, Cop3, EAssistKind::Damage, 20, 150.0);
	auto S = T.Collect(Robber, 200.0);           // la del táser (t=0) caduca a los 180 s
	CHECK_EQ((int)S.size(), 1);
	CHECK_EQ(S[0].Player, Cop3);
	CHECK(S[0].Score > 34.9 && S[0].Score < 35.1);
	T.RemovePlayer(Cop3);
	CHECK(T.Collect(Robber, 200.0).empty());
	T.Record(Robber, Robber, EAssistKind::Taser, 0, 1.0);  // uno mismo: ignorado
	for (const FAssistScore& Sc : T.Collect(Robber, 2.0)) CHECK(Sc.Player != Robber);
	T.Clear(Robber);
	CHECK(T.Collect(Robber, 2.0).empty());
}

TEST(Flujo_completo_arresto_con_libro_y_reglas)
{
	FLedger L;
	FAssistTracker T;
	for (PlayerId P : { Robber, Cop, Cop2 }) L.OpenAccount(P, 0);
	L.GrantLoot(Robber, 15000, "heist");
	T.Record(Robber, Cop2, EAssistKind::Taser, 0, 10.0);

	auto Payouts = ComputeArrestPayouts(L.Find(Robber)->Carried, 3, Cop, T.Collect(Robber, 20.0), FArrestConfig());
	Money Moved = 0;
	CHECK(L.Confiscate(Robber, Payouts[0].Player, "arrest:1", &Moved) == ETxResult::Ok);
	CHECK_EQ(Moved, Payouts[0].LootTransferred);
	for (const auto& P : Payouts)
	{
		if (P.Bounty > 0) L.Reward(P.Player, P.Bounty, P.bArrester ? ETxType::ArrestBounty : ETxType::AssistBounty, "arrest:1:b:" + std::to_string(P.Player));
	}
	CHECK_EQ(L.Find(Cop)->Bank, 15000 + 1500);
	CHECK_EQ(L.Find(Cop2)->Bank, 750 + 1500);
	CHECK_EQ(L.Find(Robber)->Carried, 0);
}

// ------------------------------------------------------------------ Progresión y compras

TEST(Curva_de_niveles_monotona_y_coherente)
{
	CHECK_EQ(XPForLevel(1), 0);
	CHECK_EQ(LevelForXP(0), 1);
	CHECK_EQ(LevelForXP(-100), 1);
	for (int L = 1; L < MaxLevel; ++L)
	{
		CHECK(XPForLevel(L + 1) > XPForLevel(L));
		CHECK_EQ(LevelForXP(XPForLevel(L)), L);
		CHECK_EQ(LevelForXP(XPForLevel(L + 1) - 1), L);
	}
	CHECK_EQ(LevelForXP(INT64_MAX / 2), MaxLevel);
}

TEST(XP_por_actividad)
{
	CHECK_EQ(XPFor(EXPEvent::Arrest, 3), 300);
	CHECK_EQ(XPFor(EXPEvent::EscapedPursuit, 4), 320);
	CHECK_EQ(XPFor(EXPEvent::LootLaundered, 15000), 300);
	CHECK_EQ(XPFor(EXPEvent::LootLaundered, 10000000), 2000);
	CHECK_EQ(XPFor(EXPEvent::HeistStage, -3), 25);
}

TEST(Requisitos_de_compra)
{
	FItemRequirements Item{ 5000, 5, ETeamReq::Police, false, false };
	FBuyerContext B{ 6, ETeamReq::Police, 6000, false };
	CHECK(CheckPurchase(Item, B) == EPurchaseResult::Ok);
	B.Team = ETeamReq::Robbers;  CHECK(CheckPurchase(Item, B) == EPurchaseResult::WrongTeam);
	B.Team = ETeamReq::Police; B.Level = 4; CHECK(CheckPurchase(Item, B) == EPurchaseResult::LevelTooLow);
	B.Level = 5; B.Bank = 4999; CHECK(CheckPurchase(Item, B) == EPurchaseResult::NotEnoughMoney);
	B.Bank = 5000; B.bAlreadyOwned = true; CHECK(CheckPurchase(Item, B) == EPurchaseResult::AlreadyOwned);
	B.bAlreadyOwned = false; Item.bHasPrerequisite = true; CHECK(CheckPurchase(Item, B) == EPurchaseResult::MissingPrerequisite);
	Item.bOwnsPrerequisite = true; CHECK(CheckPurchase(Item, B) == EPurchaseResult::Ok);
}

// ------------------------------------------------------------------ Controles

TEST(Controles_por_defecto_segun_diseno)
{
	FKeyBindings B = FKeyBindings::Defaults();
	CHECK(B.IsValid());
	CHECK(B.KeyFor("OnFoot.MoveForward") == "W");
	CHECK(B.KeyFor("OnFoot.Interact") == "E");
	CHECK(B.KeyFor("OnFoot.Use") == "F");
	CHECK(B.KeyFor("OnFoot.Sprint") == "LeftShift");
	CHECK(B.KeyFor("OnFoot.Jump") == "SpaceBar");
	CHECK(B.KeyFor("OnFoot.Camera") == "C");
	CHECK(B.KeyFor("OnFoot.Reload") == "R");
	CHECK(B.KeyFor("OnFoot.Fire") == "LeftMouseButton");
	CHECK(B.KeyFor("OnFoot.Aim") == "RightMouseButton");
	CHECK(B.KeyFor("Vehicle.Exit") == "E");   // misma tecla, otro contexto: permitido
	CHECK(B.Serialize().empty());
}

TEST(Reasignar_con_conflicto_intercambia)
{
	FKeyBindings B = FKeyBindings::Defaults();
	FRebindResult R = B.Rebind("OnFoot.Jump", "C");
	CHECK(R.Ok());
	CHECK(R.SwappedAction == "OnFoot.Camera");
	CHECK(B.KeyFor("OnFoot.Jump") == "C");
	CHECK(B.KeyFor("OnFoot.Camera") == "SpaceBar");
	CHECK(B.KeyFor("Vehicle.Camera") == "C");  // el otro contexto no cambia
	CHECK(B.IsValid());
}

TEST(Reasignar_rechaza_errores)
{
	FKeyBindings B = FKeyBindings::Defaults();
	CHECK(B.Rebind("OnFoot.Volar", "V").Error == ERebindError::UnknownAction);
	CHECK(B.Rebind("OnFoot.Jump", "").Error == ERebindError::EmptyKey);
	CHECK(B.Rebind("OnFoot.Jump", "Escape").Error == ERebindError::ReservedKey);
	CHECK(B.Rebind("Vehicle.Horn", "P").Error == ERebindError::ReservedKey);
	CHECK(B.KeyFor("OnFoot.Jump") == "SpaceBar");
	CHECK(B.Rebind("OnFoot.Jump", "SpaceBar").Ok());  // misma tecla: sin cambios
}

TEST(Guardar_y_cargar_controles)
{
	FKeyBindings B = FKeyBindings::Defaults();
	B.Rebind("OnFoot.Sprint", "LeftControl");
	B.Rebind("Vehicle.Handbrake", "LeftShift");
	const std::string Saved = B.Serialize();
	FKeyBindings C = FKeyBindings::Defaults();
	CHECK(C.Deserialize(Saved));
	CHECK(C.KeyFor("OnFoot.Sprint") == "LeftControl");
	CHECK(C.KeyFor("Vehicle.Handbrake") == "LeftShift");
	CHECK(C.Serialize() == Saved);
	// Basura y acciones desconocidas se ignoran.
	CHECK(C.Deserialize("sin_igual;Desconocida=K;;OnFoot.Reload=T"));
	CHECK(C.KeyFor("OnFoot.Reload") == "T");
	CHECK(C.KeyFor("OnFoot.Sprint") == "LeftShift");
	// Archivo con conflictos → valores por defecto.
	CHECK(!C.Deserialize("OnFoot.Jump=W"));
	CHECK(C.KeyFor("OnFoot.Jump") == "SpaceBar");
	CHECK(C.IsValid());
}

TEST(Restablecer_controles)
{
	FKeyBindings B = FKeyBindings::Defaults();
	B.Rebind("OnFoot.Jump", "C");
	B.ResetAction("OnFoot.Jump");          // vuelve a SpaceBar e intercambia de nuevo con Camera
	CHECK(B.KeyFor("OnFoot.Jump") == "SpaceBar");
	CHECK(B.KeyFor("OnFoot.Camera") == "C");
	B.Rebind("OnFoot.Reload", "T");
	B.ResetToDefaults();
	CHECK(B.Serialize().empty());
	FInputPreferences P; P.MouseSensitivity = 50.f;
	CHECK(FKeyBindings::ClampPreferences(P).MouseSensitivity == 5.0f);
}

// ------------------------------------------------------------------ Vehículos

TEST(Vehiculo_sin_mejoras_conserva_valores_de_fabrica)
{
	FVehicleBaseStats B;
	B.TorqueNm = 600; B.TopSpeedKmh = 240; B.MassKg = 1400; B.Durability = 900;
	FVehicleTuning T = ComputeTuning(B, FVehicleUpgrades{});
	CHECK(T.TorqueNm == 600 && T.TopSpeedKmh == 240 && T.MassKg == 1400 && T.MaxHealth == 900);
	CHECK(T.CollisionDamageScale == 1.0);
	CHECK(T.AntiRollStrength == B.Stability);
}

TEST(Cada_mejora_cambia_su_parametro)
{
	FVehicleBaseStats B;
	const FVehicleTuning Stock = ComputeTuning(B, {});
	auto With = [&](EVehicleSlot S, int L) { FVehicleUpgrades U; U.Set(S, L); return ComputeTuning(B, U); };
	CHECK(With(EVehicleSlot::Engine, 3).TorqueNm > Stock.TorqueNm);
	CHECK(With(EVehicleSlot::Acceleration, 3).MassKg < Stock.MassKg);
	CHECK(With(EVehicleSlot::TopSpeed, 3).TopSpeedKmh > Stock.TopSpeedKmh);
	CHECK(With(EVehicleSlot::TopSpeed, 3).DragCoefficient < Stock.DragCoefficient);
	CHECK(With(EVehicleSlot::Brakes, 3).BrakeTorque > Stock.BrakeTorque);
	CHECK(With(EVehicleSlot::Tires, 3).TireGrip > Stock.TireGrip);
	CHECK(With(EVehicleSlot::Suspension, 3).AntiRollStrength > Stock.AntiRollStrength);
	const FVehicleTuning Armored = With(EVehicleSlot::Armor, 3);
	CHECK(Armored.MaxHealth > Stock.MaxHealth);
	CHECK(Armored.CollisionDamageScale < Stock.CollisionDamageScale);
	CHECK(Armored.MassKg > Stock.MassKg);   // el blindaje pesa
}

TEST(Niveles_fuera_de_rango_se_limitan)
{
	FVehicleUpgrades U;
	U.Set(EVehicleSlot::Engine, 99);
	U.Set(EVehicleSlot::Brakes, -4);
	U.Set(EVehicleSlot::Count, 2);    // ignorado
	CHECK_EQ(U.Get(EVehicleSlot::Engine), 3);
	CHECK_EQ(U.Get(EVehicleSlot::Brakes), 0);
	FVehicleUpgrades Raw; Raw.Levels[0] = 50;     // aunque el dato llegue corrupto
	CHECK(ComputeTuning(FVehicleBaseStats{}, Raw).TorqueNm == ComputeTuning(FVehicleBaseStats{}, [] { FVehicleUpgrades X; X.Set(EVehicleSlot::Engine, 3); return X; }()).TorqueNm);
}

TEST(Valoraciones_suben_con_las_mejoras_y_estan_en_0_100)
{
	FVehicleBaseStats Van; Van.TorqueNm = 380; Van.TopSpeedKmh = 150; Van.MassKg = 2400; Van.Stability = 0.8;
	FVehicleUpgrades Max;
	for (int i = 0; i < NumVehicleSlots; ++i) Max.Set(static_cast<EVehicleSlot>(i), 3);
	const FVehicleRatings A = ComputeRatings(ComputeTuning(Van, {}));
	const FVehicleRatings Bm = ComputeRatings(ComputeTuning(Van, Max));
	CHECK(Bm.Speed > A.Speed);
	CHECK(Bm.Acceleration > A.Acceleration);
	CHECK(Bm.Handling > A.Handling);
	CHECK(Bm.Braking > A.Braking);
	CHECK(Bm.Durability > A.Durability);
	for (int V : { A.Speed, A.Acceleration, A.Handling, A.Braking, A.Durability, Bm.Speed, Bm.Acceleration, Bm.Handling, Bm.Braking, Bm.Durability })
		CHECK(V >= 0 && V <= 100);
}

TEST(Precio_y_requisito_de_mejoras)
{
	CHECK_EQ(UpgradePrice(50000, EVehicleSlot::Brakes, 1), 5000);
	CHECK_EQ(UpgradePrice(50000, EVehicleSlot::Engine, 1), 6250);   // motor y blindaje x1,25
	CHECK(UpgradePrice(50000, EVehicleSlot::Tires, 2) > UpgradePrice(50000, EVehicleSlot::Tires, 1));
	CHECK(UpgradePrice(50000, EVehicleSlot::Tires, 3) > UpgradePrice(50000, EVehicleSlot::Tires, 2));
	CHECK_EQ(UpgradePrice(0, EVehicleSlot::Tires, 1), 1000);         // coche gratuito: mínimo
	CHECK_EQ(UpgradePrice(12345, EVehicleSlot::Tires, 3) % 50, 0);
	CHECK_EQ(UpgradePrice(50000, EVehicleSlot::Tires, 0), -1);
	CHECK_EQ(UpgradePrice(50000, EVehicleSlot::Tires, 4), -1);
	CHECK(UpgradeRequiredPlayerLevel(1) < UpgradeRequiredPlayerLevel(2));
	CHECK(UpgradeRequiredPlayerLevel(2) < UpgradeRequiredPlayerLevel(3));
}

// ------------------------------------------------------------------ Semáforos e IA policial

TEST(Semaforo_nunca_verde_en_los_dos_ejes)
{
	FLightTiming T;
	for (double t = 0.0; t < LightCycleLength(T) * 3; t += 0.25)
	{
		const bool bX = LightStateFor(t, true, T) != ELightState::Red;
		const bool bY = LightStateFor(t, false, T) != ELightState::Red;
		CHECK(!(bX && bY));
	}
}

TEST(Semaforo_ciclo_completo)
{
	FLightTiming T;  // 12 verde, 3 ámbar, 1,5 todo rojo → ciclo 33 s
	CHECK(LightCycleLength(T) == 33.0);
	CHECK(LightStateFor(0.0, true, T) == ELightState::Green);
	CHECK(LightStateFor(13.0, true, T) == ELightState::Yellow);
	CHECK(LightStateFor(15.5, true, T) == ELightState::Red);
	CHECK(LightStateFor(15.5, false, T) == ELightState::Red);   // todo rojo
	CHECK(LightStateFor(17.0, false, T) == ELightState::Green);
	CHECK(LightStateFor(17.0, true, T) == ELightState::Red);
	CHECK(LightStateFor(33.0, true, T) == ELightState::Green);  // vuelve a empezar
	CHECK(LightStateFor(-1.0, true, T) == LightStateFor(32.0, true, T));
	CHECK(LightStateFor(5.0, true, T, 10.0) == LightStateFor(15.0, true, T));
}

TEST(Patrullas_por_estrellas)
{
	CHECK_EQ(PolicePursuersWanted(0), 0);
	CHECK_EQ(PolicePursuersWanted(1), 1);
	CHECK_EQ(PolicePursuersWanted(3), 3);
	CHECK_EQ(PolicePursuersWanted(5), 3);
	CHECK_EQ(PolicePursuersWanted(-2), 0);
}

int main()
{
	for (const FTest& T : Registry())
	{
		const int Before = Failures;
		T.Fn();
		std::printf("%s %s\n", Failures == Before ? "[OK]   " : "[FALLO]", T.Name);
	}
	std::printf("\n%d pruebas, %d comprobaciones, %d fallos\n", (int)Registry().size(), Checks, Failures);
	return Failures == 0 ? 0 : 1;
}
