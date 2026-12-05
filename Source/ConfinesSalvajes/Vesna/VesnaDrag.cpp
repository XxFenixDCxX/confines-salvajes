// Confines Salvajes

#include "Vesna/VesnaDrag.h"

namespace VesnaDrag
{
	namespace
	{
		/** Del puño a la contera con la muleta en la mano (cm) */
		constexpr float StickLength = 87.f;

		float Smooth(float From, float To, float Time) { return FMath::SmoothStep(From, To, Time); }

		/** Una postura: cadera, tronco, y dónde y cómo van las manos */
		struct FShape
		{
			FVector Pelvis;
			float PelvisPitch, SpinePitch, SpineRoll, HeadPitch, Stump;
			FVector KneePole;
			float FootPitch;
			/** Puño derecho: centro, pulgar, nudillos y codo */
			FVector Grip, Thumb, Fingers, Pole;
			/** Izquierda apoyada (sin arma) */
			FVector Prop, PropPole;
			/** Muleta: contera, y con arma, dónde la sujeta la izquierda */
			FVector Tip, Held;
			/** La muleta va en la mano derecha, suelta: la contera gira alrededor del puño sin acortarse */
			bool bStick = false;
		};

		FShape Mix(const FShape& A, const FShape& B, float T)
		{
			FShape Out;
			const auto Point = [T](const FVector& From, const FVector& To) { return FMath::Lerp(From, To, T); };
			const auto Way = [T](const FVector& From, const FVector& To) { return FMath::Lerp(From.GetSafeNormal(), To.GetSafeNormal(), T).GetSafeNormal(); };
			Out.Pelvis = Point(A.Pelvis, B.Pelvis);
			Out.PelvisPitch = FMath::Lerp(A.PelvisPitch, B.PelvisPitch, T);
			Out.SpinePitch = FMath::Lerp(A.SpinePitch, B.SpinePitch, T);
			Out.SpineRoll = FMath::Lerp(A.SpineRoll, B.SpineRoll, T);
			Out.HeadPitch = FMath::Lerp(A.HeadPitch, B.HeadPitch, T);
			Out.Stump = FMath::Lerp(A.Stump, B.Stump, T);
			Out.KneePole = Way(A.KneePole, B.KneePole);
			Out.FootPitch = FMath::Lerp(A.FootPitch, B.FootPitch, T);
			Out.Grip = Point(A.Grip, B.Grip);
			Out.Thumb = Way(A.Thumb, B.Thumb);
			Out.Fingers = Way(A.Fingers, B.Fingers);
			Out.Pole = Way(A.Pole, B.Pole);
			Out.Prop = Point(A.Prop, B.Prop);
			Out.PropPole = Way(A.PropPole, B.PropPole);
			Out.Tip = Point(A.Tip, B.Tip);
			Out.Held = Point(A.Held, B.Held);
			Out.bStick = A.bStick && B.bStick;
			if (Out.bStick)
			{
				const FVector From = A.Tip - A.Grip, To = B.Tip - B.Grip;
				Out.Tip = Out.Grip + Way(From, To) * FMath::Lerp(From.Size(), To.Size(), T);
				Out.Tip.Z = FMath::Max(Out.Tip.Z, 0.f);
			}
			return Out;
		}

		/** Medio tumbada sobre la mochila, tirada del pie: la muleta no la suelta */
		FShape Lying(ETool Tool)
		{
			FShape S;
			S.Pelvis = FVector(5.f, -73.f, 18.f);
			S.PelvisPitch = -33.f;
			S.SpinePitch = -8.f;
			S.SpineRoll = 4.f;
			S.HeadPitch = 29.f;
			S.Stump = 62.f;
			S.KneePole = FVector(0.25f, 0.1f, 1.f);
			S.FootPitch = -48.f;
			S.Pole = FVector(-1.f, -0.4f, 0.25f);
			S.Prop = FVector(34.f, -110.f, 7.f);
			S.PropPole = FVector(0.6f, -0.6f, 0.5f);
			S.Held = FVector(38.f, -92.f, 12.f);
			S.Tip = FVector(33.f, -9.f, 3.f);
			switch (Tool)
			{
			case ETool::Crutch:
				// El travesaño en la mano, al costado, y la contera arrastrando por delante
				S.Grip = FVector(-36.f, -80.f, 27.f);
				S.Fingers = FVector(-0.08f, 0.96f, -0.27f);
				S.Thumb = FVector(0.f, 0.27f, 0.96f);
				S.Tip = S.Grip + S.Fingers.GetSafeNormal() * StickLength;
				S.bStick = true;
				break;
			case ETool::Sword:
				S.Grip = FVector(-35.f, -86.f, 34.f);
				S.Thumb = FVector(-0.15f, 0.9f, 0.4f);
				S.Fingers = FVector(0.2f, -0.35f, 0.9f);
				break;
			case ETool::Crossbow:
				S.Grip = FVector(-30.f, -82.f, 36.f);
				S.Fingers = FVector(0.12f, 0.98f, -0.1f);
				S.Thumb = FVector(0.f, 0.1f, 1.f);
				break;
			}
			return S;
		}

		/** Sin vida, mientras se la lleva */
		FShape Fainted(ETool Tool)
		{
			FShape S = Lying(Tool);
			S.SpinePitch = 2.f;
			S.SpineRoll = -16.f;
			S.HeadPitch = 62.f;
			S.Stump = 36.f;
			S.Grip = FVector(-44.f, -84.f, 13.f);
			S.Pole = FVector(-1.f, -0.5f, 0.4f);
			if (Tool == ETool::Sword)
			{
				S.Thumb = FVector(-0.25f, 0.97f, 0.03f);
				S.Fingers = FVector(0.f, -0.03f, 1.f);
			}
			else
			{
				S.Fingers = FVector(-0.1f, 0.99f, -0.07f);
				S.Thumb = FVector(0.f, 0.07f, 1.f);
				if (Tool == ETool::Crutch)
				{
					S.Tip = S.Grip + S.Fingers.GetSafeNormal() * StickLength;
				}
			}
			return S;
		}

		/** El brazo en alto, cogiendo impulso */
		FShape Raised(ETool Tool)
		{
			FShape S = Lying(Tool);
			S.PelvisPitch = -34.f;
			S.SpinePitch = -6.f;
			S.SpineRoll = -6.f;
			S.HeadPitch = 26.f;
			S.Grip = FVector(-42.f, -88.f, 94.f);
			S.Thumb = FVector(-0.15f, -0.45f, 0.88f);
			S.Fingers = FVector(0.15f, 0.9f, 0.4f);
			S.Pole = FVector(-1.f, -0.2f, -0.2f);
			if (Tool == ETool::Crutch)
			{
				S.Fingers = FVector(-0.2f, 0.15f, 0.97f);
				S.Thumb = FVector(0.f, -1.f, 0.15f);
				S.Tip = S.Grip + S.Fingers.GetSafeNormal() * StickLength;
			}
			return S;
		}

		/** Doblada sobre las piernas, dando en el brazo que la tiene cogida */
		FShape Struck(ETool Tool, const FVector& Mark)
		{
			FShape S = Lying(Tool);
			S.PelvisPitch = -18.f;
			S.SpinePitch = 34.f;
			S.SpineRoll = 2.f;
			S.HeadPitch = 6.f;
			S.Pole = FVector(-1.f, -0.5f, -0.1f);
			// El puño por encima de la rodilla y lo que lleva, hasta el brazo
			const FVector Along = (Mark - FVector(-14.f, -34.f, 74.f)).GetSafeNormal();
			const FVector Across = (FVector::UpVector - Along * Along.Z).GetSafeNormal();
			if (Tool == ETool::Crutch)
			{
				S.Grip = Mark - Along * 58.f;
				S.Fingers = Along;
				S.Thumb = Across;
				S.Tip = S.Grip + Along * StickLength;
			}
			else
			{
				S.Grip = Mark - Along * 50.f;
				S.Thumb = Along;
				S.Fingers = Across;
			}
			return S;
		}

		/** Apuntando al brazo con la ballesta, incorporada */
		FShape Aiming(const FVector& Mark)
		{
			FShape S = Lying(ETool::Crossbow);
			S.PelvisPitch = -28.f;
			S.SpinePitch = 4.f;
			S.HeadPitch = 20.f;
			S.Grip = FVector(-17.f, -58.f, 62.f);
			S.Fingers = (Mark - S.Grip).GetSafeNormal();
			S.Thumb = (FVector::UpVector - S.Fingers * S.Fingers.Z).GetSafeNormal();
			S.Pole = FVector(-1.f, -0.4f, -0.5f);
			return S;
		}

		FShape Swinging(ETool Tool, float Time, const FVector& Mark)
		{
			const FShape Down = Lying(Tool);
			if (Tool == ETool::Crossbow)
			{
				return Time < ShotHit ? Mix(Down, Aiming(Mark), Smooth(0.f, ShotHit - 0.08f, Time))
					: Mix(Aiming(Mark), Down, Smooth(ShotHit + 0.05f, ShotTime, Time));
			}
			constexpr float Top = 0.22f;
			if (Time < Top)
			{
				return Mix(Down, Raised(Tool), Smooth(0.f, Top, Time));
			}
			if (Time < SwingHit)
			{
				const float Part = (Time - Top) / (SwingHit - Top);
				return Mix(Raised(Tool), Struck(Tool, Mark), Part * Part);
			}
			return Mix(Struck(Tool, Mark), Down, Smooth(SwingHit + 0.04f, SwingTime, Time));
		}

		/** Sentada, recogiendo el pie y plantando la muleta */
		FShape Sitting(ETool Tool, const FVesnaTargets& Base)
		{
			FShape S = Lying(Tool);
			S.Pelvis = FVector(5.f, -40.f, 25.f);
			S.PelvisPitch = -8.f;
			S.SpinePitch = 26.f;
			S.SpineRoll = 0.f;
			S.HeadPitch = 4.f;
			S.Stump = 70.f;
			S.KneePole = FVector(0.15f, 0.5f, 0.85f);
			S.FootPitch = 0.f;
			S.Prop = FVector(32.f, -62.f, 7.f);
			S.Tip = Base.CrutchTip;
			if (Tool == ETool::Crutch)
			{
				S.Grip = FVector(-30.f, -14.f, 58.f);
				S.Fingers = FVector(0.f, 0.35f, -0.94f);
				S.Thumb = FVector(0.f, 0.94f, 0.35f);
				S.Pole = FVector(-0.9f, -0.6f, 0.f);
				// La planta por delante, lo bastante lejos para que no sobre muleta
				S.Tip = FVector(-31.f, 50.f, 0.f);
			}
			else
			{
				S.Grip = FVector(-36.f, -28.f, 56.f);
				S.Held = FVector(30.f, -20.f, 66.f);
			}
			return S;
		}

		/** Subiendo sobre el pie y la muleta */
		FShape Pushing(ETool Tool, const FVesnaTargets& Base)
		{
			FShape S = Sitting(Tool, Base);
			// Plantada: de aquí en adelante la contera no se mueve
			S.bStick = false;
			S.Pelvis = FVector(4.f, -17.f, 60.f);
			S.PelvisPitch = 14.f;
			S.SpinePitch = 22.f;
			S.HeadPitch = -4.f;
			S.Stump = 30.f;
			S.KneePole = FVector(0.12f, 1.f, 0.2f);
			S.Prop = FVector(30.f, -20.f, 60.f);
			if (Tool == ETool::Crutch)
			{
				S.Grip = FVector(-29.f, -2.f, 80.f);
				S.Fingers = FVector(0.f, 0.15f, -0.99f);
				S.Thumb = FVector(0.f, 0.99f, 0.15f);
			}
			else
			{
				S.Grip = FVector(-30.f, 4.f, 86.f);
				S.Held = FVector(24.f, -8.f, 105.f);
			}
			return S;
		}

		/** Aplica la postura sobre la de pie, en la medida de Weight (0 = en pie) */
		void Put(FVesnaTargets& Out, const FShape& S, ETool Tool, float Weight, float Hands)
		{
			Out.PelvisGoal = S.Pelvis;
			Out.PelvisPlaced = Weight;
			const auto Toward = [Weight](float& Value, float Goal) { Value = FMath::Lerp(Value, Goal, Weight); };
			Toward(Out.PelvisPitch, S.PelvisPitch);
			Toward(Out.PelvisRoll, 0.f);
			Toward(Out.PelvisYaw, 0.f);
			Toward(Out.SpinePitch, S.SpinePitch);
			Toward(Out.SpineRoll, S.SpineRoll);
			Toward(Out.SpineYaw, 0.f);
			Toward(Out.HeadPitch, S.HeadPitch);
			Toward(Out.HeadYaw, 0.f);
			Toward(Out.StumpFlex, S.Stump);
			Toward(Out.StumpAbduct, 8.f);
			Toward(Out.FootPitch, S.FootPitch);
			Toward(Out.ToeBend, 0.f);
			Out.KneePole = FMath::Lerp(Out.KneePole.GetSafeNormal(), S.KneePole.GetSafeNormal(), Weight);
			Out.Ankle = FMath::Lerp(Out.Ankle, FVector(9.f, 0.f, HookedAnkle), Weight);

			FVesnaClimbHand& Right = Out.ClimbRight;
			Right.Weight = Hands;
			Right.Grip = S.Grip;
			Right.Thumb = S.Thumb.GetSafeNormal();
			Right.Fingers = S.Fingers.GetSafeNormal();
			Right.Pole = S.Pole.GetSafeNormal();
			Right.Fingering = 0.f;
			Out.CrutchTip = FMath::Lerp(Out.CrutchTip, S.Tip, Hands);
			if (Tool == ETool::Crutch)
			{
				FVesnaClimbHand& Left = Out.ClimbLeft;
				Left.Weight = Hands;
				Left.Grip = S.Prop;
				Left.Thumb = FVector(0.1f, 1.f, 0.f).GetSafeNormal();
				Left.Fingers = FVector(0.85f, -0.35f, -0.4f).GetSafeNormal();
				Left.Pole = S.PropPole.GetSafeNormal();
				Left.Fingering = 0.25f;
			}
			else
			{
				// Con arma, la izquierda saca la muleta de la axila y la lleva en la mano
				Out.HeldTop = S.Held;
				Out.CrutchLower = Hands;
			}
		}
	}

	FVesnaTargets Pose(const FVesnaTargets& Base, const FState& State)
	{
		FVesnaTargets Out = Base;
		const ETool Tool = State.Tool;
		FShape Shape = State.Swing >= 0.f ? Swinging(Tool, State.Swing, State.Mark) : Lying(Tool);
		float Weight = Smooth(0.f, FallTime, State.Time);
		float Hands = Smooth(0.f, FallTime * 0.85f, State.Time);
		float HeadFall = 0.f;
		if (State.Rise < 0.f)
		{
			// Forcejea
			const float Slack = State.Limp >= 0.f ? Smooth(0.f, LimpTime, State.Limp) : 0.f;
			const float Wriggle = Weight * (State.Swing >= 0.f ? 0.3f : 1.f) * (1.f - Slack);
			Shape.SpineRoll += 5.f * Wriggle * FMath::Sin(State.Time * 7.3f);
			Shape.HeadPitch += 5.f * Wriggle * FMath::Sin(State.Time * 5.1f);
			Shape.Stump += 9.f * Wriggle * FMath::Sin(State.Time * 8.7f);
			// Una herida la dobla sobre la pierna; no a medio golpe, que lo desviaría
			if (State.Pain >= 0.f && State.Swing < 0.f)
			{
				const float Pulse = State.Pain < 0.1f ? Smooth(0.f, 0.1f, State.Pain) : 1.f - Smooth(0.1f, PainTime, State.Pain);
				const float Sharp = Pulse * Weight * (1.f - Slack);
				Shape.SpinePitch += 15.f * Sharp;
				Shape.SpineRoll += 11.f * Sharp;
				Shape.HeadPitch -= 34.f * Sharp;
				Shape.Stump += 14.f * Sharp;
			}
			// Sin vida: la barbilla al pecho, ladeada, y la mano al suelo sin soltar lo que lleva
			if (Slack > 0.f)
			{
				Shape = Mix(Shape, Fainted(Tool), Slack);
			}
			HeadFall = -27.f * Slack;
		}
		else
		{
			const float R = State.Rise;
			const FShape Down = Lying(Tool);
			const FShape Sat = Sitting(Tool, Base);
			const FShape Push = Pushing(Tool, Base);
			Shape = R < 0.9f ? Mix(Down, Sat, Smooth(0.1f, 0.9f, R)) : Mix(Sat, Push, Smooth(0.95f, 1.6f, R));
			const float Up = Smooth(1.5f, RiseTime, R);
			Weight = 1.f - Up;
			Hands = 1.f - Smooth(1.6f, RiseTime, R);
		}
		Put(Out, Shape, Tool, Weight, Hands);
		if (Tool == ETool::Crutch && State.Rise >= 0.f)
		{
			// Ya en pie, la levanta para traerla a su sitio: no la arrastra
			Out.CrutchTip.Z += 7.f * FMath::Sin(PI * (1.f - Hands));
		}
		Out.HeadRoll = FMath::Lerp(Out.HeadRoll, HeadFall, Weight);
		Out.Ankle.Z += State.Lift * Weight;
		Out.PelvisOffset *= 1.f - Weight;
		Out.AttackWeight *= 1.f - Hands;
		Out.Aim *= 1.f - Hands;
		return Out;
	}
}
