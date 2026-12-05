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
	State.Cut = -1.f;
}

void FVesnaCombat::Stun(float Seconds)
{
	StunnedFor = Seconds;
	bPending = bQueuedSlash = bQueuedBackhand = bQueuedShot = false;
	if (VesnaGait::BladeWindow(State.Attack).Y > 0.f)
	{
		Impact(State.Time);
	}
	else if (State.Attack == EVesnaAttack::Reload && State.Cut < 0.f)
	{
		State.Cut = 0.f;
	}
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
	StunnedFor = FMath::Max(StunnedFor - DeltaSeconds, 0.f);
	if (StunnedFor > 0.f)
	{
		bPending = bQueuedSlash = bQueuedBackhand = bQueuedShot = false;
	}

	if (State.Cut >= 0.f)
	{
		State.Cut += DeltaSeconds;
		if (State.Cut >= VesnaGait::ReloadCutTime)
		{
			bOwesReload = !State.bLoaded;
			// Si ya había llegado a la nuez, la cuerda ahí se queda
			State.bCocked |= bOwesReload && State.Time >= VesnaGait::ReloadDrawn;
			Start(EVesnaAttack::None);
		}
	}
	else if (State.Rebound >= 0.f)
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
				bOwesReload = StunnedFor > 0.f;
				Start(bOwesReload ? EVesnaAttack::None : EVesnaAttack::Reload);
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
	if (State.Attack == EVesnaAttack::Reload && State.Cut < 0.f && State.Time >= VesnaGait::ReloadBoltSet)
	{
		State.bLoaded = true;
	}
	if (State.bLoaded)
	{
		State.bCocked = false;
	}
	if (bOwesReload && bReady && bCrossbow && StunnedFor <= 0.f && State.Attack == EVesnaAttack::None)
	{
		bOwesReload = false;
		Start(EVesnaAttack::Reload);
		State.Time = State.bCocked ? VesnaGait::ReloadCockedFrom : 0.f;
	}

	// Apuntar: se mantiene durante el disparo y vuelve al final de la recarga
	const bool bCanAim = bReady && bCrossbow && bAimHeld && StunnedFor <= 0.f && !bOwesReload
		&& (State.Attack != EVesnaAttack::Reload || State.Time >= VesnaGait::ReloadReturn);
	State.Aim = FMath::FInterpConstantTo(State.Aim, bCanAim || (State.Attack == EVesnaAttack::Shot && StunnedFor <= 0.f) ? 1.f : 0.f,
		DeltaSeconds, 1.f / VesnaGait::AimTime);

	if (!bReady || StunnedFor > 0.f)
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
