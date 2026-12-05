// Confines Salvajes

#include "Vesna/VesnaGait.h"

namespace VesnaGait
{
	namespace
	{
		/** Onda del ciclo que vale 1 en la fase Peak */
		float Wave(float Phase, float Peak, float Cycles = 1.f)
		{
			return FMath::Cos(UE_TWO_PI * Cycles * (Phase - Peak));
		}

		float Smooth(float T)
		{
			T = FMath::Clamp(T, 0.f, 1.f);
			return T * T * (3.f - 2.f * T);
		}

		/** Interpola entre claves (fase, valor) ordenadas, con arranque y frenada suaves */
		float Curve(float X, std::initializer_list<FVector2f> Keys)
		{
			const FVector2f* Previous = Keys.begin();
			for (const FVector2f* Key = Keys.begin(); Key != Keys.end(); ++Key)
			{
				if (X <= Key->X)
				{
					const float Span = Key->X - Previous->X;
					return Span > 0.f ? FMath::Lerp(Previous->Y, Key->Y, Smooth((X - Previous->X) / Span)) : Key->Y;
				}
				Previous = Key;
			}
			return Previous->Y;
		}
	}

	void Contact(float Phase, float StrikePhase, float Stride, float Duty, float Follow, float& Offset, float& Swing)
	{
		const float Local = FMath::Frac(Phase - StrikePhase + 1.f);
		const float Front = 0.5f * Stride * Duty;
		if (Local <= Duty)
		{
			// En apoyo retrocede exactamente lo que avanza el cuerpo: no patina
			Offset = Front - Stride * Local;
			Swing = -1.f;
			return;
		}

		// En el aire: curva de Hermite que sale y llega en la dirección del apoyo
		const float T = (Local - Duty) / (1.f - Duty);
		const float Tangent = -Stride * (1.f - Duty) * Follow;
		const float T2 = T * T;
		const float T3 = T2 * T;
		Offset = (2.f * T3 - 3.f * T2 + 1.f) * -Front + (T3 - 2.f * T2 + T) * Tangent
			+ (-2.f * T3 + 3.f * T2) * Front + (T3 - T2) * Tangent;
		Swing = T;
	}

	namespace
	{
		FVesnaTargets Blend(const FVesnaTargets& A, const FVesnaTargets& B, float Alpha)
		{
			FVesnaTargets Out = A;
			const auto Number = [Alpha](float& Value, float Other) { Value = FMath::Lerp(Value, Other, Alpha); };
			const auto Point = [Alpha](FVector& Value, const FVector& Other) { Value = FMath::Lerp(Value, Other, Alpha); };
			Point(Out.PelvisOffset, B.PelvisOffset);
			Number(Out.PelvisPitch, B.PelvisPitch);
			Number(Out.PelvisRoll, B.PelvisRoll);
			Number(Out.PelvisYaw, B.PelvisYaw);
			Number(Out.SpinePitch, B.SpinePitch);
			Number(Out.SpineRoll, B.SpineRoll);
			Number(Out.SpineYaw, B.SpineYaw);
			Number(Out.HeadPitch, B.HeadPitch);
			Number(Out.HeadYaw, B.HeadYaw);
			Number(Out.HikeRight, B.HikeRight);
			Number(Out.HikeLeft, B.HikeLeft);
			Point(Out.Ankle, B.Ankle);
			Number(Out.FootPitch, B.FootPitch);
			Number(Out.ToeBend, B.ToeBend);
			Number(Out.StumpFlex, B.StumpFlex);
			Number(Out.StumpAbduct, B.StumpAbduct);
			Point(Out.CrutchTip, B.CrutchTip);
			Point(Out.CrutchGrip, B.CrutchGrip);
			Point(Out.FreeHand, B.FreeHand);
			Point(Out.WeaponGrip, B.WeaponGrip);
			Point(Out.WeaponDir, B.WeaponDir);
			Point(Out.WeaponFingers, B.WeaponFingers);
			Point(Out.WeaponPole, B.WeaponPole);
			Number(Out.Combat, B.Combat);
			return Out;
		}

		/** Coloca el pie: al levantar el talón gira sobre la almohadilla; al apoyarlo, sobre el talón */
		void PlaceFoot(FVesnaTargets& Out, float X, float Offset, float Lift, float Pitch, float Swing)
		{
			const FVector2f Pivot = Pitch > 0.f ? FVector2f(13.3f, 1.2f) : FVector2f(-5.f, 0.f);
			const float Angle = FMath::DegreesToRadians(Pitch);
			const FVector2f Arm = FVector2f(0.f, AnkleHeight) - Pivot;
			const FVector2f Turned(Arm.X * FMath::Cos(Angle) + Arm.Y * FMath::Sin(Angle), -Arm.X * FMath::Sin(Angle) + Arm.Y * FMath::Cos(Angle));
			Out.Ankle = FVector(X, Offset + Pivot.X + Turned.X, Pivot.Y + Turned.Y + Lift);
			Out.FootPitch = Pitch;
			Out.ToeBend = FMath::Max(Pitch, 0.f) * (Swing < 0.f ? 1.f : 1.f - Smooth(Swing * 2.f));
		}

		/** Reposo apoyada en la muleta: respira, reparte el peso poco a poco y mira alrededor */
		FVesnaTargets CrutchIdle(float Time)
		{
			const float Breath = FMath::Sin(Time * 1.7f);
			const float Shift = FMath::Sin(Time * 0.55f);
			const float Look = Smooth(FMath::Sin(Time * 0.31f) * 1.8f - 0.5f) - Smooth(-FMath::Sin(Time * 0.31f) * 1.8f - 0.8f);

			FVesnaTargets Out;
			Out.PelvisOffset = FVector(1.5f + 2.6f * Shift, 0.5f * Shift, -2.8f + 0.35f * Breath - 0.5f * FMath::Abs(Shift));
			Out.PelvisRoll = -1.5f - 1.2f * Shift;
			Out.PelvisYaw = 1.5f * Shift;
			Out.SpinePitch = 4.f + 0.9f * Breath;
			Out.SpineRoll = -2.f + 2.2f * Shift;
			Out.SpineYaw = 3.f * Look;
			Out.HeadPitch = 2.f - 1.5f * FMath::Abs(Look);
			Out.HeadYaw = 28.f * Look;
			Out.HikeRight = 5.f - 2.5f * Shift + 0.8f * Breath;
			Out.HikeLeft = 0.8f * Breath;
			Out.Ankle = FVector(8.f, -1.f, AnkleHeight);
			Out.StumpFlex = 6.f + 1.5f * Shift + 0.8f * Breath;
			Out.StumpAbduct = 3.f;
			Out.CrutchTip = FVector(-31.f, 15.f, 0.f);
			Out.CrutchGrip = FVector(-27.f + Shift, 6.f, 0.f);
			Out.FreeHand = FVector(26.f + Shift, 3.f, 90.f + 0.5f * Breath);
			return Out;
		}

		/** Andar: el pie y la muleta se alternan como dos piernas */
		FVesnaTargets CrutchWalk(float P, float Stride)
		{
			float FootOffset, FootSwing, TipOffset, TipSwing;
			Contact(P, 0.f, Stride, WalkDuty, 0.6f, FootOffset, FootSwing);
			Contact(P, CrutchStrike, Stride, WalkDuty, 0.6f, TipOffset, TipSwing);

			FVesnaTargets Out;
			// El cuerpo pasa por encima de cada apoyo (dos subidas por ciclo) y se hunde en el cambio
			Out.PelvisOffset = FVector(
				0.5f + 4.f * Wave(P, 0.28f),
				2.5f * Wave(P, 0.55f),
				-5.4f + 2.9f * Wave(P, 0.28f, 2.f) - 0.8f * Wave(P, 0.78f));
			Out.PelvisPitch = 3.f + 2.f * Wave(P, 0.62f, 2.f);
			Out.PelvisRoll = -3.5f * Wave(P, 0.28f);
			Out.PelvisYaw = 8.f * Wave(P, 0.f);
			// Apoyada en la muleta, el tronco se vuelca hacia delante y hacia la derecha
			Out.SpinePitch = 8.f + 5.f * Wave(P, 0.7f);
			Out.SpineRoll = -1.5f + 4.5f * Wave(P, 0.28f);
			Out.SpineYaw = -13.f * Wave(P, 0.02f);
			Out.HeadPitch = 5.f - 1.5f * Wave(P, 0.7f);
			Out.HikeRight = Curve(P, { { 0.f, 6.f }, { 0.12f, 1.f }, { 0.42f, 1.f }, { 0.55f, 6.f }, { 0.74f, 12.f }, { 1.f, 6.f } });

			if (FootSwing < 0.f)
			{
				PlaceFoot(Out, 7.f, FootOffset, 0.f, Curve(P, { { 0.f, -14.f }, { 0.09f, 0.f }, { 0.36f, 0.f }, { WalkDuty, 34.f } }), FootSwing);
			}
			else
			{
				PlaceFoot(Out, 7.f, FootOffset, 9.f * FMath::Sin(UE_PI * FMath::Pow(FootSwing, 0.8f)),
					Curve(FootSwing, { { 0.f, 34.f }, { 0.35f, 20.f }, { 0.75f, -6.f }, { 1.f, -14.f } }), FootSwing);
			}

			// El muñón acompaña: se adelanta mientras el pie empuja y se recoge atrás cuando el pie pasa
			Out.StumpFlex = 8.f + 13.f * Wave(P, 0.52f);
			Out.StumpAbduct = 3.f + 1.5f * Wave(P, 0.78f);

			// Muleta: la contera se clava; en el aire se levanta y se abre un poco para pasar
			const float Arc = TipSwing >= 0.f ? FMath::Sin(UE_PI * TipSwing) : 0.f;
			Out.CrutchTip = FVector(-30.f - 4.f * Arc, 9.f + TipOffset, 4.5f * Arc);
			Out.CrutchGrip = FVector(-26.5f, 6.f + 0.22f * TipOffset + Out.PelvisOffset.Y, 0.f);

			// El brazo libre compensa en contra del pie
			Out.FreeHand = FVector(27.f + 2.f * Wave(P, 0.78f), 3.f - 15.f * Wave(P, 0.04f), 91.f + 3.f * Wave(P, 0.54f) + 2.f * Wave(P, 0.28f, 2.f));
			return Out;
		}

		/** Correr: zancadas largas con dos vuelos por ciclo, impulsándose en el pie y saltando sobre la muleta */
		FVesnaTargets CrutchRun(float P, float Stride)
		{
			float FootOffset, FootSwing, TipOffset, TipSwing;
			Contact(P, 0.f, Stride, RunFootDuty, 0.28f, FootOffset, FootSwing);
			Contact(P, CrutchStrike, Stride, RunCrutchDuty, 0.2f, TipOffset, TipSwing);

			FVesnaTargets Out;
			Out.PelvisOffset = FVector(
				0.5f + 3.f * Wave(P, 0.15f),
				2.f * Wave(P, 0.38f),
				Curve(P, { { 0.f, -9.f }, { 0.14f, -11.f }, { 0.3f, -8.f }, { 0.38f, -5.f }, { 0.46f, -5.f }, { 0.59f, -6.f }, { 0.73f, -6.f }, { 0.86f, -5.f }, { 1.f, -9.f } }));
			Out.PelvisPitch = 8.f + 3.f * Wave(P, 0.6f);
			Out.PelvisRoll = -3.f * Wave(P, 0.15f);
			Out.PelvisYaw = 9.f * Wave(P, 0.02f);
			Out.SpinePitch = Curve(P, { { 0.f, 12.f }, { 0.15f, 16.f }, { 0.35f, 11.f }, { 0.6f, 17.f }, { 0.8f, 14.f }, { 1.f, 12.f } });
			Out.SpineRoll = -2.f + 4.f * Wave(P, 0.15f) - 2.f * Wave(P, 0.6f);
			Out.SpineYaw = -15.f * Wave(P, 0.05f);
			Out.HeadPitch = -1.f;
			Out.HikeRight = Curve(P, { { 0.f, 4.f }, { 0.3f, 1.f }, { 0.45f, 7.f }, { 0.6f, 15.f }, { 0.75f, 8.f }, { 1.f, 4.f } });

			if (FootSwing < 0.f)
			{
				PlaceFoot(Out, 5.f, FootOffset, 0.f, Curve(P, { { 0.f, -8.f }, { 0.07f, 2.f }, { 0.17f, 6.f }, { RunFootDuty, 40.f } }), FootSwing);
			}
			else
			{
				// Tras empujar, la pierna se recoge bajo el cuerpo y vuelve a lanzarse delante
				PlaceFoot(Out, 5.f, FootOffset, 30.f * FMath::Sin(UE_PI * FMath::Pow(FootSwing, 0.75f)),
					Curve(FootSwing, { { 0.f, 40.f }, { 0.3f, 48.f }, { 0.75f, 5.f }, { 1.f, -8.f } }), FootSwing);
			}

			Out.StumpFlex = Curve(P, { { 0.f, -2.f }, { 0.3f, 32.f }, { 0.55f, 14.f }, { 0.8f, -8.f }, { 1.f, -2.f } });
			Out.StumpAbduct = 4.f;

			const float Arc = TipSwing >= 0.f ? FMath::Sin(UE_PI * TipSwing) : 0.f;
			// En el aire la contera sale hacia fuera en vez de subir: así la mano no se encoge contra el hombro
			Out.CrutchTip = FVector(-30.f - 15.f * Arc, 11.f + TipOffset, 7.f * Arc);
			Out.CrutchGrip = FVector(-23.f, 17.f + 0.28f * TipOffset, 0.f);

			Out.FreeHand = FVector(29.f + 4.f * Wave(P, 0.6f), 8.f - 24.f * Wave(P, 0.03f), 103.f - 6.f * Wave(P, 0.22f) + 3.f * Wave(P, 0.6f));
			return Out;
		}

		/** En guardia: la muleta bajo la axila izquierda, el pie bajo el cuerpo y el arma delante */
		FVesnaTargets CombatIdle(float Time)
		{
			const float Breath = FMath::Sin(Time * 2.f);
			const float Shift = FMath::Sin(Time * 0.8f);

			FVesnaTargets Out;
			Out.Combat = 1.f;
			Out.PelvisOffset = FVector(5.f + 1.2f * Shift, 0.f, -7.f + 0.5f * Breath);
			Out.PelvisPitch = 3.f;
			Out.PelvisRoll = 1.f;
			Out.PelvisYaw = -9.f;
			Out.SpinePitch = 8.f + 0.8f * Breath;
			Out.SpineRoll = 4.f + 0.8f * Shift;
			Out.SpineYaw = -9.f;
			// Los ojos al frente aunque el cuerpo vaya de medio lado
			Out.HeadPitch = 1.f;
			Out.HeadYaw = 2.f * FMath::Sin(Time * 0.47f);
			Out.HikeLeft = 11.f + 0.8f * Breath;
			Out.Ankle = FVector(-1.f, 9.f, AnkleHeight);
			Out.StumpFlex = 5.f + 1.f * Breath;
			Out.StumpAbduct = 4.f;
			Out.CrutchTip = FVector(36.f, 4.f, 0.f);
			Out.WeaponGrip = FVector(-25.f, 31.f + 0.8f * Shift, 106.f + 1.1f * Breath);
			Out.WeaponDir = FVector(0.12f, 0.55f + 0.03f * Shift, 0.82f);
			return Out;
		}

		/** Avanzar en guardia: pasos cortos y firmes, sin dejar de apuntar */
		FVesnaTargets CombatWalk(float P, float Stride)
		{
			float FootOffset, FootSwing, TipOffset, TipSwing;
			Contact(P, 0.f, Stride, CombatDuty, 0.4f, FootOffset, FootSwing);
			Contact(P, CrutchStrike, Stride, CombatDuty, 0.35f, TipOffset, TipSwing);

			FVesnaTargets Out;
			Out.Combat = 1.f;
			// El peso va del pie, casi en el centro, a la muleta, a la izquierda
			Out.PelvisOffset = FVector(
				5.f - 4.f * Wave(P, 0.28f),
				2.f * Wave(P, 0.52f),
				-10.f + 2.6f * Wave(P, 0.28f, 2.f) + 0.8f * Wave(P, 0.75f));
			Out.PelvisPitch = 4.f;
			Out.PelvisRoll = 1.f + 2.f * Wave(P, 0.28f);
			Out.PelvisYaw = -7.f + 5.f * Wave(P, 0.f);
			Out.SpinePitch = 10.f + 3.f * Wave(P, 0.72f);
			Out.SpineRoll = 4.f - 3.f * Wave(P, 0.28f);
			Out.SpineYaw = -8.f - 5.f * Wave(P, 0.02f);
			Out.HeadPitch = 2.f;
			Out.HikeLeft = Curve(P, { { 0.f, 10.f }, { 0.12f, 5.f }, { 0.42f, 5.f }, { 0.55f, 10.f }, { 0.75f, 15.f }, { 1.f, 10.f } });

			if (FootSwing < 0.f)
			{
				PlaceFoot(Out, -2.f, 3.f + FootOffset, 0.f, Curve(P, { { 0.f, -10.f }, { 0.09f, 0.f }, { 0.36f, 0.f }, { CombatDuty, 30.f } }), FootSwing);
			}
			else
			{
				PlaceFoot(Out, -2.f, 3.f + FootOffset, 8.f * FMath::Sin(UE_PI * FMath::Pow(FootSwing, 0.8f)),
					Curve(FootSwing, { { 0.f, 30.f }, { 0.35f, 18.f }, { 0.75f, -4.f }, { 1.f, -10.f } }), FootSwing);
			}

			Out.StumpFlex = 8.f + 11.f * Wave(P, 0.52f);
			Out.StumpAbduct = 4.f;

			const float Arc = TipSwing >= 0.f ? FMath::Sin(UE_PI * TipSwing) : 0.f;
			Out.CrutchTip = FVector(35.f + 4.f * Arc, 4.f + TipOffset, 6.f * Arc);
			Out.WeaponGrip = FVector(-25.f + 1.5f * Wave(P, 0.28f), 30.f + 1.5f * Wave(P, 0.05f), 102.f + 1.8f * Wave(P, 0.33f, 2.f));
			Out.WeaponDir = FVector(0.12f, 0.57f + 0.05f * Wave(P, 0.1f), 0.8f);
			return Out;
		}
	}

	namespace
	{
		/** Agachada con la muleta: cadera abajo y la muleta abierta hacia fuera, como tercer apoyo */
		void CrouchCrutch(FVesnaTargets& Out)
		{
			Out.PelvisOffset += FVector(-0.5f, -7.f, -31.f);
			Out.PelvisPitch += 9.f;
			Out.SpinePitch += 20.f;
			Out.HeadPitch -= 5.f;
			Out.HikeRight = 3.f;
			Out.StumpFlex += 22.f;
			Out.StumpAbduct += 4.f;
			Out.Ankle = FVector(9.f, 3.f, AnkleHeight);
			Out.CrutchTip = FVector(-64.f, 36.f, 0.f);
			Out.CrutchGrip = FVector(-31.f, 14.f, 0.f);
			Out.FreeHand += FVector(1.f, 17.f, -36.f);
		}

		/** Agachada en guardia: la muleta telescópica se recoge bajo la axila */
		void CrouchArmed(FVesnaTargets& Out)
		{
			Out.PelvisOffset += FVector(1.f, -5.f, -28.f);
			Out.PelvisPitch += 8.f;
			Out.SpinePitch += 13.f;
			Out.HeadPitch -= 3.f;
			Out.HikeLeft -= 4.f;
			Out.StumpFlex += 20.f;
			Out.StumpAbduct += 4.f;
			Out.Ankle = FVector(0.f, 7.f, AnkleHeight);
			Out.CrutchTip = FVector(44.f, 12.f, 0.f);
			Out.WeaponGrip += FVector(-1.f, 4.f, -27.f);
		}

		/** Avanzar agachada: adelanta la muleta y después desliza el pie, sin saltitos */
		FVesnaTargets Creep(const FVesnaTargets& Still, float P, float Stride, bool bArmed)
		{
			float FootOffset, FootSwing, TipOffset, TipSwing;
			Contact(P, 0.f, Stride, CrouchDuty, 0.2f, FootOffset, FootSwing);
			Contact(P, 0.5f, Stride, CrouchDuty, 0.2f, TipOffset, TipSwing);

			FVesnaTargets Out = Still;
			// El peso pasa del pie a la muleta sin subir ni bajar apenas
			const float Side = bArmed ? -1.f : 1.f;
			Out.PelvisOffset += FVector(-3.f * Side * Wave(P, 0.35f), 3.f * Wave(P, 0.35f, 2.f), 1.4f * Wave(P, 0.2f, 2.f));
			Out.PelvisYaw += 6.f * Wave(P, 0.f);
			Out.SpineYaw -= 8.f * Wave(P, 0.02f);
			Out.SpinePitch += 3.f * Wave(P, 0.7f, 2.f);
			const float Slide = FootSwing >= 0.f ? FMath::Sin(UE_PI * FootSwing) : 0.f;
			PlaceFoot(Out, Still.Ankle.X, Still.Ankle.Y + FootOffset, 2.5f * Slide, 6.f * Slide, FootSwing);
			const float Arc = TipSwing >= 0.f ? FMath::Sin(UE_PI * TipSwing) : 0.f;
			Out.CrutchTip += FVector(0.f, TipOffset, 6.f * Arc);
			Out.CrutchGrip.Y += 0.3f * TipOffset;
			Out.FreeHand.Y -= 8.f * Wave(P, 0.04f);
			return Out;
		}

		/**
		 *  Rodilla a tierra: apoya la rodilla, tumba la muleta al lado (a la izquierda si va armada) y queda quieta.
		 *  Con la ballesta, la izquierda la sujeta por debajo
		 */
		void ApplyKneel(float Kneel, float Time, bool bArmed, FVesnaTargets& Out)
		{
			if (Kneel <= 0.f)
			{
				return;
			}
			const float Down = FMath::SmoothStep(0.f, 0.75f, Kneel);
			// La baja sin soltarla y la deja caer los últimos centímetros
			const float Lower = FMath::SmoothStep(0.12f, 0.66f, Kneel);
			const float Lay = FMath::SmoothStep(0.66f, 0.8f, Kneel);
			const float Rest = FMath::SmoothStep(0.76f, 1.f, Kneel);
			const float Breath = FMath::Sin(Time * 1.7f);
			// Al dejarla se inclina hacia ese lado
			const float Reach = FMath::Sin(UE_PI * FMath::Clamp((Kneel - 0.32f) / 0.68f, 0.f, 1.f));
			const float Side = bArmed ? 1.f : -1.f;

			const auto Number = [Down](float& Value, float Goal) { Value = FMath::Lerp(Value, Goal, Down); };
			Out.PelvisOffset = FMath::Lerp(Out.PelvisOffset, FVector(3.f, -4.f, -47.f + 0.4f * Breath), Down);
			Number(Out.PelvisPitch, 6.f);
			Number(Out.PelvisRoll, 0.f);
			Number(Out.SpinePitch, 10.f + 0.8f * Breath);
			Number(Out.HikeLeft, 0.f);
			Number(Out.HikeRight, 0.f);
			Number(Out.StumpFlex, 12.f);
			Number(Out.StumpAbduct, 8.f);
			Out.SpinePitch += 22.f * Reach;
			Out.SpineRoll += 24.f * Side * Reach;
			// La pierna: rodilla en el suelo por delante, pie atrás sobre los dedos
			Out.Ankle = FMath::Lerp(Out.Ankle, FVector(8.f, -37.f, 13.f), Down);
			// Pasa levantado, no arrastrando a través del suelo
			Out.Ankle.Z += 5.f * FMath::Sin(UE_PI * Down);
			Number(Out.FootPitch, 62.f);
			Number(Out.ToeBend, 55.f);

			// Baja el travesaño junto a ella mientras la contera resbala hacia delante: mide siempre lo mismo.
			// Armada, parte de la axila; si no, de la mano
			const FVector From = bArmed ? FVector(18.f, 3.f, 82.f) : Out.CrutchGrip;
			const FVector Low(38.f * Side, 16.f, 28.f);
			const FVector Held = FMath::Lerp(From, Low, Lower);
			const FVector2D Before = FVector2D(Out.CrutchTip.X - From.X, Out.CrutchTip.Y - From.Y).GetSafeNormal();
			const FVector2D Heading = FMath::Lerp(Before, FVector2D(0.03f * Side, 1.f), Lower).GetSafeNormal();
			const float Radius = FMath::Sqrt(FMath::Max(FMath::Square(CrutchLength) - FMath::Square(Held.Z - Out.CrutchTip.Z * (1.f - Lower)), 0.f));
			Out.CrutchTip = FVector(Held.X + Heading.X * Radius, Held.Y + Heading.Y * Radius, Out.CrutchTip.Z * (1.f - Lower));

			Out.CrutchLower = Lower;
			Out.HeldTop = Low;
			Out.CrutchLay = Lay;
			const FVector Along(0.03f * Side, 1.f, 0.f);
			const float Far = FMath::Sqrt(FMath::Square(CrutchLength) - FMath::Square(Low.Z));
			Out.LaidTip = FVector(Low.X, Low.Y, 3.f) + Along * Far;
			Out.LaidTop = Out.LaidTip - Along.GetSafeNormal() * CrutchLength;
			if (bArmed)
			{
				if (Out.Weapon == EVesnaWeapon::Crossbow)
				{
					// A dos manos: la trae al centro y apunta algo cruzada, para que la izquierda llegue a la cureña
					Out.WeaponGrip = FMath::Lerp(Out.WeaponGrip, FVector(-15.f, 28.f, 76.f + 0.5f * Breath), Down);
					Out.WeaponDir = FMath::Lerp(Out.WeaponDir, FVector(0.15f, -0.1f, 1.f), Down);
					Out.WeaponFingers = FMath::Lerp(Out.WeaponFingers, FVector(0.45f, 1.f, 0.f), Down);
				}
				else
				{
					Out.WeaponGrip = FMath::Lerp(Out.WeaponGrip, FVector(-24.f, 30.f, 66.f + 0.5f * Breath), Down);
				}
				Out.LeftRest = Rest;
				Out.LeftRestWrist = FVector(21.f, 13.f, 47.f + 0.4f * Breath);
			}
			else
			{
				// La derecha baja con el mango y, al soltarlo, descansa sobre el muslo
				const FVector Thigh(-17.f, 16.f, 47.f);
				Out.CrutchGrip = FMath::Lerp(Held, Thigh, Rest);
				Out.RightOpen = Rest;
				Out.RightRestWrist = FVector(-21.f, 14.f, 47.f + 0.4f * Breath);
				Out.FreeHand = FMath::Lerp(Out.FreeHand, FVector(19.f, 17.f, 48.f), Down);
			}
		}
	}

	FVesnaDrawPhases DrawPhases(float Draw)
	{
		const auto Span = [Draw](float From, float To) { return Smooth((Draw - From) / (To - From)); };
		return { Span(0.f, 0.22f), Span(0.22f, 0.46f), Span(DrawSwitch, DrawGrab), Span(DrawGrab, 1.f), Draw >= DrawGrab };
	}

	FTransform Sheath(EVesnaWeapon Weapon)
	{
		if (Weapon == EVesnaWeapon::Sword)
		{
			// Empuñadura sobre el hombro derecho; la hoja baja en diagonal por la vaina
			return FTransform(FRotationMatrix::MakeFromZX(FVector(0.482f, -0.065f, -0.874f), FVector(-0.411f, 0.864f, -0.291f)).ToQuat(),
				SwordSheathGrip);
		}
		// La ballesta cuelga plana del costado derecho de la mochila, con el arco abajo, algo vuelta hacia
		// atrás para que la mano llegue sin doblar la muñeca, y la empuñadura hacia fuera
		return FTransform(FRotationMatrix::MakeFromZX(FVector::XAxisVector, FVector(0.f, 0.5f, 0.866f)).ToQuat(), CrossbowSheathGrip);
	}

	namespace
	{
	/** La postura de la marcha, sin ataques ni golpes */
	FVesnaTargets Posture(const FVesnaGaitState& State)
	{
		const float P = FMath::Frac(State.Phase);
		const float Move = Smooth(State.Move);

		FVesnaTargets Crutch = Blend(CrutchWalk(P, State.WalkStride * State.StrideScale), CrutchRun(P, State.RunStride * State.StrideScale), Smooth(State.Run));
		Crutch = Blend(CrutchIdle(State.Time), Crutch, Move);
		FVesnaTargets Armed = Blend(CombatIdle(State.Time), CombatWalk(P, State.CombatStride * State.StrideScale), Move);
		if (State.Weapon == EVesnaWeapon::Crossbow)
		{
			// La ballesta se apunta al frente, algo más alta y recogida que la espada
			Armed.WeaponGrip += FVector(4.f, -2.f, 6.f);
			// Ladeada hacia dentro, como se sostiene a una mano: el arco se ve
			Armed.WeaponDir = FVector(0.35f, -0.05f, 1.f);
			Armed.WeaponFingers = FVector(0.1f, 1.f, 0.f);
		}
		const float Crouch = Smooth(State.Crouch);
		if (Crouch > 0.f)
		{
			FVesnaTargets LowCrutch = CrutchIdle(State.Time);
			CrouchCrutch(LowCrutch);
			LowCrutch = Blend(LowCrutch, Creep(LowCrutch, P, State.CrouchStride * State.StrideScale, false), Move);
			Crutch = Blend(Crutch, LowCrutch, Crouch);

			FVesnaTargets LowArmed = CombatIdle(State.Time);
			if (State.Weapon == EVesnaWeapon::Crossbow)
			{
				LowArmed.WeaponGrip += FVector(4.f, -2.f, 6.f);
				LowArmed.WeaponDir = Armed.WeaponDir;
				LowArmed.WeaponFingers = Armed.WeaponFingers;
			}
			CrouchArmed(LowArmed);
			LowArmed = Blend(LowArmed, Creep(LowArmed, P, State.CrouchStride * State.StrideScale, true), Move);
			Armed = Blend(Armed, LowArmed, Crouch);
		}
		FVesnaTargets Out = Blend(Crutch, Armed, Smooth(State.Body()));
		Out.CrutchGrip = Crutch.CrutchGrip;
		Out.FreeHand = Crutch.FreeHand;

		// Las fases del arma no se mezclan: se copian de la postura armada
		Out.WeaponFingers = Armed.WeaponFingers;
		Out.WeaponPole = Armed.WeaponPole;

		const FVesnaDrawPhases Phases = DrawPhases(State.Draw);
		Out.Carry = Phases.Carry;
		Out.Transfer = Phases.Transfer;
		Out.Reach = Phases.Reach;
		Out.Present = Phases.Present;
		Out.Weapon = State.Weapon;
		Out.Handover = FVector(-1.f, 24.f, 93.f);
		// La contera pasa por delante arrastrando por el suelo mientras la muleta cambia de mano: no pierde el apoyo
		const FVector Ahead(5.f, 33.f, FMath::Lerp(Crutch.CrutchTip.Z, Armed.CrutchTip.Z, 0.5f));
		Out.CrutchTip = FMath::Lerp(FMath::Lerp(Crutch.CrutchTip, Ahead, Phases.Carry), Armed.CrutchTip, Phases.Transfer);

		// En el aire recoge la pierna y la muleta
		const float Air = Smooth(State.Air);
		if (Air > 0.f)
		{
			FVesnaTargets Jump = Out;
			Jump.Ankle = FVector(6.f, -12.f, 26.f);
			Jump.FootPitch = 25.f;
			Jump.ToeBend = 0.f;
			Jump.CrutchTip = FMath::Lerp(FVector(-42.f, 22.f, 14.f), FVector(40.f, 12.f, 10.f), Out.Combat);
			Jump.StumpFlex = 25.f;
			Jump.FreeHand = FVector(44.f, 8.f, 108.f);
			Out = Blend(Out, Jump, Air);
		}

		// La muleta es rígida: en la mano, el agarre queda sobre una esfera alrededor de la contera.
		// Se calcula con la contera del modo movimiento para que no se deforme al cambiar de modo
		const FVector Tip = Out.Combat > 0.f ? FMath::Lerp(Crutch.CrutchTip, Out.CrutchTip, Air) : Out.CrutchTip;
		const float DX = Out.CrutchGrip.X - Tip.X;
		const float DY = Out.CrutchGrip.Y - Tip.Y;
		const float Rise = FMath::Sqrt(FMath::Max(FMath::Square(CrutchLength) - DX * DX - DY * DY, FMath::Square(50.f)));
		Out.CrutchGrip.Z = Tip.Z + Rise;

		ApplyKneel(State.Kneel, State.Time, State.Draw > 0.5f, Out);
		return Out;
	}

	/** Lo que le falta al pie para tocar el suelo, por el talón o por la almohadilla (cm) */
	float FootClearance(const FVesnaTargets& T)
	{
		const float Angle = FMath::DegreesToRadians(T.FootPitch);
		const float Heel = T.Ankle.Z + 5.f * FMath::Sin(Angle) - AnkleHeight * FMath::Cos(Angle);
		const float Ball = T.Ankle.Z - 13.3f * FMath::Sin(Angle) - (AnkleHeight - 1.2f) * FMath::Cos(Angle) - 1.2f;
		return FMath::Min(Heel, Ball);
	}

	/**
	 *  Encajando un golpe. El pie y la contera se quedan donde estaban (si alguno iba en el aire, baja ahí mismo);
	 *  al rehacerse, cada uno se levanta para volver a su sitio de reposo, de uno en uno
	 */
	FVesnaTargets Struck(const FVesnaGaitState& State)
	{
		FVesnaTargets Held = Posture(State);
		const float T = State.Hurt.Time;
		const bool bKneeling = State.Kneel > 0.f;
		if (State.Air <= 0.f && !bKneeling)
		{
			const float Plant = FMath::SmoothStep(0.f, HurtIn, T);
			// El pie en el aire baja plano, algo recogido para que la pierna llegue
			if (FootClearance(Held) > 0.3f)
			{
				Held.Ankle = FMath::Lerp(Held.Ankle, FVector(Held.Ankle.X, FMath::Clamp(Held.Ankle.Y, -18.0, 22.0), AnkleHeight), Plant);
				Held.FootPitch *= 1.f - Plant;
				Held.ToeBend *= 1.f - Plant;
			}
			Held.CrutchTip.Z *= 1.f - Plant;
		}

		FVesnaGaitState Rest = State;
		Rest.Move = Rest.Run = 0.f;
		const FVesnaTargets Still = Posture(Rest);
		FVesnaTargets Out = Blend(Held, Still, FMath::SmoothStep(HurtOut, HurtTime, T));
		Out.Weapon = Held.Weapon;
		Out.CrutchGrip = FMath::Lerp(Held.CrutchGrip, Still.CrutchGrip, FMath::SmoothStep(HurtOut, HurtTime, T));

		// El apoyo que haya que mover va por el aire: nunca arrastrando
		const auto Step = [T](const FVector& From, const FVector& To, float Start, float End, float Lift)
		{
			const float A = FMath::SmoothStep(Start, End, T);
			FVector At = FMath::Lerp(From, To, A);
			const float Far = FVector::Dist2D(From, To);
			At.Z += Lift * FMath::Min(Far / 8.f, 1.f) * FMath::Sin(UE_PI * A);
			return At;
		};
		Out.Ankle = Step(Held.Ankle, Still.Ankle, HurtFootFrom, HurtFootTo, 5.f);
		const float Foot = FMath::SmoothStep(HurtFootFrom, HurtFootTo, T);
		Out.FootPitch = FMath::Lerp(Held.FootPitch, Still.FootPitch, Foot);
		Out.ToeBend = FMath::Lerp(Held.ToeBend, Still.ToeBend, Foot);
		Out.CrutchTip = Step(Held.CrutchTip, Still.CrutchTip, HurtTipFrom, HurtTipTo, 6.f);
		// En la mano la muleta sigue siendo rígida mientras baja o cambia de sitio
		if (Out.Combat <= 0.f && !bKneeling)
		{
			const FVector2D Aside(Out.CrutchGrip.X - Out.CrutchTip.X, Out.CrutchGrip.Y - Out.CrutchTip.Y);
			Out.CrutchGrip.Z = Out.CrutchTip.Z + FMath::Sqrt(FMath::Max(FMath::Square(CrutchLength) - Aside.SizeSquared(), FMath::Square(50.f)));
		}
		return Out;
	}

	/** Se encoge hacia el lado contrario al golpe: la cadera y el tronco se van, la cabeza se esconde */
	void ApplyHurt(const FVesnaGaitState& State, FVesnaTargets& Out)
	{
		const float T = State.Hurt.Time;
		const float W = FMath::SmoothStep(0.f, HurtIn, T) * (1.f - FMath::SmoothStep(HurtOut, 0.62f, T));
		if (W <= 0.f)
		{
			return;
		}
		const FVector2D Push = State.Hurt.Push.GetSafeNormal();
		const FVector Way(Push.X, Push.Y, 0.f);
		const bool bKneeling = State.Kneel > 0.5f;
		// Agachada hay menos recorrido; con la rodilla en el suelo la cadera apenas se mueve
		const float Low = FMath::Lerp(1.f, 0.65f, State.Crouch);
		const float Hips = bKneeling ? 0.2f : Low;
		const float Armed = Out.Combat;

		// De frente se dobla sobre el vientre con la cadera atrás; por la espalda se va entera hacia delante
		Out.PelvisOffset += (Way * 9.f + FVector(0.f, 0.f, -6.f)) * (Hips * W);
		Out.PelvisRoll += 6.f * Push.X * Hips * W;
		Out.SpinePitch += (21.f + 6.f * Push.Y) * Low * W;
		Out.SpineRoll += 24.f * Push.X * Low * W;
		Out.SpineYaw += 16.f * Push.X * Low * W;
		Out.HeadPitch += (18.f - 8.f * Push.Y) * W;
		Out.HeadYaw += 30.f * Push.X * W;
		// En la axila de la muleta el hombro ya va cargado
		Out.HikeRight += 15.f * W;
		Out.HikeLeft += 9.f * (1.f - Armed) * W;
		Out.StumpFlex += 10.f * Low * W;

		// El brazo libre se recoge contra el pecho
		Out.FreeHand = FMath::Lerp(Out.FreeHand, FVector(17.f, 17.f, 112.f - 28.f * State.Crouch) + Way * 6.f, 0.8f * W);
		// El arma se la acerca al cuerpo, que se va con el golpe
		Out.WeaponGrip += (Way * 9.f + FVector(-4.f, -5.f, -6.f)) * (Armed * Hips * W);
		// La hoja se le abre hacia fuera: al doblarse, la cabeza no baja sobre ella
		if (State.Weapon == EVesnaWeapon::Sword)
		{
			Out.WeaponDir = FMath::Lerp(Out.WeaponDir.GetSafeNormal(), FVector(-0.65f, 0.65f, 0.4f).GetSafeNormal(), 0.85f * Armed * W);
		}
		Out.AttackGrip += FVector(0.f, -3.f, -2.f) * W;
		Out.LeftRestWrist += Way * (4.f * W);
		Out.RightRestWrist += Way * (4.f * W);

		// La muleta, en la mano, cede con ella girando sobre la contera, que no se mueve
		if (Out.Combat <= 0.f && !bKneeling)
		{
			const float Long = FVector::Dist(Out.CrutchGrip, Out.CrutchTip);
			const FVector Grip = Out.CrutchGrip + Way * (7.f * Hips * W) + FVector(0.f, 0.f, -3.f * W);
			Out.CrutchGrip = Out.CrutchTip + (Grip - Out.CrutchTip).GetSafeNormal() * Long;
		}
	}
	}

	FVesnaTargets Evaluate(const FVesnaGaitState& State)
	{
		const bool bHurt = State.Hurt.Time >= 0.f && State.Hurt.Time < HurtTime;
		FVesnaTargets Out = bHurt ? Struck(State) : Posture(State);
		ApplyAttack(State.Attack, State.Weapon, Out);
		// De rodillas apunta a dos manos: se pone más de frente y recoge algo el brazo para que la izquierda llegue
		const float TwoHands = Out.Aim * Out.LeftRest;
		Out.SpineYaw += 15.f * TwoHands;
		Out.PelvisYaw += 6.f * TwoHands;
		Out.WeaponGrip += FVector(3.f, -6.f, 0.f) * TwoHands;
		if (bHurt)
		{
			ApplyHurt(State, Out);
		}
		return Out;
	}
}
