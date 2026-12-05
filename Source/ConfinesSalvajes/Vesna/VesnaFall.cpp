// Confines Salvajes

#include "Vesna/VesnaFall.h"

namespace VesnaFall
{
	namespace
	{
		struct FKey
		{
			float Time;
			FVector Value;
		};

		/** Pasa por las claves con una curva continua: no se para en cada una, solo al final */
		FVector Path(float Time, std::initializer_list<FKey> Keys)
		{
			const FKey* K = Keys.begin();
			const int32 Num = static_cast<int32>(Keys.size());
			if (Time <= K[0].Time)
			{
				return K[0].Value;
			}
			if (Time >= K[Num - 1].Time)
			{
				return K[Num - 1].Value;
			}
			int32 From = 0;
			while (Time > K[From + 1].Time)
			{
				++From;
			}
			const auto Tangent = [K, Num](int32 Index)
			{
				return Index == 0 || Index == Num - 1 ? FVector::ZeroVector
					: (K[Index + 1].Value - K[Index - 1].Value) / (K[Index + 1].Time - K[Index - 1].Time);
			};
			const float Span = K[From + 1].Time - K[From].Time;
			return FMath::CubicInterp(K[From].Value, Tangent(From) * Span, K[From + 1].Value, Tangent(From + 1) * Span,
				(Time - K[From].Time) / Span);
		}

		float Ease(float From, float To, float Time) { return FMath::SmoothStep(From, To, Time); }
	}

	FVesnaTargets Pose(const FVesnaTargets& Base, float Time)
	{
		FVesnaTargets Out = Base;
		if (Time <= Buckle)
		{
			return Out;
		}

		// La cadera: primero cede la rodilla, atrás y a la izquierda; después da en el suelo
		const float Placed = Ease(Buckle, Knee, Time);
		Out.PelvisPlaced = Placed;
		Out.PelvisGoal = Path(Time, { { Buckle, FVector(6.f, -7.f, 76.f) }, { Knee, FVector(15.f, -20.f, 50.f) },
			{ HipDown, FVector(38.f, -28.f, 22.f) }, { Rest, FVector(44.f, -28.f, 21.f) } });

		const auto Number = [Time](float& Value, float AtKnee, float AtHip, float AtRest)
		{
			const float Start = Value;
			Value = static_cast<float>(Path(Time, { { Buckle, FVector(Start, 0.f, 0.f) }, { Knee, FVector(AtKnee, 0.f, 0.f) },
				{ HipDown, FVector(AtHip, 0.f, 0.f) }, { Rest, FVector(AtRest, 0.f, 0.f) } }).X);
		};
		Number(Out.PelvisRoll, 16.f, 55.f, 80.f);
		Number(Out.PelvisPitch, 8.f, 4.f, 0.f);
		Number(Out.PelvisYaw, 0.f, 0.f, 0.f);
		Number(Out.SpinePitch, 22.f, 10.f, 4.f);
		Number(Out.SpineRoll, 8.f, 2.f, -2.f);
		Number(Out.SpineYaw, 0.f, 4.f, 6.f);
		// La cabeza va por detrás del tronco y es lo último que llega
		Number(Out.HeadRoll, 6.f, 38.f, 100.f);
		Number(Out.HeadPitch, 14.f, 4.f, 8.f);
		Number(Out.HeadYaw, 0.f, 0.f, 6.f);
		Number(Out.HikeRight, 0.f, 0.f, -4.f);
		Number(Out.HikeLeft, 0.f, 6.f, 10.f);
		Number(Out.StumpFlex, 20.f, 30.f, 28.f);
		Number(Out.StumpAbduct, 4.f, -2.f, -6.f);

		// El pie aguanta plantado hasta que la cadera está en el suelo; entonces la pierna se estira y lo lleva en el aire
		const float Unfold = Ease(HipDown - 0.12f, Rest, Time);
		FVector Lies(-20.f, -4.f, 7.f);
		// Soltada de la mano, la contera se queda donde estaba: la pierna no se estira hasta pisarla
		if (Base.Combat <= 0.f && Base.CrutchLay <= 0.f && Base.CrutchTip.Y > -30.f)
		{
			Lies.X = FMath::Clamp(Base.CrutchTip.X + 18.f, Lies.X, 8.f);
		}
		Out.Ankle = FMath::Lerp(Base.Ankle, Lies, Unfold);
		Out.Ankle.Z += 5.f * FMath::Sin(UE_PI * Unfold);
		Out.FootRoll = 76.f * Unfold;
		Out.FootPitch = FMath::Lerp(Base.FootPitch, 18.f, Unfold);
		Out.ToeBend = Base.ToeBend * (1.f - Unfold);
		Out.KneePole = FMath::Lerp(Base.KneePole, FVector(0.1f, 1.f, 0.25f), Placed);

		// Los brazos dejan de sujetar. Primero van por delante, a parar el golpe, y acaban en el suelo
		struct FLimpKey
		{
			float Time;
			FVector2D Elbow;
			float ElbowHeight;
			FVector2D Wrist;
			float WristHeight;
		};
		const auto Fall = [Time](FVesnaLimpArm& Arm, const FLimpKey& Early, const FLimpKey& Mid, const FLimpKey& End)
		{
			const auto Way = [Time, &Early, &Mid, &End](FVector2D FLimpKey::* Member)
			{
				const FVector At = Path(Time, { { Early.Time, FVector((Early.*Member).GetSafeNormal(), 0.f) },
					{ Mid.Time, FVector((Mid.*Member).GetSafeNormal(), 0.f) }, { End.Time, FVector((End.*Member).GetSafeNormal(), 0.f) } });
				return FVector2D(At.X, At.Y);
			};
			Arm.ElbowWay = Way(&FLimpKey::Elbow);
			Arm.WristWay = Way(&FLimpKey::Wrist);
			const FVector Heights = Path(Time, { { Early.Time, FVector(Early.ElbowHeight, Early.WristHeight, 0.f) },
				{ Mid.Time, FVector(Mid.ElbowHeight, Mid.WristHeight, 0.f) }, { End.Time, FVector(End.ElbowHeight, End.WristHeight, 0.f) } });
			Arm.ElbowHeight = Heights.X;
			Arm.WristHeight = Heights.Y;
		};

		// La derecha, la de arriba, queda a lo largo del costado con la mano vencida sobre la cadera. Echada por
		// delante del pecho, el hombro de la malla se abre
		FVesnaLimpArm& Right = Out.LimpRight;
		Right.Weight = Ease(CrutchLoose, 0.8f, Time);
		Fall(Right, { Knee, FVector2D(-0.55f, 0.8f), 72.f, FVector2D(-0.3f, 1.f), 62.f },
			{ HipDown, FVector2D(-0.85f, 0.5f), 52.f, FVector2D(-0.7f, 0.7f), 46.f },
			{ Rest + 0.15f, FVector2D(-1.f, 0.28f), 40.f, FVector2D(-1.f, 0.4f), 36.f });
		Right.Flat = Ease(Knee, Rest, Time);
		Right.Dip = 0.45f;
		Right.Fingering = 0.9f;

		// La izquierda queda debajo: estirada hacia delante por el suelo, con el antebrazo doblado hacia la cabeza
		FVesnaLimpArm& Left = Out.LimpLeft;
		Left.Weight = Ease(CrutchLoose, 0.7f, Time);
		Fall(Left, { Knee, FVector2D(0.55f, 0.8f), 48.f, FVector2D(0.35f, 1.f), 30.f },
			{ HipDown, FVector2D(0.4f, 0.9f), 12.f, FVector2D(0.6f, 0.8f), 5.f },
			{ Rest, FVector2D(0.35f, 0.94f), 6.f, FVector2D(0.92f, 0.4f), 4.5f });
		Left.Flat = Ease(HipDown, Rest, Time);
		// Cayendo, la mano va con el antebrazo; ya en el suelo, los dedos quedan sueltos hacia arriba
		Left.Dip = FMath::Lerp(0.8f, -0.1f, Ease(Knee, HipDown + 0.25f, Time));
		Left.Fingering = 0.3f;

		Out.AttackWeight *= 1.f - Right.Weight;
		Out.Aim = 0.f;
		return Out;
	}
}
