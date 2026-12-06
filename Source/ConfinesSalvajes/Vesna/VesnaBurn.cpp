// Confines Salvajes

#include "Vesna/VesnaBurn.h"

namespace VesnaBurn
{
	namespace
	{
		/** La cadera en la malla en reposo */
		const FVector PelvisAtRest(0.f, 2.43f, 93.18f);
		/** Dónde queda el travesaño al tumbar la muleta de rodillas */
		const FVector CrutchSide(-38.f, 16.f, 28.f);
		/** Cuánto gira para quedar hacia atrás: hacia delante se metería en la boca */
		constexpr float CrutchBack = 150.f;
		/** El nudo colgado, ya de rodillas y girada a mirarlo */
		const FVector KnotOnPack(32.8f, -15.8f, 78.f);
		const FVector HangingWay(0.12f, 0.f, -1.f);
		/** Del nudo al centro del hato */
		constexpr float KnotToCentre = 14.2f;
		/** Centro del hato tumbado: su sitio y hasta dónde lo empuja, ya pasada la cresta del aro */
		const FVector LaidCentre(-1.f, 32.f, 6.4f);
		constexpr float PushedTo = 64.f;
		/** Del nudo al centro del puño */
		const FVector OverKnot(0.f, 0.f, 2.6f);
		/** Para empujarlo lo toma por el cabo, algo más atrás: las llamas quedan lejos de la mano */
		constexpr float CordBack = 6.f;
		const FVector OverCord(0.f, 0.f, 3.5f);

		float Ease(float From, float To, float Time) { return FMath::SmoothStep(From, To, Time); }

		struct FHand
		{
			FVector Grip, Thumb, Fingers, Pole;
			float Fingering = 0.f;
			float Weight = 1.f;
		};

		FHand Mix(const FHand& A, const FHand& B, float T)
		{
			if (A.Weight <= 0.f || B.Weight <= 0.f)
			{
				// Una de las dos es la que ya tenía: solo cambia cuánto manda la otra
				FHand Out = A.Weight <= 0.f ? B : A;
				Out.Weight = FMath::Lerp(A.Weight, B.Weight, T);
				return Out;
			}
			const auto Way = [T](const FVector& From, const FVector& To) { return FMath::Lerp(From.GetSafeNormal(), To.GetSafeNormal(), T).GetSafeNormal(); };
			return { FMath::Lerp(A.Grip, B.Grip, T), Way(A.Thumb, B.Thumb), Way(A.Fingers, B.Fingers), Way(A.Pole, B.Pole),
				FMath::Lerp(A.Fingering, B.Fingering, T), FMath::Lerp(A.Weight, B.Weight, T) };
		}

		const FHand None = { FVector::ZeroVector, FVector::YAxisVector, -FVector::ZAxisVector, -FVector::YAxisVector, 0.f, 0.f };

		/** Cómo tiene el tronco en cada momento */
		struct FBody
		{
			FVector Pelvis;
			float PelvisPitch, SpinePitch, SpineRoll, SpineYaw, HeadPitch, HeadYaw;
		};

		FBody Mix(const FBody& A, const FBody& B, float T)
		{
			return { FMath::Lerp(A.Pelvis, B.Pelvis, T), FMath::Lerp(A.PelvisPitch, B.PelvisPitch, T), FMath::Lerp(A.SpinePitch, B.SpinePitch, T),
				FMath::Lerp(A.SpineRoll, B.SpineRoll, T), FMath::Lerp(A.SpineYaw, B.SpineYaw, T), FMath::Lerp(A.HeadPitch, B.HeadPitch, T),
				FMath::Lerp(A.HeadYaw, B.HeadYaw, T) };
		}

		FBody Body(const FVesnaTargets& Base, float Time)
		{
			const FBody Upright = { PelvisAtRest + Base.PelvisOffset, Base.PelvisPitch, Base.SpinePitch, Base.SpineRoll, Base.SpineYaw,
				Base.HeadPitch, Base.HeadYaw };
			const FBody Behind = { Upright.Pelvis, 8.f, 10.f, 6.f, 14.f, 20.f, 55.f };
			const FBody Around = { FVector(4.f, -6.f, 44.f), 18.f, 26.f, 3.f, 8.f, 26.f, 34.f };
			const FBody Laying = { FVector(5.5f, -14.9f, 37.1f), 39.f, 58.f, 0.f, 2.f, -4.f, 0.f };
			const FBody Pocket = { FVector(2.8f, -1.2f, 45.9f), 7.f, 12.f, 0.f, -1.f, 34.f, 0.f };
			const FBody Striking = { FVector(4.6f, -5.8f, 44.4f), 39.f, 57.f, 0.f, 0.f, -8.f, 0.f };
			const FBody Watching = { FVector(3.8f, -4.f, 45.f), 28.f, 38.f, 0.f, 0.f, 6.f, 0.f };
			const FBody Taking = { FVector(6.f, -14.6f, 37.7f), 40.f, 54.f, 0.f, 1.f, -6.f, 0.f };
			const FBody Pushing = { FVector(5.7f, -0.9f, 44.5f), 39.f, 53.f, 0.f, -1.f, -14.f, 0.f };

			struct FKey { float Time; const FBody* At; };
			const FKey Keys[] = {
				{ Kneeled, &Upright }, { Reached, &Behind }, { Unhooked, &Behind }, { 2.2f, &Around }, { Placed, &Laying },
				{ ToolsOut, &Pocket }, { ToolsOut + 0.08f, &Pocket }, { Ready, &Striking }, { Strike2 + 0.14f, &Striking },
				{ 4.5f, &Watching }, { ToolsAway, &Pocket }, { Gripped, &Taking }, { Pushed - 0.1f, &Pushing }, { Pushed + 0.08f, &Pushing },
				{ Rise, &Upright }
			};
			if (Time <= Keys[0].Time)
			{
				return Upright;
			}
			for (int32 Index = 1; Index < UE_ARRAY_COUNT(Keys); ++Index)
			{
				if (Time < Keys[Index].Time)
				{
					return Mix(*Keys[Index - 1].At, *Keys[Index].At, Ease(Keys[Index - 1].Time, Keys[Index].Time, Time));
				}
			}
			return Upright;
		}

		/** El nudo mientras la izquierda lo trae de la mochila al suelo */
		FVector CarriedKnot(float Time)
		{
			const FVector Lifted = KnotOnPack + FVector(3.f, -1.f, 6.f);
			if (Time < Unhooked)
			{
				return FMath::Lerp(KnotOnPack, Lifted, Ease(Reached, Unhooked, Time));
			}
			const float T = Ease(Unhooked, Placed, Time);
			const FVector Laid = LaidCentre - FVector(0.f, KnotToCentre, 0.f);
			// Por fuera del costado y del muslo
			return FMath::CubicInterp(Lifted, FVector(45.f, 70.f, 0.f), Laid, FVector(-40.f, -25.f, -25.f), T);
		}

		FVector CarriedWay(float Time)
		{
			const float T = Ease(Unhooked + 0.05f, Placed - 0.2f, Time);
			const FVector Half(0.12f, 0.7f, -0.7f);
			return T < 0.5f ? FMath::Lerp(HangingWay.GetSafeNormal(), Half.GetSafeNormal(), T * 2.f).GetSafeNormal()
				: FMath::Lerp(Half.GetSafeNormal(), FVector::YAxisVector, T * 2.f - 1.f).GetSafeNormal();
		}

		/** El hato mientras lo empuja y cae: dónde está su centro y hacia dónde apunta */
		void Shoved(float Time, FVector& OutCentre, FVector& OutWay)
		{
			const float Along = FMath::Lerp(static_cast<float>(LaidCentre.Y), PushedTo, Ease(Gripped, Pushed, Time));
			const float Back = LaidCentre.Z + RimAt(Along - KnotToCentre);
			const float Front = LaidCentre.Z + RimAt(Along + KnotToCentre);
			const float Tilt = FMath::Atan2(Front - Back, 2.f * KnotToCentre);
			OutWay = FVector(0.f, FMath::Cos(Tilt), FMath::Sin(Tilt));
			OutCentre = FVector(LaidCentre.X, Along, LaidCentre.Z + RimAt(Along));
			if (Time > Pushed)
			{
				// Pasada la cresta vuelca de morro y se cuela
				const float T = Time - Pushed;
				const float Nose = Tilt - FMath::DegreesToRadians(75.f) * Ease(0.f, 0.3f, T);
				OutWay = FVector(0.f, FMath::Cos(Nose), FMath::Sin(Nose));
				OutCentre += FVector(0.f, 90.f * T, -30.f * T - 480.f * T * T);
			}
		}

		FHand LeftHand(float Time)
		{
			const FHand OnKnot = { KnotOnPack + OverKnot, FVector(0.f, 0.3f, 1.f), FVector(-0.5f, 0.3f, -0.8f), FVector(1.f, -0.4f, -0.4f), 0.95f };
			const FHand Down = { LaidCentre - FVector(0.f, KnotToCentre, 0.f) + OverKnot, FVector(-0.6f, 0.6f, 0.5f), FVector(-0.3f, 0.4f, -0.85f),
				FVector(1.f, -0.2f, 0.2f), 0.95f };
			const FHand InPocket = { FVector(13.f, 13.f, 53.f), FVector(0.f, 0.3f, 1.f), FVector(-0.4f, -0.2f, -0.9f), FVector(1.f, -0.6f, 0.f), 0.8f };
			// El pedernal, quieto sobre el hato
			const FHand Holding = { FVector(8.f, 25.5f, 18.f), FVector(-1.f, 0.f, 0.1f), FVector(-0.1f, 0.7f, -0.7f), FVector(1.f, -0.2f, 0.2f), 0.9f };

			// Inclinada sin nada que hacer con ella, cuelga suelta bajo el hombro
			const FHand Hanging = { FVector(27.f, 31.f, 24.f), FVector(-0.2f, 1.f, 0.1f), FVector(-0.1f, 0.25f, -1.f), FVector(1.f, -0.7f, 0.f), 0.25f };

			if (Time < Kneeled)
			{
				return None;
			}
			if (Time < Reached)
			{
				const float T = Ease(Kneeled, Reached, Time);
				FHand Out = Mix(None, OnKnot, T);
				// Llega abierta y cierra al tocarlo
				Out.Fingering = FMath::Lerp(0.15f, 0.95f, Ease(Reached - 0.15f, Reached, Time));
				return Out;
			}
			if (Time < Placed)
			{
				FHand Out = Mix(OnKnot, Down, Ease(Unhooked, Placed, Time));
				Out.Grip = CarriedKnot(Time) + OverKnot;
				return Out;
			}
			if (Time < ToolsOut)
			{
				FHand Out = Mix(Down, InPocket, Ease(Placed + 0.08f, ToolsOut, Time));
				Out.Fingering = FMath::Lerp(0.95f, 0.3f, Ease(Placed, Placed + 0.12f, Time));
				Out.Fingering = FMath::Lerp(Out.Fingering, 0.85f, Ease(ToolsOut - 0.12f, ToolsOut, Time));
				Out.Grip.Z += 7.f * FMath::Sin(PI * Ease(Placed + 0.08f, ToolsOut, Time));
				return Out;
			}
			if (Time < Strike2 + 0.2f)
			{
				return Mix(InPocket, Holding, Ease(ToolsOut + 0.05f, Ready, Time));
			}
			if (Time < ToolsAway)
			{
				return Mix(Holding, InPocket, Ease(4.45f, ToolsAway, Time));
			}
			// Guardado, queda suelta mientras empuja y después vuelve a su sitio
			if (Time < Pushed + 0.1f)
			{
				return Mix(InPocket, Hanging, Ease(ToolsAway + 0.05f, Gripped, Time));
			}
			return Mix(Hanging, None, Ease(Pushed + 0.1f, Rise, Time));
		}

		FHand RightHand(float Time)
		{
			const FHand InPocket = { FVector(-11.f, 14.f, 53.f), FVector(0.f, 0.3f, 1.f), FVector(0.4f, -0.2f, -0.9f), FVector(-1.f, -0.6f, 0.f), 0.15f };
			// El eslabón atravesado, con la palma hacia abajo
			const FHand Raised = { FVector(-13.f, 25.5f, 29.f), FVector(1.f, 0.2f, 0.1f), FVector(0.15f, 0.45f, -0.9f), FVector(-1.f, -0.3f, 0.3f), 0.05f };
			const FHand Struck = { FVector(-6.f, 26.5f, 21.f), FVector(1.f, 0.2f, -0.1f), FVector(0.25f, 0.4f, -0.9f), FVector(-1.f, -0.3f, 0.3f), 0.05f };
			const FHand Past = { FVector(-3.f, 27.5f, 16.5f), FVector(1.f, 0.2f, -0.35f), FVector(0.3f, 0.35f, -0.9f), FVector(-1.f, -0.3f, 0.3f), 0.05f };
			FVector Centre, Way;
			Shoved(FMath::Clamp(Time, Gripped, Pushed), Centre, Way);
			const FHand OnCord = { Centre - Way * (KnotToCentre + CordBack) + OverCord, FVector(0.3f, 1.f, 0.1f), FVector(0.2f, 0.3f, -0.95f), FVector(-1.f, -0.4f, 0.3f), 0.1f };

			// Mientras la izquierda deja el hato, cuelga suelta bajo el hombro
			const FHand Hanging = { FVector(-27.f, 33.f, 25.f), FVector(0.2f, 1.f, 0.1f), FVector(0.1f, 0.25f, -1.f), FVector(-1.f, -0.7f, 0.f), 0.75f };
			if (Time < Unhooked + 0.1f)
			{
				return None;
			}
			if (Time < Placed)
			{
				return Mix(None, Hanging, Ease(Unhooked + 0.1f, Placed - 0.1f, Time));
			}
			if (Time < ToolsOut)
			{
				const float T = Ease(Placed + 0.05f, ToolsOut, Time);
				FHand Out = Mix(Hanging, InPocket, T);
				Out.Fingering = FMath::Lerp(0.75f, 0.15f, Ease(ToolsOut - 0.12f, ToolsOut, Time));
				return Out;
			}
			if (Time < Ready)
			{
				return Mix(InPocket, Raised, Ease(ToolsOut + 0.05f, Ready, Time));
			}
			// Cada golpe cae cada vez más deprisa, sigue y vuelve arriba
			for (const float Hit : { Strike1, Strike2 })
			{
				const float From = Hit - 0.18f;
				if (Time >= From && Time < Hit)
				{
					return Mix(Raised, Struck, FMath::Square((Time - From) / (Hit - From)));
				}
				if (Time >= Hit && Time < Hit + 0.07f)
				{
					return Mix(Struck, Past, Ease(Hit, Hit + 0.07f, Time));
				}
			}
			if (Time < Strike2 - 0.18f)
			{
				return Mix(Past, Raised, Ease(Strike1 + 0.07f, Strike2 - 0.18f, Time));
			}
			if (Time < ToolsAway)
			{
				return Mix(Past, InPocket, Ease(4.4f, ToolsAway, Time));
			}
			if (Time < Gripped)
			{
				const float T = Ease(ToolsAway, Gripped, Time);
				FHand Out = Mix(InPocket, OnCord, T);
				Out.Grip.Z += 5.f * FMath::Sin(PI * T);
				Out.Fingering = FMath::Lerp(0.7f, 0.1f, Ease(Gripped - 0.12f, Gripped, Time));
				return Out;
			}
			if (Time < Pushed)
			{
				return OnCord;
			}
			// Suelta y se recoge hasta el muslo
			FHand Open = OnCord;
			Open.Grip += FVector(-3.f, -5.f, 8.f) * Ease(Pushed, Pushed + 0.18f, Time);
			Open.Fingering = FMath::Lerp(0.1f, 0.9f, Ease(Pushed, Pushed + 0.1f, Time));
			return Mix(Open, None, Ease(Pushed + 0.15f, Rise, Time));
		}

		void Put(FVesnaClimbHand& Hand, const FHand& From)
		{
			Hand.Weight = From.Weight;
			Hand.Grip = From.Grip;
			Hand.Thumb = From.Thumb.GetSafeNormal();
			Hand.Fingers = From.Fingers.GetSafeNormal();
			Hand.Pole = From.Pole.GetSafeNormal();
			Hand.Fingering = From.Fingering;
		}

		FTransform Lying(const FVector& Centre, const FVector& Way)
		{
			return FTransform(FRotationMatrix::MakeFromXZ(Way, FVector(0.1f, 0.f, 1.f)).ToQuat(), Centre);
		}
	}

	float Forward(float Time)
	{
		return Ease(Crouched, Kneeled, Time) * (1.f - Ease(Rise, Rise + (Kneeled - Crouched), Time));
	}

	FTransform HungBundle()
	{
		return FTransform(FRotationMatrix::MakeFromXZ(FVector(0.187f, -0.02f, -0.982f), FVector(0.1f, -1.f, 0.1f)).ToQuat(),
			FVector(25.3f, -23.8f, 105.3f));
	}

	FTransform HungCord()
	{
		return FTransform(FRotationMatrix::MakeFromXZ(FVector(0.187f, -0.02f, -0.982f), FVector(0.25f, 1.f, 0.05f)).ToQuat(),
			FVector(22.6f, -23.5f, 119.3f));
	}

	FVesnaTargets Pose(FVesnaGaitState State, float Time)
	{
		// Agacharse y la rodilla son los de siempre; levantarse, al revés
		constexpr float Knee = Kneeled - Crouched;
		State.Crouch = Time < Rise ? FMath::Clamp(Time / Crouched, 0.f, 1.f) : FMath::Clamp((Total - Time) / Crouched, 0.f, 1.f);
		State.Kneel = Time < Rise ? FMath::Clamp((Time - Crouched) / Knee, 0.f, 1.f) : FMath::Clamp(1.f - (Time - Rise) / Knee, 0.f, 1.f);
		FVesnaTargets Out = VesnaGait::Evaluate(State);
		if (State.Kneel <= 0.f)
		{
			return Out;
		}

		// La muleta, en vez de hacia delante, gira y queda tumbada hacia atrás
		FVesnaGaitState Standing = State;
		Standing.Kneel = 0.f;
		const FVector From = VesnaGait::Evaluate(Standing).CrutchGrip;
		const FVector Held = FMath::Lerp(From, CrutchSide, Out.CrutchLower);
		// Repartido por toda la bajada, para que la contera no dé un latigazo
		const FQuat Turn(FVector::ZAxisVector, FMath::DegreesToRadians(CrutchBack * FMath::SmoothStep(0.f, 0.8f, State.Kneel)));
		const FVector Reach = Out.CrutchTip - Held;
		Out.CrutchTip = Held + Turn.RotateVector(Reach);
		const FQuat Behind(FVector::ZAxisVector, FMath::DegreesToRadians(CrutchBack));
		Out.LaidTip = Out.LaidTop + Behind.RotateVector(Out.LaidTip - Out.LaidTop);

		if (Time < Kneeled || Time >= Rise)
		{
			return Out;
		}
		const FBody At = Body(Out, Time);
		Out.PelvisOffset = At.Pelvis - PelvisAtRest;
		Out.PelvisPitch = At.PelvisPitch;
		Out.SpinePitch = At.SpinePitch;
		Out.SpineRoll = At.SpineRoll;
		Out.SpineYaw = At.SpineYaw;
		Out.HeadPitch = At.HeadPitch;
		Out.HeadYaw = At.HeadYaw;
		Put(Out.ClimbRight, RightHand(Time));
		Put(Out.ClimbLeft, LeftHand(Time));
		return Out;
	}

	void Bundle(float Time, FTransform& OutBundle, FTransform& OutCord)
	{
		FVector Knot, Centre, Way;
		// Cuánto está tumbado: el cabo cae hasta el suelo
		float Flat = 1.f;
		if (Time < Placed)
		{
			Knot = CarriedKnot(Time);
			Way = CarriedWay(Time);
			Centre = Knot + Way * KnotToCentre;
			Flat = Ease(Placed - 0.2f, Placed, Time);
		}
		else if (Time < Gripped)
		{
			Way = FVector::YAxisVector;
			Centre = LaidCentre;
			Knot = Centre - Way * KnotToCentre;
		}
		else
		{
			Shoved(Time, Centre, Way);
			Knot = Centre - Way * KnotToCentre;
		}
		OutBundle = Lying(Centre, Way);
		const FVector CordWay = (Way + FVector(0.f, 0.f, 0.22f * Flat)).GetSafeNormal();
		OutCord = Lying(Knot, CordWay);
	}

	void Tools(const FVesnaTargets& Targets, FTransform& OutFlint, FTransform& OutSteel)
	{
		const FVesnaClimbHand& Left = Targets.ClimbLeft;
		const FVesnaClimbHand& Right = Targets.ClimbRight;
		OutFlint = FTransform(FRotationMatrix::MakeFromXZ(Left.Thumb, FVector::UpVector).ToQuat(), Left.Grip + Left.Thumb * 5.5f, FVector(1.2f));
		OutSteel = FTransform(FRotationMatrix::MakeFromXZ(Right.Thumb, -Right.Fingers).ToQuat(), Right.Grip + Right.Thumb * 5.f);
	}

	FVector SparkPoint()
	{
		return FVector(2.f, 27.5f, 19.f);
	}

	float Fire(float Time)
	{
		return 0.35f * Ease(Strike2 + 0.05f, 4.8f, Time) + 0.65f * Ease(4.8f, Swallowed, Time);
	}

	float RimAt(float Ahead)
	{
		// El contorno queda a StandOff - Lean; el perfil es el de Tools/modelar_hurgador.py
		constexpr float Profile[][2] = { { -20.f, 0.f }, { -14.f, 3.f }, { -6.5f, 10.f }, { -1.5f, 12.5f }, { 4.5f, 11.8f },
			{ 8.5f, 8.5f }, { 11.5f, 4.f }, { 13.5f, 0.4f } };
		const float In = Ahead - (StandOff - Lean);
		for (int32 Index = 1; Index < UE_ARRAY_COUNT(Profile); ++Index)
		{
			if (In >= Profile[Index - 1][0] && In < Profile[Index][0])
			{
				return FMath::GetMappedRangeValueClamped(FVector2f(Profile[Index - 1][0], Profile[Index][0]),
					FVector2f(Profile[Index - 1][1], Profile[Index][1]), In);
			}
		}
		return 0.f;
	}
}
