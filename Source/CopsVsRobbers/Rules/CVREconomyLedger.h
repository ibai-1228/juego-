#pragma once
// Núcleo de la economía. C++ puro (sin dependencias de Unreal) para poder probarlo
// fuera del motor: ver /Tests. El servidor es el único que lo ejecuta.
//
// Garantías:
//  * Ninguna operación deja saldos negativos.
//  * Cada operación lleva una clave de idempotencia: repetirla (RPC duplicado, doble
//    arresto del mismo cuerpo, doble depósito) se rechaza con Duplicate y no mueve dinero.
//  * Confiscar = mover, nunca copiar: el botín sale del ladrón y entra en el policía
//    en la misma operación.
//  * Todo movimiento queda registrado en el historial (auditoría / anti-trampas).

#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace CVR
{
	using Money = int64_t;
	using PlayerId = int32_t;
	constexpr PlayerId NoPlayer = -1;

	enum class ETxType : uint8_t
	{
		StartingFunds,
		HeistLoot,       // atraco → dinero encima del ladrón (se crea)
		Launder,         // encima → banco (la comisión se destruye)
		Confiscate,      // encima del ladrón → banco del policía (se mueve)
		ArrestBounty,    // recompensa del estado al policía que arresta (se crea)
		AssistBounty,    // recompensa por asistencia (se crea)
		Purchase,        // banco → se destruye
		Fine,            // multa (se destruye)
		HospitalFee,
		Forfeit          // botín perdido al morir / desconectar (se destruye)
	};

	enum class ETxResult : uint8_t
	{
		Ok,
		Duplicate,
		UnknownAccount,
		InsufficientFunds,
		InvalidAmount
	};

	struct FAccount
	{
		Money Carried = 0;      // botín sin blanquear: se pierde si te arrestan
		Money Bank = 0;         // dinero del perfil: permanente
		Money MatchStolen = 0;  // estadística: total robado en esta partida
	};

	struct FTransaction
	{
		uint64_t Id = 0;
		ETxType Type = ETxType::StartingFunds;
		PlayerId From = NoPlayer;
		PlayerId To = NoPlayer;
		Money Amount = 0;   // cantidad que llega al destino (o sale del origen si To == NoPlayer)
		Money Burned = 0;   // cantidad destruida (comisiones)
		std::string Key;
	};

	class FLedger
	{
	public:
		void OpenAccount(PlayerId Id, Money InitialBank);
		/** Cierra la cuenta y devuelve su estado final (para guardar). */
		FAccount CloseAccount(PlayerId Id);
		const FAccount* Find(PlayerId Id) const;

		ETxResult GrantLoot(PlayerId Robber, Money Amount, const std::string& Key);
		ETxResult Launder(PlayerId Robber, double FeeFraction, const std::string& Key, Money* OutNet = nullptr);
		/** Mueve TODO el botín encima del ladrón al banco del policía. */
		ETxResult Confiscate(PlayerId Robber, PlayerId Officer, const std::string& Key, Money* OutAmount = nullptr);
		ETxResult Reward(PlayerId Player, Money Amount, ETxType Type, const std::string& Key);
		/** Cobra del banco. Con bAllowPartial cobra lo que haya (multas); sin él, exige saldo (compras). */
		ETxResult Charge(PlayerId Player, Money Amount, ETxType Type, const std::string& Key, bool bAllowPartial = false, Money* OutCharged = nullptr);
		ETxResult ForfeitCarried(PlayerId Player, const std::string& Key, Money* OutAmount = nullptr);

		const std::vector<FTransaction>& GetHistory() const { return History; }
		/** Suma de todo el dinero en cuentas abiertas. */
		Money TotalInCirculation() const;

	private:
		bool BeginTx(const std::string& Key, ETxResult& OutResult) const;
		void Commit(ETxType Type, PlayerId From, PlayerId To, Money Amount, Money Burned, const std::string& Key);

		std::unordered_map<PlayerId, FAccount> Accounts;
		std::unordered_set<std::string> ProcessedKeys;
		std::vector<FTransaction> History;
		uint64_t NextTxId = 1;
	};
}
