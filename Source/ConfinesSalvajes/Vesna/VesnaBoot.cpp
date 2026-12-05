// Confines Salvajes

#include "Vesna/VesnaBoot.h"
#include "Vesna/VesnaDrag.h"

namespace VesnaBoot
{
	namespace
	{
		/** Por dónde cogen la bota las manos, en su marco (origen en el tobillo) */
		const FVector LeftSide(9.5f, 3.f, 33.f);
		const FVector RightSide(-9.f, 5.f, 33.f);
		/** Alturas de las tres hebillas */
		constexpr float Buckles[] = { 36.f, 27.f, 18.f };
		/** Del puño a la contera con la muleta en la mano (cm) */
		constexpr float StickLength = 87.f;
		inline const FVector LaidGrip(-33.f, -18.f, 9.f);

		struct FHand
		{
			FVector Grip, Thumb, Fingers, Pole;
			float Fingering = 0.f;
		};

		FHand Mix(const FHand& A, const FHand& B, float T)
		{
			const auto Way = [T](const FVector& From, const FVector& To) { return FMath::Lerp(From.GetSafeNormal(), To.GetSafeNormal(), T).GetSafeNormal(); };
			return { FMath::Lerp(A.Grip, B.Grip, T), Way(A.Thumb, B.Thumb), Way(A.Fingers, B.Fingers), Way(A.Pole, B.Pole),
				FMath::Lerp(A.Fingering, B.Fingering, T) };
		}

		/** Lo que cambia mientras está sentada */
		struct FSeat
		{
			FVector Pelvis;
			float PelvisPitch, SpinePitch, SpineRoll, SpineYaw, HeadPitch, HeadYaw;
			FVector Ankle, KneePole;
			float FootPitch;
			FHand Right, Left;
		};

		FSeat Mix(const FSeat& A, const FSeat& B, float T)
		{
			return { FMath::Lerp(A.Pelvis, B.Pelvis, T), FMath::Lerp(A.PelvisPitch, B.PelvisPitch, T), FMath::Lerp(A.SpinePitch, B.SpinePitch, T),
				FMath::Lerp(A.SpineRoll, B.SpineRoll, T), FMath::Lerp(A.SpineYaw, B.SpineYaw, T), FMath::Lerp(A.HeadPitch, B.HeadPitch, T), FMath::Lerp(A.HeadYaw, B.HeadYaw, T),
				FMath::Lerp(A.Ankle, B.Ankle, T), FMath::Lerp(A.KneePole.GetSafeNormal(), B.KneePole.GetSafeNormal(), T).GetSafeNormal(),
				FMath::Lerp(A.FootPitch, B.FootPitch, T), Mix(A.Right, B.Right, T), Mix(A.Left, B.Left, T) };
		}

		/** La inclinación del pie que deja el tobillo como en la malla en reposo, que es la forma de la bota suelta */
		float Neutral(const FVector& Pelvis, const FVector& Ankle, const FVector& Pole)
		{
			constexpr float Thigh = 40.9f, Shin = 46.6f;
			const FVector Hip = Pelvis + FVector(11.1f, -0.6f, 1.2f);
			const FVector Line = Hip - Ankle;
			const float Length = FMath::Clamp(static_cast<float>(Line.Size()), 8.f, Thigh + Shin - 0.1f);
			const FVector Along = Line.GetSafeNormal();
			const FVector Out = (Pole - Along * FVector::DotProduct(Pole, Along)).GetSafeNormal();
			const float Cos = FMath::Clamp((Shin * Shin + Length * Length - Thigh * Thigh) / (2.f * Shin * Length), -1.f, 1.f);
			const FVector Up = Along * Cos + Out * FMath::Sqrt(1.f - Cos * Cos);
			// La caña en reposo se echa 5,4 grados hacia delante
			return -(FMath::RadiansToDegrees(FMath::Atan2(Up.Z, Up.Y)) - 84.6f);
		}

		/** La izquierda descansando sobre la rodilla */
		FHand OnKnee()
		{
			return { FVector(19.f, -17.f, 50.f), FVector(-0.9f, 0.4f, 0.f), FVector(-0.1f, 0.65f, -0.75f), FVector(1.f, -0.6f, -0.2f), 0.2f };
		}

		/** Sentada como a mitad de levantarse del suelo, con la muleta plantada delante */
		FSeat Sitting(const FVesnaTargets& Base)
		{
			FSeat S;
			S.Pelvis = FVector(5.f, -40.f, 25.f);
			S.PelvisPitch = -8.f;
			S.SpinePitch = 26.f;
			S.SpineRoll = 0.f;
			S.SpineYaw = 0.f;
			S.HeadPitch = 4.f;
			S.HeadYaw = 0.f;
			S.Ankle = Base.Ankle;
			S.KneePole = FVector(0.15f, 0.5f, 0.85f);
			S.FootPitch = 0.f;
			S.Right = { FVector(-30.f, -14.f, 58.f), FVector(0.f, 0.94f, 0.35f), FVector(0.f, 0.35f, -0.94f), FVector(-0.9f, -0.6f, 0.f), 0.f };
			S.Left = OnKnee();
			return S;
		}

		/** Inclinada a la derecha, dejando la muleta en el suelo */
		FSeat Laying(const FVesnaTargets& Base)
		{
			FSeat S = Sitting(Base);
			S.Pelvis = FVector(5.f, -42.f, 15.f);
			S.PelvisPitch = 8.f;
			S.SpinePitch = 38.f;
			S.SpineRoll = -22.f;
			S.HeadPitch = 24.f;
			S.HeadYaw = -22.f;
			S.Right = { LaidGrip, FVector(0.f, 0.f, 1.f), FVector(0.f, 1.f, -0.05f), FVector(-1.f, -0.5f, 0.3f), 0.f };
			return S;
		}

		/** Con el pie acercado y las manos en la bota, a la altura Height de su caña */
		FSeat Working(const FVesnaTargets& Base, float Height)
		{
			FSeat S = Sitting(Base);
			// Cuanto más abajo está la hebilla, más se dobla sobre la pierna
			const float Low = (36.f - Height) / 18.f;
			S.Pelvis = FVector(5.f, -41.f, 17.f);
			S.PelvisPitch = 10.f;
			S.SpinePitch = 34.f + 20.f * Low;
			S.SpineYaw = 1.f + 28.f * FMath::Square(Low - 0.5f);
			S.HeadPitch = 24.f;
			// El talón apoyado y la punta hacia arriba
			S.Ankle = FVector(9.f, 34.f, 13.f);
			S.KneePole = FVector(0.3f, 0.1f, 1.f);
			S.FootPitch = Neutral(S.Pelvis, S.Ankle, S.KneePole);
			const FTransform Worn = FTransform(FQuat(FVector::XAxisVector, -FMath::DegreesToRadians(S.FootPitch)), S.Ankle);
			const FVector Up = Worn.TransformVectorNoScale(FVector::UpVector);
			const FVector Ahead = Worn.TransformVectorNoScale(FVector::YAxisVector);
			S.Left = { Worn.TransformPosition(FVector(10.f, -2.f, Height)), Up, Ahead, FVector(1.f, -0.5f, -0.2f), 0.7f };
			S.Right = { Worn.TransformPosition(FVector(-7.5f, 7.f, Height)), Up, Ahead, FVector(-1.f, -0.5f, -0.2f), 0.2f };
			return S;
		}

		/** Las manos cerradas en la boca de la bota donde esté */
		void Hold(FSeat& S, const FTransform& At)
		{
			const FVector Up = At.TransformVectorNoScale(FVector::UpVector);
			const FVector Ahead = At.TransformVectorNoScale(FVector::YAxisVector);
			S.Left = { At.TransformPosition(LeftSide), Up, Ahead, FVector(1.f, -0.5f, -0.2f), 1.f };
			S.Right = { At.TransformPosition(RightSide), Up, Ahead, FVector(-1.f, -0.5f, -0.2f), 0.f };
		}

		/** Ha sacado la bota: el pie recogido y la rodilla abierta, para no darse en el pecho */
		FSeat Drawn(const FVesnaTargets& Base)
		{
			FSeat S = Working(Base, 33.f);
			S.Pelvis = FVector(5.f, -36.f, 16.f);
			S.PelvisPitch = 5.f;
			S.SpinePitch = 30.f;
			S.SpineYaw = 0.f;
			S.HeadPitch = 20.f;
			S.Ankle = FVector(8.f, -8.f, 22.f);
			S.KneePole = FVector(0.5f, 0.1f, 0.6f);
			S.FootPitch = -38.f;
			return S;
		}

		/** Deja la bota a su izquierda */
		FSeat Setting(const FVesnaTargets& Base)
		{
			FSeat S = Drawn(Base);
			S.Pelvis = FVector(5.f, -30.f, 16.f);
			S.PelvisPitch = 2.f;
			S.SpinePitch = 30.f;
			S.HeadPitch = 28.f;
			S.HeadYaw = 28.f;
			S.Ankle = FVector(9.f, 2.f, 8.5f);
			S.KneePole = FVector(0.05f, 0.4f, 0.9f);
			S.FootPitch = 0.f;
			S.Right = { FVector(-24.f, -12.f, 34.f), FVector(0.f, 1.f, 0.2f), FVector(0.2f, 0.2f, -1.f), FVector(-1.f, -0.5f, 0.f), 0.7f };
			return S;
		}

		float Ease(float From, float To, float Time) { return FMath::SmoothStep(From, To, Time); }

		/** Cuánto va de la bota fuera del pie: sacándola, apartándola y posándola */
		FTransform Carried(const FVesnaTargets& Base, float Time)
		{
			const FSeat From = Working(Base, 33.f);
			const FQuat Worn(FVector::XAxisVector, -FMath::DegreesToRadians(From.FootPitch));
			const FQuat Upright(FVector::ZAxisVector, FMath::DegreesToRadians(-4.f));
			const FVector Out(11.f, 44.f, 18.f);
			const FVector Side(32.f, 32.f, 19.f);
			if (Time < Pulled)
			{
				return FTransform(Worn, FMath::Lerp(From.Ankle, Out, Ease(Detach, Pulled, Time)));
			}
			if (Time < Aside)
			{
				const float T = Ease(Pulled, Aside, Time);
				return FTransform(FQuat::Slerp(Worn, Upright, 0.7f * T), FMath::Lerp(Out, Side, T));
			}
			const float T = Ease(Aside, Down, Time);
			FVector At = FMath::Lerp(Side, RestAt, T);
			At.Z += 4.f * FMath::Sin(PI * T);
			return FTransform(FQuat::Slerp(FQuat::Slerp(Worn, Upright, 0.7f), Upright, T), At);
		}

		FSeat Seat(const FVesnaTargets& Base, float Time)
		{
			if (Time < Laid)
			{
				return Mix(Sitting(Base), Laying(Base), Ease(Sat, Laid - 0.05f, Time));
			}
			if (Time < Reached)
			{
				FSeat S = Mix(Laying(Base), Working(Base, Buckles[0]), Ease(Laid, Reached, Time));
				// Primero levanta el pie y después llegan las manos
				const float Hands = Ease(Laid + 0.15f, Reached, Time);
				const FSeat From = Laying(Base), To = Working(Base, Buckles[0]);
				S.Right = Mix(From.Right, To.Right, Hands);
				S.Left = Mix(From.Left, To.Left, Hands);
				S.Right.Fingering = Time < Reached - 0.25f ? FMath::Lerp(0.f, 0.8f, Ease(Laid, Laid + 0.2f, Time)) : FMath::Lerp(0.8f, To.Right.Fingering, Ease(Reached - 0.25f, Reached, Time));
				return S;
			}
			if (Time < Detach)
			{
				// Una hebilla tras otra, de arriba abajo, con un tirón en cada una
				constexpr float Each = 0.43f;
				const float Part = (Time - Reached) / Each;
				const int32 Index = FMath::Min(static_cast<int32>(Part), 2);
				FSeat S = Working(Base, Buckles[Index]);
				if (Index < 2)
				{
					S = Mix(S, Working(Base, Buckles[Index + 1]), Ease(0.65f, 1.f, Part - Index));
				}
				if (Time < Reached + 3.f * Each)
				{
					const float Tug = FMath::Square(FMath::Sin(PI * FMath::Min((Part - Index) / 0.65f, 1.f)));
					S.Left.Grip += FVector(1.5f, -2.5f, 0.f) * Tug;
					S.Right.Grip += FVector(-1.f, 1.f, 0.f) * Tug;
					S.HeadPitch += 3.f * Tug;
				}
				else
				{
					// Sube las manos a la boca de la bota
					FSeat Grab = Working(Base, 33.f);
					Hold(Grab, FTransform(FQuat(FVector::XAxisVector, -FMath::DegreesToRadians(Grab.FootPitch)), Grab.Ankle));
					S = Mix(S, Grab, Ease(Reached + 3.f * Each, Detach, Time));
				}
				return S;
			}
			if (Time < Pulled)
			{
				const float T = Ease(Detach, Pulled, Time);
				FSeat S = Mix(Working(Base, 33.f), Drawn(Base), T);
				// Mientras la caña la cubre el tobillo no se dobla
				S.FootPitch = FMath::Lerp(Neutral(S.Pelvis, S.Ankle, S.KneePole), Drawn(Base).FootPitch, Ease(0.6f, 1.f, T));
				Hold(S, Carried(Base, Time));
				return S;
			}
			if (Time < Down)
			{
				const float T = Ease(Pulled, Down, Time);
				FSeat S = Mix(Drawn(Base), Setting(Base), T);
				const FHand Free = S.Right;
				Hold(S, Carried(Base, Time));
				// La derecha la suelta en cuanto la izquierda se la lleva
				S.Right = Mix(S.Right, Free, Ease(Pulled, Aside, Time));
				return S;
			}
			// Suelta la bota y se inclina a por la muleta
			FSeat From = Setting(Base);
			Hold(From, Carried(Base, Down));
			From.Right = Setting(Base).Right;
			FSeat Take = Laying(Base);
			Take.Ankle = Base.Ankle;
			if (Time < Down + 0.7f)
			{
				FSeat S = Mix(From, Take, Ease(Down + 0.05f, Down + 0.7f, Time));
				// La izquierda sale por encima de la boca antes de ir atrás
				const float Leave = Ease(Down, Down + 0.7f, Time);
				S.Left = Mix(From.Left, Take.Left, Leave);
				S.Left.Grip.Z += 16.f * FMath::Sin(PI * FMath::Min(Leave * 1.4f, 1.f));
				S.Left.Grip.X += 6.f * FMath::Sin(PI * Leave);
				return S;
			}
			return Mix(Take, Sitting(Base), Ease(Down + 0.75f, Taken, Time));
		}
	}

	FTransform OnFoot(const FVesnaTargets& Targets)
	{
		const FQuat Turn = FQuat(FVector::YAxisVector, FMath::DegreesToRadians(Targets.FootRoll))
			* FQuat(FVector::XAxisVector, -FMath::DegreesToRadians(Targets.FootPitch))
			* FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(-4.f));
		return FTransform(Turn, Targets.Ankle);
	}

	FTransform Boot(const FVesnaTargets& Base, float Time)
	{
		return Carried(Base, FMath::Clamp(Time, Detach, Down));
	}

	FVesnaTargets Pose(const FVesnaTargets& Base, float Time)
	{
		// Sentarse y levantarse son los de levantarse del suelo tras un agarre, de adelante atrás y de atrás adelante
		constexpr float Seated = 0.92f;
		VesnaDrag::FState Rise;
		Rise.Tool = VesnaDrag::ETool::Crutch;
		Rise.Time = 10.f;
		const bool bDown = Time < Sat;
		const bool bUp = Time > Taken;
		Rise.Rise = bDown ? FMath::Lerp(VesnaDrag::RiseTime, Seated, FMath::Clamp(Time / Sat, 0.f, 1.f))
			: bUp ? FMath::Lerp(Seated, VesnaDrag::RiseTime, FMath::Clamp((Time - Taken) / (Total - Taken), 0.f, 1.f)) : Seated;
		FVesnaTargets Out = VesnaDrag::Pose(Base, Rise);
		// Aquí nadie la sujeta del tobillo: el pie se queda donde estaba
		Out.Ankle = Base.Ankle;
		if (bDown || bUp)
		{
			// La izquierda no llega al suelo por detrás: va a la rodilla
			const FHand Knee = OnKnee();
			Out.ClimbLeft.Grip = Knee.Grip;
			Out.ClimbLeft.Thumb = Knee.Thumb.GetSafeNormal();
			Out.ClimbLeft.Fingers = Knee.Fingers.GetSafeNormal();
			Out.ClimbLeft.Pole = Knee.Pole.GetSafeNormal();
			Out.ClimbLeft.Fingering = Knee.Fingering;
			return Out;
		}

		const FSeat S = Seat(Base, Time);
		Out.PelvisGoal = S.Pelvis;
		Out.PelvisPitch = S.PelvisPitch;
		Out.SpinePitch = S.SpinePitch;
		Out.SpineRoll = S.SpineRoll;
		Out.SpineYaw = S.SpineYaw;
		Out.HeadPitch = S.HeadPitch;
		Out.HeadYaw = S.HeadYaw;
		Out.Ankle = S.Ankle;
		Out.KneePole = S.KneePole;
		Out.FootPitch = S.FootPitch;
		// Dentro de la caña el pie se recoge: rígido, asomaría por el empeine
		if (Time >= Detach && Time < Pulled)
		{
			const float Part = (Time - Detach) / (Pulled - Detach);
			Out.FootScale = 1.f - 0.42f * Ease(0.f, 0.1f, Part) * (1.f - Ease(0.7f, 1.f, Part));
		}
		const auto Put = [](FVesnaClimbHand& Hand, const FHand& From)
		{
			Hand.Weight = 1.f;
			Hand.Grip = From.Grip;
			Hand.Thumb = From.Thumb.GetSafeNormal();
			Hand.Fingers = From.Fingers.GetSafeNormal();
			Hand.Pole = From.Pole.GetSafeNormal();
			Hand.Fingering = From.Fingering;
		};
		Put(Out.ClimbRight, S.Right);
		Put(Out.ClimbLeft, S.Left);

		// La muleta: la derecha la tumba a su lado, girando alrededor del puño, y allí se queda hasta que la recoge
		const FSeat Planted = Sitting(Base);
		const FVector PlantedTip = Out.CrutchTip;
		const FVector Flat = FVector(0.f, 1.f, -0.07f).GetSafeNormal();
		const FVector LaidTip = LaidGrip + Flat * StickLength;
		const float Lowered = Time < Laid ? Ease(Sat, Laid - 0.05f, Time) : 1.f - Ease(Down + 0.75f, Taken, Time);
		const bool bLoose = Time >= Laid && Time < Down + 0.72f;
		const FVector Way = FMath::Lerp((PlantedTip - Planted.Right.Grip).GetSafeNormal(), Flat, Lowered).GetSafeNormal();
		Out.CrutchTip = bLoose ? LaidTip : S.Right.Grip + Way * StickLength;
		Out.CrutchTip.Z = FMath::Max(Out.CrutchTip.Z, 0.f);
		Out.CrutchTurn = Lowered;
		Out.CrutchLay = bLoose ? 1.f : 0.f;
		Out.LaidTop = LaidGrip;
		Out.LaidTip = LaidTip;
		if (bLoose)
		{
			Out.CrutchTurn = 1.f;
		}
		return Out;
	}
}
