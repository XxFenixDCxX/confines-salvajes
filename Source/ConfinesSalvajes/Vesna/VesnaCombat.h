// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Vesna/VesnaGait.h"

/**
 *  Qué está haciendo Vesna con el arma: convierte los botones en ataques y avanza sus tiempos.
 *  Espada: toque = tajo; segundo toque antes de volver = revés; mantener = estocada.
 *  Ballesta: mantener apuntar; atacar apuntando = disparo, y recarga sola.
 */
struct CONFINESSALVAJES_API FVesnaCombat
{
	/** Botón de atacar mantenido más de esto: estocada (s) */
	static constexpr float HoldTime = 0.25f;

	void PressAttack();
	void ReleaseAttack();
	void SetAimHeld(bool bHeld) { bAimHeld = bHeld; }

	/** La hoja ha chocado en el instante ContactTime del golpe: se frena ahí y rebota */
	void Impact(float ContactTime);

	/**
	 *  Le han dado: deja de apuntar, el golpe de espada se frena donde iba y la recarga se suelta.
	 *  Durante Seconds no hace nada más; si la recarga no había puesto el virote, después la repite
	 */
	void Stun(float Seconds);
	/** El virote ha salido fuera de un disparo normal: la ballesta queda por recargar */
	void Spend() { State.bLoaded = State.bCocked = false; bOwesReload = true; }

	/** Coloca el golpe en un instante concreto: para buscar dónde choca la hoja */
	void Scrub(float Time) { State.Time = Time; }

	/** Avanza. bReady: el arma está en guardia. Devuelve true el fotograma en que sale el virote */
	bool Update(float DeltaSeconds, bool bReady, EVesnaWeapon Weapon);

	/** Está a mitad de un movimiento: no puede desplazarse ni cambiar de arma */
	bool IsBusy() const { return State.Attack != EVesnaAttack::None; }
	bool IsAiming() const { return State.Aim > 0.f; }

	const FVesnaAttackState& GetState() const { return State; }
	void SetAimPitch(float Degrees) { State.AimPitch = Degrees; }

private:

	void Start(EVesnaAttack Attack);

	FVesnaAttackState State;
	float HeldFor = 0.f;
	float StunnedFor = 0.f;
	/** Le queda una recarga que un golpe no le dejó terminar */
	bool bOwesReload = false;
	bool bAimHeld = false;
	/** Botón pulsado y aún sin decidir si es toque o mantenido */
	bool bPending = false;
	bool bQueuedBackhand = false;
	bool bQueuedSlash = false;
	bool bQueuedShot = false;
};
