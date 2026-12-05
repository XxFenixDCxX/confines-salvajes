// Confines Salvajes

#include "Hurgador/HurgadorPose.h"

using namespace HurgadorShape;

namespace
{
	/** Cada mano tantea cada tanto, alternándose, y tarda esto en cambiar de sitio (s) */
	constexpr float TapPeriod = 2.2f;
	constexpr float TapTime = 0.55f;
	constexpr float TapHeight = 34.f;
	/** Cuánto acompañan las manos al giro de la cabeza */
	constexpr float HandsFollow = 0.35f;

	float Ease(float Value)
	{
		return FMath::SmoothStep(0.f, 1.f, FMath::Clamp(Value, 0.f, 1.f));
	}

	FVector Direction(const FVector& A, const FVector& B, float T)
	{
		return FMath::Lerp(A.GetSafeNormal(), B.GetSafeNormal(), T).GetSafeNormal();
	}

	FHurgadorArm Mix(const FHurgadorArm& A, const FHurgadorArm& B, float T)
	{
		FHurgadorArm Out;
		Out.Shoulder = FMath::Lerp(A.Shoulder, B.Shoulder, T);
		Out.Wrist = FMath::Lerp(A.Wrist, B.Wrist, T);
		Out.Pole = Direction(A.Pole, B.Pole, T);
		Out.Aim = Direction(A.Aim, B.Aim, T);
		Out.Up = Direction(A.Up, B.Up, T);
		return Out;
	}

	FHurgadorHead Mix(const FHurgadorHead& A, const FHurgadorHead& B, float T)
	{
		FHurgadorHead Out;
		Out.Root = FMath::Lerp(A.Root, B.Root, T);
		Out.Bend = FMath::Lerp(A.Bend, B.Bend, T);
		Out.At = FMath::Lerp(A.At, B.At, T);
		Out.Look = Direction(A.Look, B.Look, T);
		Out.Up = Direction(A.Up, B.Up, T);
		Out.Gape = FMath::Lerp(A.Gape, B.Gape, T);
		return Out;
	}

	/** Medio asomado: las manos en alto sobre la boca y el morro hacia el cielo */
	FHurgadorPose UpPose()
	{
		FHurgadorPose Out;
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const float Side = Index ? 1.f : -1.f;
			FHurgadorArm& Arm = Out.Arm[Index];
			Arm.Shoulder = FVector(6.f, 28.f * Side, -15.f);
			Arm.Wrist = FVector(26.f, 25.f * Side, 100.f);
			Arm.Pole = FVector(-1.f, 0.f, 0.3f);
			Arm.Aim = FVector(0.38f, 0.1f * Side, 0.92f);
			Arm.Up = FVector(-0.9f, 0.f, 0.45f);
		}
		Out.Head.Root = FVector(-45.f, 0.f, -62.f);
		Out.Head.Bend = FVector(-46.f, 0.f, 40.f);
		Out.Head.At = FVector(-12.f, 0.f, 66.f);
		Out.Head.Look = FVector(0.5f, 0.f, 0.87f);
		Out.Head.Up = FVector(-0.87f, 0.f, 0.5f);
		Out.Head.Gape = 4.f;
		return Out;
	}

	template <typename T>
	T Through(const T& Below, const T& Above, const T& Rest, float Progress)
	{
		constexpr float Middle = 0.55f;
		return Progress < Middle ? Mix(Below, Above, Ease(Progress / Middle))
			: Mix(Above, Rest, Ease((Progress - Middle) / (1.f - Middle)));
	}
}

FVector HurgadorShape::Teardrop(float T, float Scale)
{
	const float X = FMath::Cos(T) * Length * 0.5f;
	const float Y = -FMath::Sin(T) * FMath::Sin(T * 0.5f) * (Width * 0.5f) / 0.7698f;
	return FVector(X * Scale, Y * Scale, 0.f);
}

void FHurgadorArm::Solve(FVector& Elbow, FVector& Reached) const
{
	const FVector Line = Wrist - Shoulder;
	const float Distance = FMath::Clamp(Line.Size(), FMath::Abs(Upper - Fore) + 1.f, Upper + Fore - 0.1f);
	const FVector Axis = Line.GetSafeNormal();
	const float Along = (Upper * Upper - Fore * Fore + Distance * Distance) / (2.f * Distance);
	const float Out = FMath::Sqrt(FMath::Max(0.f, Upper * Upper - Along * Along));
	const FVector Side = (Pole - Axis * FVector::DotProduct(Pole, Axis)).GetSafeNormal();
	Elbow = Shoulder + Axis * Along + Side * Out;
	Reached = Shoulder + Axis * Distance;
}

void FHurgadorArm::HandPoints(TArray<TPair<FVector, float>>& Points) const
{
	FVector Elbow, At;
	Solve(Elbow, At);
	const FQuat Turn = FRotationMatrix::MakeFromXZ(Aim, Up).ToQuat();
	const auto Add = [&](const FVector& Local, float Radius)
	{
		Points.Emplace(At + Turn.RotateVector(Local), Radius);
	};
	// La bola de la muñeca, las uñas de los lados y el garfio
	Add(FVector::ZeroVector, 6.3f);
	for (const float Side : { -1.f, 1.f })
	{
		Add(FVector(9.f, 10.2f * Side, -1.8f), 1.6f);
		Add(FVector(14.5f, 10.6f * Side, -6.3f), 0.3f);
	}
	Add(FVector(CurlX * 0.5f, 0.f, 0.6f), 5.4f);
	for (int32 Index = 0; Index <= 12; ++Index)
	{
		const float Angle = FMath::DegreesToRadians(232.f * Index / 12.f);
		Add(FVector(CurlX + Curl * FMath::Sin(Angle), 0.f, -Curl + Curl * FMath::Cos(Angle)),
			5.2f - 4.9f * FMath::Pow(Index / 12.f, 1.5f));
	}
}

float FHurgadorArm::HandDrop() const
{
	TArray<TPair<FVector, float>> Points;
	HandPoints(Points);
	FVector Elbow, At;
	Solve(Elbow, At);
	float Drop = 0.f;
	for (const TPair<FVector, float>& Point : Points)
	{
		Drop = FMath::Max(Drop, At.Z - (Point.Key.Z - Point.Value));
	}
	return Drop;
}

FVector FHurgadorHead::NeckPoint(float T) const
{
	return FMath::Lerp(FMath::Lerp(Root, Bend, T), FMath::Lerp(Bend, At, T), T);
}

FHurgadorPose FHurgadorMind::HiddenPose()
{
	FHurgadorPose Out;
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const float Side = Index ? 1.f : -1.f;
		FHurgadorArm& Arm = Out.Arm[Index];
		Arm.Shoulder = FVector(-8.f, 31.f * Side, -232.f);
		Arm.Wrist = FVector(-12.f, 27.f * Side, -138.f);
		Arm.Pole = FVector(-1.f, 0.f, 0.f);
		Arm.Aim = FVector(0.05f, 0.f, 1.f);
		Arm.Up = FVector(-1.f, 0.f, 0.05f);
	}
	Out.Head.Root = FVector(-45.f, 0.f, -232.f);
	Out.Head.Bend = FVector(-46.f, 0.f, -170.f);
	Out.Head.At = FVector(-36.f, 0.f, -128.f);
	Out.Head.Look = FVector(0.15f, 0.f, 1.f);
	Out.Head.Up = FVector(-1.f, 0.f, 0.15f);
	return Out;
}

FHurgadorArm FHurgadorMind::Placed(int32 Index, const FSpot& Spot)
{
	const float Side = Index ? 1.f : -1.f;
	// Posado: dónde cae la muñeca mirando al frente y hacia dónde apunta el garfio
	const FVector Wrist = Index ? FVector(95.f, 102.f, 0.f) : FVector(140.f, -80.f, 0.f);
	const FVector Aim = Index ? FVector(0.85f, 0.45f, -0.38f) : FVector(1.f, -0.12f, -0.22f);
	const FRotator Turn(0.f, Spot.Angle, 0.f);

	FHurgadorArm Arm;
	Arm.Shoulder = FVector(Index ? -22.f : -12.f, 28.f * Side, -9.f);
	Arm.Wrist = Turn.RotateVector(Wrist + Wrist.GetSafeNormal() * Spot.Reach);
	Arm.Pole = Turn.RotateVector(FVector(Index ? -0.1f : 0.f, (Index ? 0.28f : 0.22f) * Side, 1.f)).GetSafeNormal();
	Arm.Aim = Turn.RotateVector(Aim).GetSafeNormal();
	Arm.Up = Turn.RotateVector(FVector(0.f, (Index ? 0.2f : 0.25f) * Side, 1.f)).GetSafeNormal();
	// A la altura justa para que lo más bajo de la mano toque el suelo
	Arm.Wrist.Z = 30.f;
	for (int32 Pass = 0; Pass < 3; ++Pass)
	{
		Arm.Wrist.Z = Arm.HandDrop() + 0.2f;
	}
	return Arm;
}

FHurgadorPose FHurgadorMind::RestPose()
{
	FHurgadorPose Out;
	Out.Arm[0] = Placed(0, FSpot());
	Out.Arm[1] = Placed(1, FSpot());
	Out.Head.Root = FVector(-45.f, 0.f, -62.f);
	Out.Head.Bend = FVector(-40.f, 0.f, 62.f);
	Out.Head.At = FVector(28.f, -4.f, 60.f);
	Out.Head.Look = FVector(0.9f, -0.12f, -0.36f).GetSafeNormal();
	Out.Head.Up = FVector::UpVector;
	Out.Head.Gape = 14.f;
	return Out;
}

FHurgadorMind::FHurgadorMind()
{
	Pose = HiddenPose();
}

void FHurgadorMind::SetState(EHurgadorState NewState)
{
	State = NewState;
	Time = 0.f;
}

bool FHurgadorMind::IsHandLifted(int32 Index) const
{
	if (State != EHurgadorState::Probing)
	{
		return false;
	}
	const float Cycle = Time - TapPeriod * (0.35f + 0.5f * Index);
	return Cycle >= 0.f && FMath::Fmod(Cycle, TapPeriod) < TapTime;
}

FHurgadorPose FHurgadorMind::Emerge(float Elapsed) const
{
	const FHurgadorPose Below = HiddenPose(), Above = UpPose(), Rest = RestPose();
	FHurgadorPose Out;
	// Primero los brazos, uno detrás de otro; la cabeza, después
	for (int32 Index = 0; Index < 2; ++Index)
	{
		Out.Arm[Index] = Through(Below.Arm[Index], Above.Arm[Index], Rest.Arm[Index], (Elapsed - 0.25f * Index) / 1.45f);
	}
	Out.Head = Through(Below.Head, Above.Head, Rest.Head, (Elapsed - 0.7f) / (EmergeTime - 0.7f));
	return Out;
}

FHurgadorPose FHurgadorMind::Probe(float DeltaSeconds)
{
	FHurgadorPose Out = RestPose();

	// La cabeza barre el suelo hacia donde nota la piel y baja a olerlo
	const float Wake = Ease(Time / 0.8f);
	const float Sweep = Yaw + Wake * (7.f * FMath::Sin(Time * 1.15f) + 3.f * FMath::Sin(Time * 2.7f));
	const float Sniff = Wake * FMath::Pow(FMath::Max(0.f, FMath::Sin(Time * 2.2f)), 3.f);

	for (int32 Index = 0; Index < 2; ++Index)
	{
		const float Cycle = Time - TapPeriod * (0.35f + 0.5f * Index);
		if (Cycle < 0.f)
		{
			Out.Arm[Index] = Placed(Index, To[Index]);
			continue;
		}
		const int32 Number = 1 + FMath::FloorToInt32(Cycle / TapPeriod);
		if (Number != Step[Index])
		{
			// Elige sitio nuevo al levantarla; mientras está posada no se mueve
			Step[Index] = Number;
			From[Index] = To[Index];
			const float Seed = Number * 2.399f + Index * 1.7f;
			To[Index].Angle = Yaw * HandsFollow + 7.f * FMath::Sin(Seed);
			To[Index].Reach = 12.f * FMath::Sin(Seed * 1.9f);
		}
		const float Part = FMath::Fmod(Cycle, TapPeriod) / TapTime;
		if (Part >= 1.f)
		{
			Out.Arm[Index] = Placed(Index, To[Index]);
			continue;
		}
		// Sube enseguida, va por el aire y cae de golpe
		const float Across = Ease((Part - 0.12f) / 0.76f);
		const FSpot Between = { FMath::Lerp(From[Index].Angle, To[Index].Angle, Across),
			FMath::Lerp(From[Index].Reach, To[Index].Reach, Across) };
		Out.Arm[Index] = Placed(Index, Between);
		Out.Arm[Index].Wrist.Z += TapHeight * FMath::Sin(PI * FMath::Pow(Part, 0.8f));
	}

	// El brazo hacia el que gira la cabeza aparta el codo para dejarle sitio
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const float Side = Index ? 1.f : -1.f;
		const float Room = Ease(Side * Sweep / 30.f);
		Out.Arm[Index].Shoulder += FVector(-6.f, 0.f, 18.f) * Room;
		Out.Arm[Index].Pole = (Out.Arm[Index].Pole + FVector(0.f, 1.2f * Side, 0.15f) * Room).GetSafeNormal();
	}

	const float Quiver = Sniff * FMath::Sin(Time * 31.f);
	const FRotator Turn(0.f, Sweep, 0.f);
	const auto Around = [&](const FVector& Point)
	{
		return Out.Head.Root + Turn.RotateVector(Point - Out.Head.Root);
	};
	Out.Head.Bend = Around(Out.Head.Bend);
	Out.Head.At = Around(Out.Head.At + FVector(4.f * Sniff, 0.8f * Quiver, -8.f * Sniff));
	Out.Head.Look = Turn.RotateVector(Out.Head.Look + FVector(0.f, 0.02f * Quiver, -0.03f * Sniff)).GetSafeNormal();
	// Al bajar a oler cierra la boca: la mandíbula no toca el suelo
	Out.Head.Gape = 14.f + Wake * 5.f * FMath::Sin(Time * 3.1f) - 9.f * Sniff + 2.f * Quiver;
	return Out;
}

void FHurgadorMind::Tick(float DeltaSeconds, bool bSensed, const FVector& Target)
{
	Time += DeltaSeconds;
	Lost = bSensed ? 0.f : Lost + DeltaSeconds;
	const float Wanted = bSensed
		? FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Target.Y, Target.X)), -MaxYaw, MaxYaw) : Yaw;

	switch (State)
	{
	case EHurgadorState::Hidden:
		Shake = 0.f;
		Pose = HiddenPose();
		if (bSensed)
		{
			SetState(EHurgadorState::Tremor);
		}
		break;

	case EHurgadorState::Tremor:
		Shake = Ease(Time / TremorTime);
		if (!bSensed && Lost > 0.4f)
		{
			SetState(EHurgadorState::Hidden);
		}
		else if (Time >= TremorTime)
		{
			SetState(EHurgadorState::Emerging);
		}
		break;

	case EHurgadorState::Emerging:
		Shake = 1.f - Ease(Time / EmergeTime);
		Pose = Emerge(Time);
		if (Time >= EmergeTime)
		{
			Yaw = 0.f;
			for (int32 Index = 0; Index < 2; ++Index)
			{
				From[Index] = To[Index] = FSpot();
				Step[Index] = 0;
			}
			SetState(EHurgadorState::Probing);
		}
		break;

	case EHurgadorState::Probing:
		Shake = 0.f;
		Yaw = FMath::FInterpTo(Yaw, Wanted, DeltaSeconds, 2.2f);
		Pose = Probe(DeltaSeconds);
		if (Lost >= Patience)
		{
			LeftFrom = Pose;
			SetState(EHurgadorState::Retreating);
		}
		break;

	case EHurgadorState::Retreating:
	{
		Shake = 0.45f * FMath::Sin(PI * FMath::Clamp(Time / RetreatTime, 0.f, 1.f));
		// El mismo camino que al salir, hacia atrás y desde donde estuviera; la cabeza se esconde antes
		const FHurgadorPose Below = HiddenPose(), Above = UpPose();
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const float Progress = 1.f - FMath::Clamp((Time - 0.3f - 0.15f * Index) / (RetreatTime - 0.45f), 0.f, 1.f);
			Pose.Arm[Index] = Through(Below.Arm[Index], Above.Arm[Index], LeftFrom.Arm[Index], Progress);
		}
		const float Progress = 1.f - FMath::Clamp(Time / (RetreatTime - 0.4f), 0.f, 1.f);
		Pose.Head = Through(Below.Head, Above.Head, LeftFrom.Head, Progress);
		if (Time >= RetreatTime)
		{
			Pose = Below;
			SetState(EHurgadorState::Hidden);
		}
		break;
	}
	}
}
