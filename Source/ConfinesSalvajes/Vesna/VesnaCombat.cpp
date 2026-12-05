// Confines Salvajes

#include "Vesna/VesnaCombat.h"

void FVesnaCombat::PressAttack()
{
	bPending = true;
	HeldFor = 0.f;
}

void FVesnaCombat::ReleaseAttack()
{
	if (!bPending)
	{
		return;
	}
	bPending = false;
	// Fue un toque: lo resuelve Update, que sabe qué arma lleva
	if (State.Attack == EVesnaAttack::Slash)
	{
		bQueuedBackhand = true;
	}
	else
	{
		bQueuedSlash = true;
		bQueuedShot = bAimHeld;
	}
}

void FVesnaCombat::Start(EVesnaAttack Attack)
{
	State.Attack = Attack;
	State.Time = 0.f;
	State.Rebound = -1.f;
}

void FVesnaCombat::Impact(float ContactTime)
{
	if (VesnaGait::BladeWindow(State.Attack).Y <= 0.f || State.Rebound >= 0.f)
	{
		return;
	}
	State.Time = ContactTime;
	State.Rebound = 0.f;
	bPending = bQueuedSlash = bQueuedBackhand = false;
}

bool FVesnaCombat::Update(float DeltaSeconds, bool bReady, EVesnaWeapon Weapon)
{
	const bool bCrossbow = Weapon == EVesnaWeapon::Crossbow;
	bool bFire = false;

	if (State.Rebound >= 0.f)
	{
		// El golpe no avanza: no encadena ni guarda toques hasta volver a la guardia
		State.Rebound += DeltaSeconds;
		bPending = bQueuedSlash = bQueuedBackhand = false;
		if (State.Rebound >= VesnaGait::ReboundTime)
		{
			Start(EVesnaAttack::None);
		}
	}
	else if (State.Attack != EVesnaAttack::None)
	{
		State.Time += DeltaSeconds;
		if (State.Attack == EVesnaAttack::Slash && bQueuedBackhand && State.Time >= VesnaGait::SlashChain)
		{
			State.ChainFrom = State.Time;
			bQueuedBackhand = false;
			Start(EVesnaAttack::Backhand);
		}
		else if (State.Time >= VesnaGait::AttackDuration(State.Attack))
		{
			if (State.Attack == EVesnaAttack::Shot)
			{
				Start(EVesnaAttack::Reload);
			}
			else
			{
				if (State.Attack == EVesnaAttack::Reload)
				{
					State.bLoaded = true;
				}
				Start(EVesnaAttack::None);
			}
		}
	}
	if (State.Attack == EVesnaAttack::Reload && State.Time >= VesnaGait::ReloadBoltSet)
	{
		State.bLoaded = true;
	}

	// Apuntar: se mantiene durante el disparo y vuelve al final de la recarga
	const bool bCanAim = bReady && bCrossbow && bAimHeld
		&& (State.Attack != EVesnaAttack::Reload || State.Time >= VesnaGait::ReloadReturn);
	State.Aim = FMath::FInterpConstantTo(State.Aim, bCanAim || State.Attack == EVesnaAttack::Shot ? 1.f : 0.f,
		DeltaSeconds, 1.f / VesnaGait::AimTime);

	if (!bReady)
	{
		bPending = bQueuedSlash = bQueuedShot = bQueuedBackhand = false;
		return bFire;
	}

	if (bPending)
	{
		HeldFor += DeltaSeconds;
	}

	if (bCrossbow)
	{
		bQueuedSlash = bQueuedBackhand = false;
		// Disparar no espera a soltar el botón
		const bool bWants = bPending || bQueuedShot;
		if (bWants && bAimHeld && State.Attack == EVesnaAttack::None)
		{
			bQueuedShot = true;
			bPending = false;
			if (State.Aim >= 1.f && State.bLoaded)
			{
				bQueuedShot = false;
				State.bLoaded = false;
				bFire = true;
				Start(EVesnaAttack::Shot);
			}
		}
		else if (!bAimHeld || State.Attack != EVesnaAttack::None)
		{
			bQueuedShot = false;
		}
	}
	else
	{
		bQueuedShot = false;
		if (State.Attack == EVesnaAttack::None)
		{
			if (bQueuedSlash)
			{
				bQueuedSlash = false;
				Start(EVesnaAttack::Slash);
			}
			else if (bPending && HeldFor >= HoldTime)
			{
				bPending = false;
				Start(EVesnaAttack::Thrust);
			}
		}
		else if (State.Attack != EVesnaAttack::Slash)
		{
			// Un toque durante otro ataque no se guarda
			bQueuedSlash = bQueuedBackhand = false;
		}
	}
	return bFire;
}
