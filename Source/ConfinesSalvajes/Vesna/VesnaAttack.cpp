// Confines Salvajes
// Posturas de ataque y disparo. Todo se hace apoyada en la muleta y el pie, sin desplazarse

#include "Vesna/VesnaGait.h"

namespace VesnaGait
{
	FQuat HandOnBar(const FVector& Thumb, const FVector& Fingers, bool bRight)
	{
		const FVector Bar = Thumb.GetSafeNormal();
		const FVector Knuckles = (Fingers - Bar * FVector::DotProduct(Fingers, Bar)).GetSafeNormal();
		const float Side = bRight ? 1.f : -1.f;
		return FRotationMatrix::MakeFromZX(Bar * Side, -Knuckles * Side).ToQuat();
	}

	float AttackDuration(EVesnaAttack Attack)
	{
		switch (Attack)
		{
		case EVesnaAttack::Slash: return 0.7f;
		case EVesnaAttack::Backhand: return 0.6f;
		case EVesnaAttack::Thrust: return 0.9f;
		case EVesnaAttack::Shot: return 0.3f;
		case EVesnaAttack::Reload: return 1.6f;
		default: return 0.f;
		}
	}

	FVector2f BladeWindow(EVesnaAttack Attack)
	{
		switch (Attack)
		{
		case EVesnaAttack::Slash: return FVector2f(0.24f, 0.5f);
		case EVesnaAttack::Backhand: return FVector2f(0.1f, 0.4f);
		case EVesnaAttack::Thrust: return FVector2f(0.33f, 0.55f);
		default: return FVector2f::ZeroVector;
		}
	}

	namespace
	{
		float Ease(float From, float To, float X)
		{
			return FMath::SmoothStep(From, To, X);
		}

		/** Postura de paso de un ataque */
		struct FStrike
		{
			float Time;
			/** 0 = en guardia, 1 = en la postura */
			float Weight;
			/** Brazo derecho, en la pose de referencia del tronco */
			FVector Grip;
			FQuat Rotation;
			FVector Pole;
			/** Cuerpo, sumado a la guardia: giro y vuelco del tronco (grados) y cadera (cm) */
			float Yaw, Pitch;
			FVector Pelvis;
		};

		FStrike Key(float Time, float Weight, const FVector& Grip, const FVector& Thumb, const FVector& Fingers,
			const FVector& Pole, float Yaw, float Pitch, const FVector& Pelvis = FVector::ZeroVector)
		{
			return { Time, Weight, Grip, HandOnBar(Thumb, Fingers, true), Pole.GetSafeNormal(), Yaw, Pitch, Pelvis };
		}

		/** Postura en el instante Time: curvas que pasan por las claves y arrancan y frenan en los extremos */
		FStrike Sample(TConstArrayView<FStrike> Keys, float Time)
		{
			int32 From = 0;
			while (From < Keys.Num() - 2 && Time > Keys[From + 1].Time)
			{
				++From;
			}
			const FStrike& A = Keys[From];
			const FStrike& B = Keys[From + 1];
			const float Span = B.Time - A.Time;
			const float T = FMath::Clamp((Time - A.Time) / Span, 0.f, 1.f);

			// Al entrar y salir de la guardia solo cambia el peso
			const auto Tangent = [&Keys](int32 Index)
			{
				if (Index <= 0 || Index >= Keys.Num() - 1 || Keys[Index - 1].Weight != Keys[Index + 1].Weight)
				{
					return FVector::ZeroVector;
				}
				return (Keys[Index + 1].Grip - Keys[Index - 1].Grip) / (Keys[Index + 1].Time - Keys[Index - 1].Time);
			};
			const float Smoothed = Ease(0.f, 1.f, T);
			FStrike Out = A;
			Out.Grip = FMath::CubicInterp(A.Grip, Tangent(From) * Span, B.Grip, Tangent(From + 1) * Span, T);
			Out.Weight = FMath::Lerp(A.Weight, B.Weight, Smoothed);
			Out.Rotation = FQuat::Slerp(A.Rotation, B.Rotation, Smoothed);
			Out.Pole = FMath::Lerp(A.Pole, B.Pole, Smoothed).GetSafeNormal();
			Out.Yaw = FMath::Lerp(A.Yaw, B.Yaw, Smoothed);
			Out.Pitch = FMath::Lerp(A.Pitch, B.Pitch, Smoothed);
			Out.Pelvis = FMath::Lerp(A.Pelvis, B.Pelvis, Smoothed);
			return Out;
		}

		/** Tajo diagonal. Yaw positivo: el hombro derecho atrás (tronco vuelto a su derecha) */
		FStrike Slash(float Time)
		{
			const FStrike Raise = Key(0.24f, 1.f, FVector(-31.f, 10.f, 163.f), FVector(-0.25f, -0.5f, 0.83f), FVector(0.32f, 0.77f, 0.56f),
				FVector(-1.f, -0.15f, -0.45f), 22.f, -7.f, FVector(-1.f, -2.f, 1.f));
			const FStrike Keys[] = {
				{ 0.f, 0.f, Raise.Grip, Raise.Rotation, Raise.Pole, 0.f, 0.f, FVector::ZeroVector },
				Raise,
				Key(0.35f, 1.f, FVector(-22.f, 41.f, 143.f), FVector(-0.15f, 0.62f, 0.77f), FVector(0.57f, 0.69f, -0.44f),
					FVector(-0.8f, -0.5f, -0.4f), -4.f, 5.f, FVector(1.f, 3.f, 0.f)),
				Key(0.43f, 1.f, FVector(-3.f, 34.f, 114.f), FVector(0.44f, 0.89f, -0.13f), FVector(0.38f, -0.31f, -0.87f),
					FVector(-1.f, 0.2f, -0.2f), -24.f, 12.f, FVector(2.f, 4.f, -2.f)),
				Key(0.52f, 1.f, FVector(-1.f, 29.f, 110.f), FVector(0.7f, 0.65f, -0.3f), FVector(0.15f, -0.52f, -0.77f),
					FVector(-1.f, 0.2f, -0.2f), -29.f, 12.f, FVector(2.f, 4.f, -2.f)),
				{ 0.7f, 0.f, FVector(-1.f, 29.f, 110.f), Raise.Rotation, FVector(-0.45f, -1.f, -0.6f).GetSafeNormal(), 0.f, 0.f, FVector::ZeroVector } };
			return Sample(Keys, Time);
		}

		/** Revés: desde donde dejó el tajo, corte horizontal hacia la derecha */
		FStrike Backhand(float Time, float ChainFrom)
		{
			FStrike Start = Slash(ChainFrom);
			Start.Time = 0.f;
			const FStrike Keys[] = {
				Start,
				Key(0.14f, 1.f, FVector(1.f, 27.f, 113.f), FVector(0.85f, 0.05f, 0.52f), FVector(0.22f, 0.87f, -0.44f),
					FVector(-0.6f, -0.4f, -0.7f), -30.f, 9.f, FVector(2.f, 2.f, -2.f)),
				Key(0.25f, 1.f, FVector(-18.f, 44.f, 126.f), FVector(0.3f, 0.85f, 0.4f), FVector(-0.12f, 0.46f, -0.88f),
					FVector(-0.8f, -0.4f, -0.4f), -4.f, 6.f, FVector(1.f, 3.f, -1.f)),
				Key(0.35f, 1.f, FVector(-39.f, 28.f, 130.f), FVector(-0.85f, 0.45f, 0.27f), FVector(0.16f, 0.72f, -0.68f),
					FVector(-0.5f, -0.8f, -0.35f), 24.f, 2.f, FVector(-1.f, 1.f, 0.f)),
				Key(0.42f, 1.f, FVector(-41.f, 21.f, 130.f), FVector(-0.98f, 0.13f, 0.2f), FVector(0.1f, 0.8f, -0.55f),
					FVector(-0.5f, -0.8f, -0.35f), 27.f, 2.f, FVector(-1.f, 0.f, 0.f)),
				{ 0.6f, 0.f, FVector(-41.f, 21.f, 130.f), HandOnBar(FVector(0.12f, 0.55f, 0.82f), FVector(0.75f, 0.45f, -0.35f), true),
					FVector(-0.45f, -1.f, -0.6f).GetSafeNormal(), 0.f, 0.f, FVector::ZeroVector } };
			return Sample(Keys, Time);
		}

		/**
		 *  Estocada: recoge el codo, carga en la muleta y lanza la punta con todo el cuerpo.
		 *  El brazo va en el espacio de la malla (no en el del tronco): la punta sale recta al frente aunque el cuerpo gire
		 */
		FStrike Thrust(float Time)
		{
			const FStrike Load = Key(0.28f, 1.f, FVector(-29.f, 5.f, 110.f), FVector(0.f, 0.96f, 0.27f), FVector(0.1f, 0.27f, -0.96f),
				FVector(-0.8f, -1.f, 0.f), 22.f, -3.f, FVector(3.f, -4.f, -2.f));
			const FStrike Lunge = Key(0.46f, 1.f, FVector(-8.f, 80.f, 122.f), FVector(0.f, 0.95f, 0.31f), FVector(0.3f, 0.3f, -0.9f),
				FVector(-1.f, -0.1f, -0.6f), -16.f, 13.f, FVector(2.f, 10.f, -4.f));
			FStrike Hold = Lunge;
			Hold.Time = 0.62f;
			FStrike Wait = Load;
			Wait.Time = 0.33f;
			const FStrike Keys[] = {
				{ 0.f, 0.f, Load.Grip, Load.Rotation, Load.Pole, 0.f, 0.f, FVector::ZeroVector },
				Load, Wait, Lunge, Hold,
				{ 0.9f, 0.f, Lunge.Grip, Lunge.Rotation, Lunge.Pole, 0.f, 0.f, FVector::ZeroVector } };
			return Sample(Keys, Time);
		}

		/** La ballesta a la altura del ojo, algo de lado y con el brazo casi extendido */
		void ApplyAim(const FVesnaAttackState& State, FVesnaTargets& Out)
		{
			const float A = Ease(0.f, 1.f, State.Aim);
			if (A <= 0.f)
			{
				return;
			}
			// Retroceso corto de muñeca y hombro
			float Kick = 0.f;
			if (State.Attack == EVesnaAttack::Shot)
			{
				Kick = State.Time < 0.05f ? State.Time / 0.05f : 1.f - Ease(0.05f, 0.3f, State.Time);
			}
			const FQuat Elevation(FVector::XAxisVector, FMath::DegreesToRadians(State.AimPitch));
			const FVector Shoulder(-9.f, 11.f, 135.f);
			// Sube y baja con la cadera al avanzar
			const FVector Bob(0.f, 0.f, Out.PelvisOffset.Z + 7.f);
			const FVector Grip = Shoulder + Elevation.RotateVector(FVector(-7.f, 57.f - 6.f * Kick, 143.f + 2.5f * Kick) - Shoulder) + Bob;
			const FQuat Recoil(FVector::XAxisVector, FMath::DegreesToRadians(16.f * Kick));

			Out.Aim = A;
			Out.WeaponGrip = FMath::Lerp(Out.WeaponGrip, Grip, A);
			Out.WeaponDir = FMath::Lerp(Out.WeaponDir.GetSafeNormal(), (Elevation * Recoil).RotateVector(FVector(0.07f, 0.f, 1.f).GetSafeNormal()), A);
			Out.WeaponFingers = FMath::Lerp(Out.WeaponFingers.GetSafeNormal(), (Elevation * Recoil).RotateVector(FVector::YAxisVector), A);
			Out.WeaponPole = FMath::Lerp(Out.WeaponPole.GetSafeNormal(), FVector(-0.7f, -0.35f, -0.65f).GetSafeNormal(), A);
			Out.PelvisYaw = FMath::Lerp(Out.PelvisYaw, -14.f, A);
			Out.SpineYaw = FMath::Lerp(Out.SpineYaw, -21.f + 4.f * Kick, A);
			Out.SpinePitch = FMath::Lerp(Out.SpinePitch, 5.f - 3.f * Kick - 0.3f * State.AimPitch, A);
			Out.HeadYaw = FMath::Lerp(Out.HeadYaw, 0.f, A);
			Out.HeadPitch = FMath::Lerp(Out.HeadPitch, 6.f - State.AimPitch, A);
			Out.HikeRight += A * (4.f + 5.f * Kick);
		}

		/**
		 *  Recarga a una mano: la muleta aguanta sola en la axila. Engancha la cuerda en el gancho del cinturón,
		 *  empuja la ballesta hacia abajo hasta la nuez, la sube y la izquierda pone un virote de la correa
		 */
		void ApplyReload(const FVesnaAttackState& State, FVesnaTargets& Out)
		{
			const float Time = State.Time;
			// Repitiendo con la cuerda ya en la nuez, va directa a ponerse la ballesta delante
			const float Drawn = State.bCocked ? 1.f : Ease(ReloadHooked, ReloadDrawn, Time);
			// Un golpe la suelta desde donde iba
			const float Kept = State.Cut < 0.f ? 1.f : 1.f - Ease(0.f, ReloadCutTime, State.Cut);
			// Arco abajo y la cureña contra el vientre
			const FQuat Span = HandOnBar(FVector(0.f, -0.97f, -0.24f), FVector(0.f, 0.24f, -0.97f), true);
			// Delante del pecho, apuntando algo a su izquierda, para ponerle el virote
			const FQuat Hold = HandOnBar(FVector(-0.2f, -0.1f, 0.97f), FVector(0.55f, 0.81f, 0.2f), true);
			const float Lift = State.bCocked ? 1.f : Ease(ReloadDrawn + 0.03f, 0.98f, Time);
			const float From = State.bCocked ? ReloadCockedFrom : 0.f;

			Out.AttackGrip = FMath::Lerp(BeltHook - Span.RotateVector(StringNock(Drawn)), FVector(-13.f, 28.f, 122.f), Lift);
			// Al subirla la separa del cuerpo para que el arco no lo cruce
			Out.AttackGrip += FVector(-7.f, 8.f, 0.f) * FMath::Sin(UE_PI * Lift);
			Out.AttackRotation = FQuat::Slerp(Span, Hold, Lift);
			Out.AttackPole = FMath::Lerp(FVector(-1.f, 0.2f, 0.15f), FVector(-0.8f, -0.6f, -0.2f), Lift).GetSafeNormal();
			Out.bAttackOnPelvis = true;
			Out.AttackWeight = Ease(From, From + ReloadHooked - 0.06f, Time) * (1.f - Ease(ReloadReturn, 1.6f, Time)) * Kept;

			const float Body = Out.AttackWeight;
			Out.SpineYaw += 9.f * Body;
			Out.SpinePitch += Body * (6.f + 5.f * FMath::Sin(UE_PI * FMath::Clamp((Time - ReloadHooked) / 0.45f, 0.f, 1.f)));
			Out.HeadPitch += 22.f * Body;
			Out.HeadYaw *= 1.f - Body;
			Out.PelvisOffset.Z -= 1.5f * Body;

			Out.LeftOff = Ease(0.55f, ReloadBoltTaken - 0.02f, Time) * (1.f - Ease(ReloadReturn, 1.58f, Time)) * Kept;
			Out.LeftToBow = Ease(0.97f, ReloadBoltSet - 0.04f, Time);
			Out.StringDraw = Drawn;
			Out.Bolt = Time < ReloadBoltTaken ? EVesnaBolt::None : (Time < ReloadBoltSet ? EVesnaBolt::InHand : EVesnaBolt::OnBow);
			if (State.Cut >= 0.f)
			{
				// El que llevaba en los dedos se le cae; la cuerda a medio tensar se escapa del gancho
				if (Out.Bolt == EVesnaBolt::InHand)
				{
					Out.Bolt = EVesnaBolt::None;
				}
				if (!State.bCocked && Time < ReloadDrawn)
				{
					Out.StringDraw = Drawn * (1.f - Ease(0.f, 0.08f, State.Cut));
				}
			}
		}
	}

	void ApplyAttack(const FVesnaAttackState& State, EVesnaWeapon Weapon, FVesnaTargets& Out)
	{
		Out.StringDraw = State.bLoaded || State.bCocked ? 1.f : 0.f;
		Out.Bolt = State.bLoaded ? EVesnaBolt::OnBow : EVesnaBolt::None;
		if (Weapon == EVesnaWeapon::Crossbow)
		{
			ApplyAim(State, Out);
			if (State.Attack == EVesnaAttack::Reload)
			{
				ApplyReload(State, Out);
			}
			return;
		}

		// Si la hoja ha chocado, desanda un poco el golpe desde ahí y vuelve a la guardia sin completarlo
		float Time = State.Time;
		float Kept = 1.f;
		if (State.Rebound >= 0.f)
		{
			Time = FMath::Max(Time - ReboundBack * Ease(0.f, 0.12f, State.Rebound), 0.f);
			Kept = 1.f - Ease(0.08f, ReboundTime, State.Rebound);
		}

		FStrike Strike;
		switch (State.Attack)
		{
		case EVesnaAttack::Slash: Strike = Slash(Time); break;
		case EVesnaAttack::Backhand: Strike = Backhand(Time, State.ChainFrom); break;
		case EVesnaAttack::Thrust: Strike = Thrust(Time); break;
		default: return;
		}
		Strike.Weight *= Kept;
		Strike.Yaw *= Kept;
		Strike.Pitch *= Kept;
		Strike.Pelvis *= Kept;
		if (State.Attack == EVesnaAttack::Thrust)
		{
			const FQuat Guard = HandOnBar(Out.WeaponDir, Out.WeaponFingers, true);
			const FQuat Hand = FQuat::Slerp(Guard, Strike.Rotation, Strike.Weight);
			// Agachada o de rodillas, baja con la cadera
			const FVector Low(0.f, 0.f, FMath::Min(Out.PelvisOffset.Z - Strike.Pelvis.Z + 10.f, 0.f));
			Out.WeaponGrip = FMath::Lerp(Out.WeaponGrip, Strike.Grip + Low, Strike.Weight);
			Out.WeaponDir = Hand.GetAxisZ();
			Out.WeaponFingers = -Hand.GetAxisX();
			Out.WeaponPole = FMath::Lerp(Out.WeaponPole.GetSafeNormal(), Strike.Pole, Strike.Weight);
		}
		else
		{
			Out.AttackWeight = Strike.Weight;
			Out.AttackGrip = Strike.Grip;
			Out.AttackRotation = Strike.Rotation;
			Out.AttackPole = Strike.Pole;
		}
		Out.SpineYaw += Strike.Yaw;
		Out.PelvisYaw += 0.3f * Strike.Yaw;
		Out.SpinePitch += Strike.Pitch;
		Out.PelvisOffset += Strike.Pelvis;
		// El hombro izquierdo carga en la muleta con el golpe
		Out.HikeLeft += 0.4f * FMath::Max(Strike.Pitch, 0.f);
		Out.HikeRight += 8.f * Strike.Weight * FMath::Clamp((Strike.Grip.Z - 130.f) / 30.f, 0.f, 1.f);
	}
}
