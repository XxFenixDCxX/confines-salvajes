// Confines Salvajes

#include "Hurgador/HurgadorPose.h"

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

	FHurgadorPose Mix(const FHurgadorPose& A, const FHurgadorPose& B, float T)
	{
		FHurgadorPose Out;
		Out.Arm[0] = Mix(A.Arm[0], B.Arm[0], T);
		Out.Arm[1] = Mix(A.Arm[1], B.Arm[1], T);
		Out.Head = Mix(A.Head, B.Head, T);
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
	const float X = FMath::Cos(T) * HurgadorShape::Length * 0.5f;
	const float Y = -FMath::Sin(T) * FMath::Sin(T * 0.5f) * (HurgadorShape::Width * 0.5f) / 0.7698f;
	return FVector(X * Scale, Y * Scale, 0.f);
}

FVector2D HurgadorShape::Around(float T, float Beyond)
{
	const FVector2D Tangent(Teardrop(T + 0.01f) - Teardrop(T - 0.01f));
	const FVector2D At(Teardrop(T));
	// En la punta no hay tangente: sale hacia delante
	FVector2D Normal = FMath::IsNearlyZero(FMath::Fmod(T, 2.f * PI), 0.001f) ? FVector2D(1.f, 0.f) : FVector2D(Tangent.Y, -Tangent.X).GetSafeNormal();
	if (FVector2D::DotProduct(Normal, At) < 0.f)
	{
		Normal = -Normal;
	}
	return At + Normal * Beyond;
}

float HurgadorShape::Outside(const FVector2D& Point)
{
	constexpr int32 Count = 96;
	float Closest = TNumericLimits<float>::Max();
	bool bInside = false;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector2D From(Teardrop(2.f * PI * Index / Count)), To(Teardrop(2.f * PI * ((Index + 1) % Count) / Count));
		Closest = FMath::Min(Closest, static_cast<float>(FVector2D::Distance(Point, FMath::ClosestPointOnSegment2D(Point, From, To))));
		if ((From.Y > Point.Y) != (To.Y > Point.Y) && Point.X < From.X + (To.X - From.X) * (Point.Y - From.Y) / (To.Y - From.Y))
		{
			bInside = !bInside;
		}
	}
	return bInside ? -Closest : Closest;
}

void FHurgadorArm::Solve(FVector& Elbow, FVector& Reached) const
{
	const FVector Line = Wrist - Shoulder;
	const float Distance = FMath::Clamp(Line.Size(), FMath::Abs(HurgadorShape::Upper - HurgadorShape::Fore) + 1.f, HurgadorShape::Upper + HurgadorShape::Fore - 0.1f);
	const FVector Axis = Line.GetSafeNormal();
	const float Along = (HurgadorShape::Upper * HurgadorShape::Upper - HurgadorShape::Fore * HurgadorShape::Fore + Distance * Distance) / (2.f * Distance);
	const float Out = FMath::Sqrt(FMath::Max(0.f, HurgadorShape::Upper * HurgadorShape::Upper - Along * Along));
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
	Add(FVector(HurgadorShape::CurlX * 0.5f, 0.f, 0.6f), 5.4f);
	for (int32 Index = 0; Index <= 12; ++Index)
	{
		const float Angle = FMath::DegreesToRadians(232.f * Index / 12.f);
		Add(FVector(HurgadorShape::CurlX + HurgadorShape::Curl * FMath::Sin(Angle), 0.f, -HurgadorShape::Curl + HurgadorShape::Curl * FMath::Cos(Angle)),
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
	const float Cycle = ProbeClock - TapPeriod * (0.35f + 0.5f * Index);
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
	const float Wake = Ease(ProbeClock / 0.8f);
	const float Sweep = Yaw + Wake * (7.f * FMath::Sin(ProbeClock * 1.15f) + 3.f * FMath::Sin(ProbeClock * 2.7f));
	const float Sniff = Wake * FMath::Pow(FMath::Max(0.f, FMath::Sin(ProbeClock * 2.2f)), 3.f);

	for (int32 Index = 0; Index < 2; ++Index)
	{
		const float Cycle = ProbeClock - TapPeriod * (0.35f + 0.5f * Index);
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

	const float Quiver = Sniff * FMath::Sin(ProbeClock * 31.f);
	const FRotator Turn(0.f, Sweep, 0.f);
	const auto Around = [&](const FVector& Point)
	{
		return Out.Head.Root + Turn.RotateVector(Point - Out.Head.Root);
	};
	Out.Head.Bend = Around(Out.Head.Bend);
	Out.Head.At = Around(Out.Head.At + FVector(4.f * Sniff, 0.8f * Quiver, -8.f * Sniff));
	Out.Head.Look = Turn.RotateVector(Out.Head.Look + FVector(0.f, 0.02f * Quiver, -0.03f * Sniff)).GetSafeNormal();
	// Al bajar a oler cierra la boca: la mandíbula no toca el suelo
	Out.Head.Gape = 14.f + Wake * 5.f * FMath::Sin(ProbeClock * 3.1f) - 9.f * Sniff + 2.f * Quiver;
	return Out;
}

bool FHurgadorMind::CanReach(const FVector& Target)
{
	const float Distance = Target.Size2D();
	return Distance >= NearReach && Distance <= FarReach
		&& FMath::Abs(FMath::RadiansToDegrees(FMath::Atan2(Target.Y, Target.X))) <= ReachArc;
}

FHurgadorArm FHurgadorMind::StrikeArm(int32 Index, const FVector& Target)
{
	const float Side = Index ? 1.f : -1.f;
	FHurgadorArm Arm;
	// El hombro se lanza detrás de la mano
	Arm.Shoulder = FVector(14.f, 26.f * Side, 16.f);
	const FVector Along = (Target - Arm.Shoulder).GetSafeNormal2D();
	const FVector Right(-Along.Y, Along.X, 0.f);
	// El garfio tumbado, con el lomo hacia fuera: se cierra hacia dentro alrededor del tobillo
	Arm.Aim = Along;
	Arm.Up = Right * Side;
	Arm.Wrist = FVector(Target.X, Target.Y, AnkleHeight) - Along * HurgadorShape::CurlX + Arm.Up * HurgadorShape::Curl;
	Arm.Pole = FVector(0.f, 0.3f * Side, 1.f).GetSafeNormal();
	return Arm;
}

FVector FHurgadorMind::HookCentre(const FHurgadorArm& Arm)
{
	FVector Elbow, Wrist;
	Arm.Solve(Elbow, Wrist);
	return Wrist + FRotationMatrix::MakeFromXZ(Arm.Aim, Arm.Up).ToQuat().RotateVector(FVector(HurgadorShape::CurlX, 0.f, -HurgadorShape::Curl));
}

FHurgadorPose FHurgadorMind::WoundPose() const
{
	const float Side = Striker ? 1.f : -1.f;
	FHurgadorPose Out = RestPose();
	// La otra mano, posada en su sitio
	Out.Arm[1 - Striker] = Placed(1 - Striker, To[1 - Striker]);
	const FVector Along = AimAt.GetSafeNormal2D();
	FHurgadorArm& Arm = Out.Arm[Striker];
	Arm.Shoulder = FVector(-14.f, 30.f * Side, 4.f);
	// Muy en alto y abierto, con el garfio bien a la vista
	Arm.Wrist = Arm.Shoulder + Along * 45.f + FVector(0.f, 62.f * Side, 165.f);
	Arm.Pole = FVector(-1.f, 0.5f * Side, 0.1f).GetSafeNormal();
	Arm.Aim = (Along * 0.75f + FVector(0.f, 0.f, 0.65f)).GetSafeNormal();
	Arm.Up = FVector(-Along.Y * Side * 0.4f - Along.X * 0.5f, Along.X * Side * 0.4f - Along.Y * 0.5f, 0.75f).GetSafeNormal();

	// La cabeza se echa atrás, se aparta del brazo y mira fijo
	const FRotator Facing(0.f, FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(AimAt.Y, AimAt.X)) * 0.4f, -15.f, 15.f), 0.f);
	const auto Around = [&](const FVector& Point)
	{
		return Out.Head.Root + Facing.RotateVector(Point - Out.Head.Root);
	};
	Out.Head.Bend = Around(Out.Head.Bend + FVector(-8.f, 0.f, 6.f));
	Out.Head.At = Around(Out.Head.At + FVector(-14.f, -8.f * Side, 12.f));
	Out.Head.Look = Facing.RotateVector(FVector(0.92f, 0.f, -0.38f)).GetSafeNormal();
	Out.Head.Gape = 28.f;
	return Out;
}

FHurgadorPose FHurgadorMind::StruckPose() const
{
	FHurgadorPose Out = WoundPose();
	Out.Arm[Striker] = StrikeArm(Striker, AimAt);
	const FVector Along = AimAt.GetSafeNormal2D();
	Out.Head.At += Along * 22.f - FVector(0.f, 0.f, 10.f);
	Out.Head.Bend += Along * 8.f;
	Out.Head.Gape = 9.f;
	return Out;
}

void FHurgadorMind::Seize()
{
	if (State == EHurgadorState::Recovering && Time <= 0.f)
	{
		SeizedAt = GetHook();
		LeftFrom = Pose;
		Hits = 0;
		Flinch = 0.f;
		SetState(EHurgadorState::Dragging);
	}
	Pulled = 0;
}

void FHurgadorMind::Hit(int32 Count)
{
	if (State != EHurgadorState::Dragging || Time > DragTime)
	{
		return;
	}
	Hits += Count;
	Flinch = 1.f;
	if (Hits >= HitsToRelease)
	{
		LeftFrom = Pose;
		SetState(EHurgadorState::Releasing);
	}
}

float FHurgadorMind::GetGrip() const
{
	return State == EHurgadorState::Dragging ? Ease(Time / 0.15f)
		: State == EHurgadorState::Releasing ? 1.f - Ease(Time / 0.15f) : 0.f;
}

FHurgadorPose FHurgadorMind::DraggingPose(const FVector& Ring, float Pull, float Elapsed) const
{
	const float Side = Striker ? 1.f : -1.f;
	FHurgadorPose Out = StruckPose();
	const FHurgadorArm Cast = StrikeArm(Striker, AimAt);
	FHurgadorArm& Arm = Out.Arm[Striker];
	// El hombro se mete en la madriguera y el codo sale hacia fuera para dejar sitio
	Arm.Shoulder = FMath::Lerp(Cast.Shoulder, FVector(-34.f, 34.f * Side, 10.f), Pull);
	Arm.Wrist = FVector(Ring.X, Ring.Y, Ring.Z) - Cast.Aim * HurgadorShape::CurlX + Cast.Up * HurgadorShape::Curl;
	Arm.Pole = Direction(Cast.Pole, FVector(-0.15f, 0.75f * Side, 0.7f), Pull);

	// La cabeza se retira según llega la presa, y se relame
	const FHurgadorPose Wound = WoundPose();
	Out.Head = Mix(Out.Head, Wound.Head, Ease(Elapsed / 0.9f));
	// y se encabrita para que la pierna le pase por debajo
	Out.Head.At += FVector(-16.f * Pull, -16.f * Side * Pull, 30.f * Pull);
	Out.Head.Gape = 18.f + 11.f * FMath::Sin(Elapsed * 9.f);
	return Out;
}

void FHurgadorMind::Drag()
{
	const FVector Bearing = SeizedAt.GetSafeNormal2D();
	const float Start = SeizedAt.Size2D();
	const float End = FMath::Min(MouthReach, Start - 30.f);
	// A tirones: avanza, se para a coger fuerza y vuelve a tirar
	const float Part = FMath::Clamp((Time - DragFrom) / (DragTime - DragFrom), 0.f, 1.f);
	const float Tugged = Part - 0.85f * FMath::Sin(2.f * PI * Tugs * Part) / (2.f * PI * Tugs);
	// El tirón, cuando más deprisa la arrastra
	if (Pulled < Tugs && Part >= (Pulled + 0.5f) / Tugs)
	{
		++Pulled;
		bTugged = true;
	}
	const float Down = Ease((Time - DragTime) / SwallowTime);
	// Ya en la boca, un último tirón la mete hasta el fondo, cada vez más abajo
	const float Gulp = FMath::Clamp((Time - DragTime) / SwallowTime, 0.f, 1.f);
	const float Distance = FMath::Lerp(FMath::Lerp(Start, End, Tugged), -45.f, Down);

	// Al pasar por encima del aro el garfio se levanta
	float Edge = 0.f, Best = -2.f;
	for (int32 Index = 0; Index < 90; ++Index)
	{
		const FVector Point = HurgadorShape::Teardrop(2.f * PI * Index / 90.f);
		const float Match = FVector::DotProduct(Point.GetSafeNormal2D(), Bearing);
		if (Match > Best)
		{
			Best = Match;
			Edge = Point.Size2D();
		}
	}
	const float Over = Ease(1.f - (Distance - Edge - 14.f) / 30.f);
	const float Jolt = Flinch * FMath::Sin(Flinch * 14.f);
	FVector Ring = Bearing * (Distance + 7.f * Jolt);
	Ring.Z = AnkleHeight + 17.f * Over - 150.f * Gulp * Gulp + 4.f * FMath::Abs(Jolt);

	const float Pull = FMath::Clamp((Start - Distance) / FMath::Max(Start - End, 1.f), 0.f, 1.f);
	const FHurgadorPose Goal = DraggingPose(Ring, Pull, Time);
	const float Settle = Ease(Time / DragFrom);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		Pose.Arm[Index] = Mix(LeftFrom.Arm[Index], Goal.Arm[Index], Index == Striker ? 1.f : Settle);
	}
	Pose.Head = Mix(LeftFrom.Head, Goal.Head, Settle);
	Pose.Head.At += FVector(-5.f, 0.f, 4.f) * Flinch;
	if (Down > 0.f)
	{
		// Se hunde detrás de ella
		const FHurgadorPose Below = HiddenPose();
		const float After = Ease((Time - DragTime - 0.3f) / (SwallowTime - 0.3f));
		// La otra mano sale del suelo por arriba y entra por la boca, como al retirarse
		const int32 Free = 1 - Striker;
		Pose.Arm[Free] = Through(Below.Arm[Free], UpPose().Arm[Free], Pose.Arm[Free], 1.f - After);
		Pose.Head = Mix(Pose.Head, Below.Head, After);
	}
}

void FHurgadorMind::BeginStrike(const FVector& Target)
{
	LeftFrom = Pose;
	AimAt = FVector(Target.X, Target.Y, 0.f);
	Striker = AimAt.Y > 0.f ? 1 : 0;
	SetState(EHurgadorState::Winding);
}

FHurgadorPose FHurgadorMind::ThrashPose(float Elapsed, float Amp)
{
	const FHurgadorPose Above = UpPose();
	FHurgadorPose Out = Above;
	const float Beat = Elapsed * 9.f;
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const float Side = Index ? 1.f : -1.f;
		const float Phase = Index * 2.7f;
		FHurgadorArm& Arm = Out.Arm[Index];
		// Se sacuden hacia los surcos (+X), lejos de quien esté a los lados
		const FVector Flail(50.f + 55.f * FMath::Sin(Beat + Phase), Side * (68.f + 40.f * FMath::Cos(Beat * 0.8f + Phase)), 88.f + 48.f * FMath::Sin(Beat * 1.3f + Phase + 1.f));
		Arm.Wrist = FMath::Lerp(Above.Arm[Index].Wrist, Flail, Amp);
		const FVector Aim = FVector(0.65f + 0.35f * FMath::Sin(Beat + Phase), Side * 0.5f * FMath::Cos(Beat * 0.8f + Phase), 0.7f).GetSafeNormal();
		Arm.Aim = Direction(Above.Arm[Index].Aim, Aim, Amp);
		const FVector Z = FVector::UpVector;
		Arm.Up = Direction(Above.Arm[Index].Up, (Z - Aim * FVector::DotProduct(Z, Aim)).GetSafeNormal(), Amp);
		Arm.Pole = Direction(Above.Arm[Index].Pole, FVector(-1.f, 0.3f * Side, 0.2f), Amp);
	}
	FHurgadorHead& Head = Out.Head;
	const FVector At(18.f + 28.f * FMath::Sin(Beat * 0.9f), 38.f * FMath::Sin(Beat * 0.7f + 1.f), 78.f + 18.f * FMath::Cos(Beat * 1.1f));
	Head.At = FMath::Lerp(Above.Head.At, At, Amp);
	const FVector Look = FVector(0.55f + 0.3f * FMath::Sin(Beat * 0.9f), 0.6f * FMath::Sin(Beat * 0.7f + 1.f), 0.8f).GetSafeNormal();
	Head.Look = Direction(Above.Head.Look, Look, Amp);
	const FVector Rear = FVector(-0.6f, 0.f, 0.8f);
	Head.Up = Direction(Above.Head.Up, (Rear - Look * FVector::DotProduct(Rear, Look)).GetSafeNormal(), Amp);
	Head.Gape = FMath::Lerp(Above.Head.Gape, 40.f + 10.f * FMath::Sin(Beat * 2.f), Amp);
	return Out;
}

FHurgadorPose FHurgadorMind::DeadPose()
{
	FHurgadorPose Out;
	// Los brazos tendidos sobre la tierra, uno más allá que el otro
	Out.Arm[0] = Placed(0, FSpot{ -8.f, 26.f });
	Out.Arm[1] = Placed(1, FSpot{ 12.f, -6.f });
	// Con los codos caídos hacia fuera, no en alto
	Out.Arm[0].Pole = FVector(-0.2f, -1.f, 0.15f).GetSafeNormal();
	Out.Arm[1].Pole = FVector(-0.2f, 1.f, 0.15f).GetSafeNormal();
	// La cabeza cae hacia los surcos, por encima del aro, con la boca abierta
	Out.Head.Root = FVector(-45.f, 0.f, -62.f);
	Out.Head.Bend = FVector(40.f, 0.f, 46.f);
	Out.Head.At = FVector(104.f, 6.f, 20.f);
	Out.Head.Look = FVector(0.97f, 0.06f, -0.22f).GetSafeNormal();
	Out.Head.Up = FVector::UpVector;
	Out.Head.Gape = 32.f;
	return Out;
}

FHurgadorPose FHurgadorMind::BurnPose(float Elapsed) const
{
	const FHurgadorPose Below = HiddenPose();
	// Callado mientras el fuego prende; después sale de golpe
	const float Out = (Elapsed - BurnSilence) / (BurnBurst - BurnSilence);
	const float Amp = Elapsed < BurnThrash ? Ease((Elapsed - BurnSilence) / 0.6f) : 1.f - Ease((Elapsed - BurnThrash) / (BurnCollapse - BurnThrash));
	const FHurgadorPose Thrash = ThrashPose(Elapsed, Amp);
	FHurgadorPose Shown = Out <= 0.f ? Below : Through(Below, UpPose(), Thrash, Out);
	if (Elapsed > BurnThrash)
	{
		Shown = Mix(Thrash, DeadPose(), Ease((Elapsed - BurnThrash) / (BurnCollapse - BurnThrash)));
	}
	// Antes de salir se estremece por dentro
	if (Elapsed < BurnSilence)
	{
		Shown.Head.At += FVector(0.f, 0.6f * FMath::Sin(Elapsed * 60.f), 0.f) * Ease(Elapsed);
	}
	return Shown;
}

float FHurgadorMind::GetFire() const
{
	if (State == EHurgadorState::Burning)
	{
		return Ease((Time - BurnSilence) / (BurnBurst - BurnSilence)) * (1.f - Ease((Time - BurnThrash) / (BurnOut - BurnThrash)));
	}
	return 0.f;
}

float FHurgadorMind::GetInnerGlow() const
{
	if (State == EHurgadorState::Burning)
	{
		return Time < BurnBurst ? FMath::Lerp(0.f, 0.65f, Ease(Time / BurnSilence)) + 0.35f * Ease((Time - BurnSilence) / (BurnBurst - BurnSilence))
			: 1.f - Ease((Time - BurnThrash) / (BurnOut - BurnThrash));
	}
	return 0.f;
}

float FHurgadorMind::GetSmoke() const
{
	if (State == EHurgadorState::Burning)
	{
		return Time < BurnSilence ? 0.45f * Ease(Time / BurnSilence) : FMath::Lerp(0.45f, 1.f, Ease((Time - BurnSilence) / 0.8f))
			* (1.f - 0.75f * Ease((Time - BurnThrash) / (BurnOut - BurnThrash)));
	}
	return State == EHurgadorState::Burnt ? 0.25f : 0.f;
}

float FHurgadorMind::GetChar() const
{
	if (State == EHurgadorState::Burning)
	{
		return Ease((Time - BurnSilence) / (BurnCollapse - BurnSilence));
	}
	return State == EHurgadorState::Burnt ? 1.f : 0.f;
}

void FHurgadorMind::Tick(float DeltaSeconds, bool bSensed, const FVector& Target)
{
	Time += DeltaSeconds;
	bStruck = false;
	bSwallowed = false;
	bTugged = false;
	Flinch = FMath::Max(Flinch - DeltaSeconds * 3.f, 0.f);
	DeafFor = FMath::Max(DeafFor - (bHeld ? 0.f : DeltaSeconds), 0.f);
	bSensed &= DeafFor <= 0.f && !bAlight;
	Lost = bSensed ? 0.f : Lost + DeltaSeconds;
	const float Wanted = bSensed
		? FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Target.Y, Target.X)), -MaxYaw, MaxYaw) : Yaw;

	switch (State)
	{
	case EHurgadorState::Hidden:
		Shake = 0.f;
		Pose = HiddenPose();
		if (bAlight)
		{
			SetState(EHurgadorState::Burning);
		}
		else if (bSensed)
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
			ProbeClock = 0.f;
			SinceStrike = StrikePause - 0.4f;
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
		ProbeClock += DeltaSeconds;
		SinceStrike += DeltaSeconds;
		Pose = Probe(DeltaSeconds);
		if (Lost >= Patience)
		{
			LeftFrom = Pose;
			SetState(EHurgadorState::Retreating);
		}
		else if (bSensed && SinceStrike >= StrikePause && CanReach(Target))
		{
			BeginStrike(Target);
		}
		break;

	case EHurgadorState::Winding:
	{
		Shake = 0.f;
		if (bSensed && Time <= AimLock && CanReach(Target))
		{
			AimAt = FVector(Target.X, Target.Y, 0.f);
		}
		// Sube el brazo y lo sostiene temblando
		const FHurgadorPose Wound = WoundPose();
		const float Up = Ease(Time / 0.45f);
		for (int32 Index = 0; Index < 2; ++Index)
		{
			Pose.Arm[Index] = Mix(LeftFrom.Arm[Index], Wound.Arm[Index], Up);
		}
		Pose.Head = Mix(LeftFrom.Head, Wound.Head, Up);
		// Sube por fuera, sin recogerse contra la cabeza
		Pose.Arm[Striker].Wrist += FVector(0.f, (Striker ? 70.f : -70.f), 30.f) * FMath::Sin(PI * Up);
		Pose.Arm[Striker].Wrist.Z += 1.8f * Up * FMath::Sin(Time * 47.f);
		if (Time >= WindTime)
		{
			LeftFrom = Pose;
			SetState(EHurgadorState::Striking);
		}
		break;
	}

	case EHurgadorState::Striking:
	{
		const float Part = FMath::Clamp(Time / StrikeTime, 0.f, 1.f);
		// Sale cada vez más deprisa y abriéndose: llega de lado
		const float Fly = FMath::Pow(Part, 1.6f);
		const FHurgadorPose Down = StruckPose();
		for (int32 Index = 0; Index < 2; ++Index)
		{
			Pose.Arm[Index] = Mix(LeftFrom.Arm[Index], Down.Arm[Index], Fly);
		}
		Pose.Arm[Striker].Wrist.Y += (Striker ? 34.f : -34.f) * FMath::Sin(PI * Fly);
		Pose.Head = Mix(LeftFrom.Head, Down.Head, Fly);
		if (Part >= 1.f)
		{
			bStruck = true;
			LeftFrom = Pose;
			ProbeClock = 0.f;
			for (int32 Index = 0; Index < 2; ++Index)
			{
				From[Index] = To[Index];
				Step[Index] = 0;
			}
			SetState(EHurgadorState::Recovering);
		}
		break;
	}

	case EHurgadorState::Recovering:
	{
		Shake = 0.f;
		// Un instante clavado y vuelve por el aire a su sitio
		const float Back = Ease((Time - 0.2f) / (RecoverTime - 0.2f));
		const FHurgadorPose Home = Probe(0.f);
		for (int32 Index = 0; Index < 2; ++Index)
		{
			Pose.Arm[Index] = Mix(LeftFrom.Arm[Index], Home.Arm[Index], Back);
		}
		Pose.Arm[Striker].Wrist.Z += 45.f * FMath::Sin(PI * Back);
		Pose.Head = Mix(LeftFrom.Head, Home.Head, Back);
		if (Time >= RecoverTime)
		{
			SinceStrike = 0.f;
			SetState(EHurgadorState::Probing);
		}
		break;
	}

	case EHurgadorState::Dragging:
		Shake = 0.15f;
		Drag();
		if (Time >= DragTime + SwallowTime)
		{
			bSwallowed = true;
			Pose = HiddenPose();
			DeafFor = DeafTime;
			bWounded = false;
			SetState(EHurgadorState::Hidden);
		}
		break;

	case EHurgadorState::Releasing:
	{
		Shake = 0.f;
		const float Side = Striker ? 1.f : -1.f;
		FHurgadorPose Recoil = WoundPose();
		// Primero se desengancha de lado y después se aparta por lo alto
		const float Open = Ease(Time / 0.25f);
		const float Away = Ease((Time - 0.2f) / (ReleaseTime - 0.2f));
		FHurgadorArm Unhooked = LeftFrom.Arm[Striker];
		Unhooked.Wrist += Unhooked.Up * 24.f + FVector(0.f, 0.f, 12.f);
		Pose.Arm[Striker] = Mix(Mix(LeftFrom.Arm[Striker], Unhooked, Open), Recoil.Arm[Striker], Away);
		Pose.Arm[1 - Striker] = Mix(LeftFrom.Arm[1 - Striker], Recoil.Arm[1 - Striker], Away);
		Recoil.Head.Gape = 34.f;
		Pose.Head = Mix(LeftFrom.Head, Recoil.Head, Ease(Time / 0.3f));
		if (Time >= ReleaseTime)
		{
			LeftFrom = Pose;
			// Los doce segundos cuentan desde que está escondido
			DeafFor = WoundedTime + RetreatTime;
			bWounded = true;
			SetState(EHurgadorState::Retreating);
		}
		break;
	}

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

	case EHurgadorState::Burning:
		Pose = BurnPose(Time);
		// Antes de reventar solo se oye un hervor; al salir la tierra se sacude entera
		Shake = Time < BurnSilence ? 0.25f * Ease(Time / BurnSilence)
			: Time < BurnThrash ? FMath::Lerp(0.5f, 1.f, Ease((Time - BurnSilence) / (BurnBurst - BurnSilence))) * (0.85f + 0.15f * FMath::Sin(Time * 21.f))
			: 1.f - Ease((Time - BurnThrash) / (BurnCollapse - BurnThrash));
		if (Time >= BurnCollapse)
		{
			Shake = 0.f;
			Pose = DeadPose();
			SetState(EHurgadorState::Burnt);
		}
		break;

	case EHurgadorState::Burnt:
		Shake = 0.f;
		Pose = DeadPose();
		break;
	}
}