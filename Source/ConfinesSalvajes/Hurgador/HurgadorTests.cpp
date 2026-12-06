// Confines Salvajes

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/CSNoise.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Hurgador/CSHurgador.h"
#include "Hurgador/HurgadorPose.h"

namespace
{
	/** Distancia al contorno de la lágrima: negativa por dentro */
	float OutsideDen(const FVector& Point)
	{
		static const TArray<FVector2D> Outline = []
		{
			TArray<FVector2D> Out;
			for (int32 Index = 0; Index < 180; ++Index)
			{
				Out.Add(FVector2D(HurgadorShape::Teardrop(2.f * PI * Index / 180.f)));
			}
			return Out;
		}();
		const FVector2D At(Point);
		float Nearest = BIG_NUMBER;
		bool bInside = false;
		for (int32 Index = 0, Last = Outline.Num() - 1; Index < Outline.Num(); Last = Index++)
		{
			const FVector2D& A = Outline[Index];
			const FVector2D& B = Outline[Last];
			Nearest = FMath::Min(Nearest, FVector2D::Distance(At, FMath::ClosestPointOnSegment2D(At, A, B)));
			if ((A.Y > At.Y) != (B.Y > At.Y) && At.X < (B.X - A.X) * (At.Y - A.Y) / (B.Y - A.Y) + A.X)
			{
				bInside = !bInside;
			}
		}
		return bInside ? -Nearest : Nearest;
	}

	/** Cuánto levanta el aro: en la punta se abre para dejar entrar los surcos (como en el modelo) */
	float RimAbove(const FVector& Point)
	{
		const float Notch = Point.X > 55.f ? FMath::Max(0.f, 1.f - FMath::Abs(Point.Y) / 34.f) : 0.f;
		return HurgadorShape::RimHeight * (1.f - 0.8f * Notch);
	}

	/** Todo el bulto del Hurgador como bolas: centro y radio */
	void Bulk(const FHurgadorPose& Pose, TArray<TPair<FVector, float>>& Out, TArray<TPair<FVector, float>>& Skull,
		TArray<TPair<FVector, float>> Limbs[2])
	{
		for (int32 Index = 0; Index < 2; ++Index)
		{
			FVector Elbow, Wrist;
			Pose.Arm[Index].Solve(Elbow, Wrist);
			for (int32 Step = 0; Step <= 12; ++Step)
			{
				Limbs[Index].Emplace(FMath::Lerp(Pose.Arm[Index].Shoulder, Elbow, Step / 12.f), 8.5f);
				Limbs[Index].Emplace(FMath::Lerp(Elbow, Wrist, Step / 12.f), 6.f);
			}
			Pose.Arm[Index].HandPoints(Limbs[Index]);
			Out.Append(Limbs[Index]);
		}
		for (int32 Step = 0; Step <= 16; ++Step)
		{
			Skull.Emplace(Pose.Head.NeckPoint(Step / 16.f), 13.f);
		}
		const FQuat Face = FRotationMatrix::MakeFromXZ(Pose.Head.Look, Pose.Head.Up).ToQuat();
		const FQuat Jaw = Face * FQuat(FVector::RightVector, FMath::DegreesToRadians(Pose.Head.Gape));
		for (const FVector2D& Station : { FVector2D(10, 15), FVector2D(25, 15), FVector2D(40, 10), FVector2D(55, 7), FVector2D(72, 6) })
		{
			Skull.Emplace(Pose.Head.At + Face.RotateVector(FVector(Station.X, 0.f, 1.f)), Station.Y);
		}
		for (const float Along : { 14.f, 30.f, 45.f })
		{
			Skull.Emplace(Pose.Head.At + Face.RotateVector(HurgadorShape::JawAt) + Jaw.RotateVector(FVector(Along, 0.f, -3.f)), 5.f);
		}
		Out.Append(Skull);
	}

	/** Lo peor visto en una serie de fotogramas */
	struct FWorst
	{
		float Rim = 0.f, Ground = 0.f, Clash = 0.f, Slide = 0.f, Jump = 0.f;
		FString RimAt, GroundAt, ClashAt, JumpAt;

		void Look(const FHurgadorPose& Pose, const FString& When)
		{
			TArray<TPair<FVector, float>> All, Skull, Limbs[2];
			Bulk(Pose, All, Skull, Limbs);
			for (const auto& Ball : All)
			{
				const float Out = OutsideDen(Ball.Key);
				const float Bottom = Ball.Key.Z - Ball.Value;
				if (Ball.Key.Z + Ball.Value < 0.f)
				{
					continue;
				}
				// Contra lo que levanta el aro
				if (Out > -HurgadorShape::RimInner - Ball.Value * 0.5f && Out < HurgadorShape::RimOuter && RimAbove(Ball.Key) - Bottom > Rim)
				{
					Rim = RimAbove(Ball.Key) - Bottom;
					RimAt = FString::Printf(TEXT("%s en %s r %.1f"), *When, *Ball.Key.ToCompactString(), Ball.Value);
				}
				// Fuera del aro no se sale ni se entra en la tierra
				if (Out >= HurgadorShape::RimOuter && -Bottom > Ground)
				{
					Ground = -Bottom;
					GroundAt = FString::Printf(TEXT("%s en %s r %.1f"), *When, *Ball.Key.ToCompactString(), Ball.Value);
				}
			}
			for (int32 Index = 0; Index < 2; ++Index)
			{
				for (const auto& Limb : Limbs[Index])
				{
					for (const auto& Ball : Skull)
					{
						const float Deep = Limb.Value + Ball.Value - FVector::Dist(Limb.Key, Ball.Key);
						if (Limb.Key.Z > 0.f && Deep > Clash)
						{
							Clash = Deep;
							ClashAt = FString::Printf(TEXT("%s brazo %d en %s"), *When, Index, *Limb.Key.ToCompactString());
						}
					}
				}
			}
			// Los dos brazos entre sí
			for (const auto& Left : Limbs[0])
			{
				for (const auto& Right : Limbs[1])
				{
					const float Deep = Left.Value + Right.Value - FVector::Dist(Left.Key, Right.Key);
					if (Left.Key.Z > 0.f && Deep > Clash)
					{
						Clash = Deep;
						ClashAt = FString::Printf(TEXT("%s entre brazos en %s"), *When, *Left.Key.ToCompactString());
					}
				}
			}
		}

		void Moved(const FHurgadorPose& Last, const FHurgadorPose& Pose, const FString& When)
		{
			const float Now = FMath::Max3(FVector::Dist(Pose.Arm[0].Wrist, Last.Arm[0].Wrist),
				FVector::Dist(Pose.Arm[1].Wrist, Last.Arm[1].Wrist), FVector::Dist(Pose.Head.At, Last.Head.At));
			if (Now > Jump)
			{
				Jump = Now;
				JumpAt = When;
			}
		}

		void Report(FAutomationTestBase& Test, const FString& Case, float MaxJump) const
		{
			Test.TestTrue(FString::Printf(TEXT("%s: no se mete en el aro (%.1f cm, %s)"), *Case, Rim, *RimAt), Rim < 4.f);
			Test.TestTrue(FString::Printf(TEXT("%s: no se mete en el suelo (%.1f cm, %s)"), *Case, Ground, *GroundAt), Ground < 1.f);
			Test.TestTrue(FString::Printf(TEXT("%s: no se atraviesa a sí mismo (%.1f cm, %s)"), *Case, Clash, *ClashAt), Clash < 2.f);
			Test.TestTrue(FString::Printf(TEXT("%s: las manos posadas no resbalan (%.2f cm)"), *Case, Slide), Slide < 0.05f);
			Test.TestTrue(FString::Printf(TEXT("%s: sin saltos entre fotogramas (%.1f cm, %s)"), *Case, Jump, *JumpAt), Jump < MaxJump);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHurgadorMindTest, "ConfinesSalvajes.Hurgador.Asomar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHurgadorMindTest::RunTest(const FString& Parameters)
{
	constexpr float Frame = 1.f / 60.f;
	FHurgadorMind Mind;

	const auto Buried = [this, &Mind](const TCHAR* What)
	{
		TArray<TPair<FVector, float>> All, Skull, Limbs[2];
		Bulk(Mind.GetPose(), All, Skull, Limbs);
		float Highest = -BIG_NUMBER;
		for (const auto& Ball : All)
		{
			Highest = FMath::Max(Highest, Ball.Key.Z + Ball.Value);
		}
		TestTrue(FString::Printf(TEXT("%s: nada asoma (%.0f)"), What, Highest), Highest < 0.f);
	};

	for (int32 Step = 0; Step < 60; ++Step)
	{
		Mind.Tick(Frame, false, FVector::ZeroVector);
	}
	TestTrue(TEXT("Sin piel cerca sigue oculto"), Mind.GetState() == EHurgadorState::Hidden);
	Buried(TEXT("Oculto"));

	// A cada lado y al frente: nada atraviesa el aro ni el suelo, ni la cabeza los brazos
	for (const float Bearing : { 0.f, 70.f, -70.f, 160.f })
	{
		Mind = FHurgadorMind();
		const FVector Target = FRotator(0.f, Bearing, 0.f).Vector() * 300.f;
		float Time = 0.f;
		FWorst Worst;
		FHurgadorPose Last = Mind.GetPose();
		bool bSeen[16] = {};
		bool bWasDown[2] = {};
		for (int32 Step = 0; Step < 60 * 22; ++Step, Time += Frame)
		{
			// Lo nota 14 s y luego lo pierde
			Mind.Tick(Frame, Time < 14.f, Target);
			bSeen[int32(Mind.GetState())] = true;
			const FHurgadorPose& Pose = Mind.GetPose();
			const FString When = FString::Printf(TEXT("t %.2f estado %d"), Time, int32(Mind.GetState()));
			Worst.Look(Pose, When);
			Worst.Moved(Last, Pose, When);
			for (int32 Index = 0; Index < 2; ++Index)
			{
				// Una mano posada no se arrastra
				const bool bDown = Mind.GetState() == EHurgadorState::Probing && !Mind.IsHandLifted(Index);
				if (bDown && bWasDown[Index])
				{
					Worst.Slide = FMath::Max(Worst.Slide, FVector::Dist(Pose.Arm[Index].Wrist, Last.Arm[Index].Wrist));
				}
				bWasDown[Index] = bDown;
			}
			Last = Pose;
		}
		const FString Case = FString::Printf(TEXT("A %.0f grados"), Bearing);
		TestTrue(Case + TEXT(": asoma, tantea y se recoge"), bSeen[int32(EHurgadorState::Tremor)] && bSeen[int32(EHurgadorState::Emerging)]
			&& bSeen[int32(EHurgadorState::Probing)] && bSeen[int32(EHurgadorState::Retreating)]);
		TestTrue(Case + TEXT(": fuera de su alcance no lanza"), !bSeen[int32(EHurgadorState::Winding)]);
		TestTrue(Case + TEXT(": al perderlo vuelve a ocultarse"), Mind.GetState() == EHurgadorState::Hidden);
		Worst.Report(*this, Case, 12.f);
	}
	Buried(TEXT("De vuelta"));

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	ACSHurgador* Hurgador = World->SpawnActor<ACSHurgador>();
	ACharacter* Prey = World->SpawnActor<ACharacter>(FVector(300.f, 0.f, 90.f), FRotator::ZeroRotator);
	TestTrue(TEXT("Están todas las mallas"), Hurgador->HasModel());
	const auto Run = [Hurgador](float Seconds)
	{
		for (float Time = 0.f; Time < Seconds; Time += 1.f / 30.f)
		{
			Hurgador->Tick(1.f / 30.f);
		}
	};
	Run(1.f);
	TestTrue(TEXT("Calzado no lo nota"), Hurgador->GetMind().GetState() == EHurgadorState::Hidden);
	Prey->Tags.Add(ACSHurgador::BareSkinTag);
	Run(5.f);
	TestTrue(TEXT("Descalzo asoma y tantea"), Hurgador->GetMind().GetState() == EHurgadorState::Probing);
	Prey->SetActorLocation(FVector(900.f, 0.f, 90.f));
	Run(6.f);
	TestTrue(TEXT("Lejos se esconde"), Hurgador->GetMind().GetState() == EHurgadorState::Hidden);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}



IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHurgadorStrikeTest, "ConfinesSalvajes.Hurgador.Lanzar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHurgadorStrikeTest::RunTest(const FString& Parameters)
{
	constexpr float Frame = 1.f / 60.f;
	// Distancia y rumbo
	for (const FVector2D& Where : { FVector2D(200, 0), FVector2D(140, 0), FVector2D(232, 20), FVector2D(160, 40), FVector2D(220, -45),
		FVector2D(135, -20), FVector2D(185, 54), FVector2D(170, -54) })
	{
		FHurgadorMind Mind;
		const FVector Target = FRotator(0.f, Where.Y, 0.f).Vector() * Where.X;
		const FString Case = FString::Printf(TEXT("A %.0f cm y %.0f grados"), Where.X, Where.Y);
		FWorst Worst;
		FHurgadorPose Last = Mind.GetPose();
		int32 Strikes = 0;
		float Warned = 0.f, Missed = 0.f;
		bool bWasDown[2] = {};
		for (float Time = 0.f; Time < 22.f; Time += Frame)
		{
			Mind.Tick(Frame, Time < 14.f, Target);
			const FHurgadorPose& Pose = Mind.GetPose();
			const FString When = FString::Printf(TEXT("t %.2f estado %d"), Time, int32(Mind.GetState()));
			Worst.Look(Pose, When);
			Worst.Moved(Last, Pose, When);
			Warned += Mind.GetState() == EHurgadorState::Winding ? Frame : 0.f;
			if (Mind.HasStruck())
			{
				++Strikes;
				const FVector Hook = FHurgadorMind::HookCentre(Pose.Arm[Mind.GetStrikingArm()]);
				Missed = FMath::Max(Missed, static_cast<float>(FVector::Dist(Hook, Target + FVector(0.f, 0.f, FHurgadorMind::AnkleHeight))));
			}
			for (int32 Index = 0; Index < 2; ++Index)
			{
				const bool bDown = Mind.GetState() == EHurgadorState::Probing && !Mind.IsHandLifted(Index);
				if (bDown && bWasDown[Index])
				{
					Worst.Slide = FMath::Max(Worst.Slide, FVector::Dist(Pose.Arm[Index].Wrist, Last.Arm[Index].Wrist));
				}
				bWasDown[Index] = bDown;
			}
			Last = Pose;
		}
		TestTrue(FString::Printf(TEXT("%s: lanza varias veces (%d)"), *Case, Strikes), Strikes >= 2);
		TestTrue(FString::Printf(TEXT("%s: avisa antes (%.2f s)"), *Case, Warned / FMath::Max(Strikes, 1)), Warned >= Strikes * 0.75f);
		TestTrue(FString::Printf(TEXT("%s: el garfio llega al tobillo (%.1f cm)"), *Case, Missed), Missed < 6.f);
		Worst.Report(*this, Case, 32.f);
	}

	// Pasado el aviso ya no corrige: apartarse sirve
	FHurgadorMind Mind;
	const FVector Was(190.f, 20.f, 0.f), Now(170.f, -80.f, 0.f);
	FVector Landed = FVector::ZeroVector;
	for (float Time = 0.f; Time < 12.f && Landed.IsZero(); Time += Frame)
	{
		const bool bAway = Mind.GetState() == EHurgadorState::Winding && Mind.GetStateTime() > FHurgadorMind::AimLock;
		Mind.Tick(Frame, true, bAway || Mind.GetState() == EHurgadorState::Striking ? Now : Was);
		if (Mind.HasStruck())
		{
			Landed = FHurgadorMind::HookCentre(Mind.GetPose().Arm[Mind.GetStrikingArm()]);
		}
	}
	TestTrue(FString::Printf(TEXT("Esquivado: cae donde estaba (%s)"), *Landed.ToCompactString()), FVector::Dist2D(Landed, Was) < 6.f);

	// El oído
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	ACSHurgador* Hurgador = World->SpawnActor<ACSHurgador>();
	ACharacter* Prey = World->SpawnActor<ACharacter>(FVector(300.f, 0.f, 90.f), FRotator::ZeroRotator);
	bool bThrew = false;
	const auto Run = [Hurgador, &bThrew](float Seconds)
	{
		for (float Time = 0.f; Time < Seconds; Time += 1.f / 30.f)
		{
			Hurgador->Tick(1.f / 30.f);
			bThrew |= Hurgador->GetMind().HasStruck();
		}
	};
	UCSNoiseSubsystem::Make(Prey, FVector(300.f, 0.f, 0.f), 200.f);
	Run(1.f);
	TestTrue(TEXT("Un ruido que no le llega no lo despierta"), Hurgador->GetMind().GetState() == EHurgadorState::Hidden);
	UCSNoiseSubsystem::Make(Prey, FVector(200.f, 30.f, 0.f), 450.f);
	Run(6.f);
	TestTrue(TEXT("Un ruido fuerte lo saca y lanza el garfio"), bThrew);
	TestTrue(TEXT("...a donde sonó, no a quien calla"), FVector::Dist2D(Hurgador->GetMind().GetAim(), FVector(200.f, 30.f, 0.f)) < 1.f);
	Run(8.f);
	TestTrue(TEXT("En silencio se vuelve a esconder"), Hurgador->GetMind().GetState() == EHurgadorState::Hidden);

	// A quien corre sin parar se le adelanta: cruza por delante a 200 cm de ida y vuelta
	float Along = -90.f, Way = 1.f, Closest = BIG_NUMBER, StepIn = 0.f, At = 0.f;
	for (float Time = 0.f; Time < 20.f; Time += 1.f / 30.f, StepIn -= 1.f / 30.f)
	{
		Along += Way * 120.f / 30.f;
		Way = Along > 120.f ? -1.f : Along < -120.f ? 1.f : Way;
		if (StepIn <= 0.f)
		{
			StepIn = 0.35f;
			UCSNoiseSubsystem::Make(Prey, FVector(190.f, Along, 0.f), 450.f);
		}
		Hurgador->Tick(1.f / 30.f);
		if (Hurgador->GetMind().HasStruck())
		{
			const FVector Hook = FHurgadorMind::HookCentre(Hurgador->GetMind().GetPose().Arm[Hurgador->GetMind().GetStrikingArm()]);
			Closest = FMath::Min(Closest, static_cast<float>(FVector::Dist2D(Hook, FVector(190.f, Along, 0.f))));
		}
	}
	TestTrue(FString::Printf(TEXT("A quien se mueve haciendo ruido se le adelanta (%.0f cm)"), Closest), Closest < 25.f);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHurgadorDragTest, "ConfinesSalvajes.Hurgador.Arrastrar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHurgadorDragTest::RunTest(const FString& Parameters)
{
	constexpr float Frame = 1.f / 60.f;
	for (const FVector2D& Where : { FVector2D(200, 0), FVector2D(140, 0), FVector2D(232, 20), FVector2D(160, 40), FVector2D(220, -45),
		FVector2D(135, -20), FVector2D(185, 54), FVector2D(170, -54) })
	{
		// Una vez sin golpearle y otra golpeando
		for (const bool bFight : { false, true })
		{
			FHurgadorMind Mind;
			const FVector Target = FRotator(0.f, Where.Y, 0.f).Vector() * Where.X;
			const FString Case = FString::Printf(TEXT("A %.0f cm y %.0f grados%s"), Where.X, Where.Y, bFight ? TEXT(", a golpes") : TEXT(""));
			FWorst Worst;
			FHurgadorPose Last = Mind.GetPose();
			bool bSeized = false, bSwallowed = false, bReleased = false;
			float Held = 0.f, NextHit = 1.2f, Nearest = BIG_NUMBER;
			int32 Pulls = 0;
			for (float Time = 0.f; Time < 30.f; Time += Frame)
			{
				Mind.Tick(Frame, !bSeized || Mind.GetState() != EHurgadorState::Hidden, Target);
				if (Mind.HasStruck() && !bSeized)
				{
					Mind.Seize();
					bSeized = true;
				}
				bSwallowed |= Mind.HasSwallowed();
				Pulls += Mind.HasTugged() ? 1 : 0;
				const FHurgadorPose& Pose = Mind.GetPose();
				const FString When = FString::Printf(TEXT("t %.2f estado %d"), Time, int32(Mind.GetState()));
				if (Mind.GetState() == EHurgadorState::Dragging)
				{
					Held += Frame;
					if (Mind.GetStateTime() <= FHurgadorMind::DragTime)
					{
						Nearest = FMath::Min(Nearest, static_cast<float>(Mind.GetHook().Size2D()));
						// Hasta que empieza a tragar no puede meterse en nada
						Worst.Look(Pose, When);
					}
					if (bFight && Held >= NextHit)
					{
						Mind.Hit();
						NextHit += 0.7f;
					}
				}
				else
				{
					Worst.Look(Pose, When);
				}
				bReleased |= Mind.GetState() == EHurgadorState::Releasing;
				// Al tragar desaparece de golpe: lo tapa el fundido
				if (!Mind.HasSwallowed())
				{
					Worst.Moved(Last, Pose, When);
				}
				Last = Pose;
				if (bSeized && Mind.GetState() == EHurgadorState::Hidden)
				{
					break;
				}
			}
			TestTrue(Case + TEXT(": agarra"), bSeized);
			if (bFight)
			{
				TestTrue(FString::Printf(TEXT("%s: soltando pronto se lleva pocos tirones (%d)"), *Case, Pulls), Pulls >= 1 && Pulls <= 2);
			}
			else
			{
				TestEqual(Case + TEXT(": hasta la boca, todos los tirones"), Pulls, FHurgadorMind::Tugs);
			}
			if (bFight)
			{
				TestTrue(FString::Printf(TEXT("%s: a los tres golpes suelta (%.1f s)"), *Case, Held), bReleased && !bSwallowed && Held < 3.f);
			}
			else
			{
				TestTrue(FString::Printf(TEXT("%s: sin golpes se la traga a los %.1f s"), *Case, Held), bSwallowed && !bReleased
					&& Held > FHurgadorMind::DragTime);
				TestTrue(FString::Printf(TEXT("%s: la mete hasta la boca (%.0f cm)"), *Case, Nearest),
					Nearest < FMath::Min(FHurgadorMind::MouthReach, static_cast<float>(Where.X) - 30.f) + 8.f);
			}
			TestTrue(Case + TEXT(": acaba escondido"), Mind.GetState() == EHurgadorState::Hidden);
			// Sordo un rato
			Mind.Tick(1.f, true, Target);
			TestTrue(Case + TEXT(": recién escondido no atiende"), Mind.GetState() == EHurgadorState::Hidden);
			Worst.Report(*this, Case, 32.f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHurgadorSolidTest, "ConfinesSalvajes.Hurgador.Solido",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHurgadorSolidTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	ACSHurgador* Hurgador = World->SpawnActor<ACSHurgador>();

	// La boca no se pisa ni se salta, entre por donde entre
	const FCollisionShape Body = FCollisionShape::MakeCapsule(42.f, 96.f);
	for (int32 Degrees = 0; Degrees < 360; Degrees += 15)
	{
		for (const float Height : { 96.f, 250.f })
		{
			const FVector From = FRotator(0.f, Degrees, 0.f).Vector() * 400.f + FVector(0.f, 0.f, Height);
			FHitResult Hit;
			const bool bStopped = World->SweepSingleByChannel(Hit, From, FVector(0.f, 0.f, Height), FQuat::Identity, ECC_Pawn, Body);
			TestTrue(FString::Printf(TEXT("Cerrada a %d grados y %.0f cm de alto"), Degrees, Height),
				bStopped && !ACSHurgador::IsOverMouth(*World, Hit.Location));
		}
	}
	FHitResult Hit;
	TestFalse(TEXT("Las armas pasan por encima de la boca"),
		World->LineTraceSingleByChannel(Hit, FVector(-300.f, 0.f, 60.f), FVector(300.f, 0.f, 60.f), ECC_Visibility));
	TestTrue(TEXT("El centro es boca"), ACSHurgador::IsOverMouth(*World, FVector::ZeroVector));
	TestFalse(TEXT("A dos metros ya no"), ACSHurgador::IsOverMouth(*World, FVector(0.f, 200.f, 0.f)));

	// Asomado, las armas chocan con él y a quien pilla dentro lo aparta
	ACharacter* Bystander = World->SpawnActor<ACharacter>(FVector(600.f, 0.f, 96.f), FRotator::ZeroRotator);
	const auto Down = [World](const FVector& At)
	{
		FHitResult Found;
		return World->LineTraceSingleByChannel(Found, At + FVector(0.f, 0.f, 60.f), At - FVector(0.f, 0.f, 20.f), ECC_Visibility,
			FCollisionQueryParams::DefaultQueryParam) && Cast<ACSHurgador>(Found.GetActor());
	};
	UCSNoiseSubsystem::Make(Bystander, FVector(200.f, 0.f, 0.f), 900.f);
	for (float Time = 0.f; Time < 4.f; Time += 1.f / 30.f)
	{
		Hurgador->Tick(1.f / 30.f);
	}
	TestTrue(TEXT("Asoma"), Hurgador->GetMind().GetState() == EHurgadorState::Probing);
	FVector Elbow, Wrist;
	Hurgador->GetMind().GetPose().Arm[0].Solve(Elbow, Wrist);
	const FVector Middle = FMath::Lerp(Elbow, Wrist, 0.6f);
	Bystander->SetActorLocation(FVector(0.f, 0.f, 2000.f));
	FHitResult Struck;
	TestTrue(TEXT("Un arma choca con el antebrazo"), World->LineTraceSingleByChannel(Struck,
		Middle + FVector(0.f, 0.f, 40.f), Middle - FVector(0.f, 0.f, 40.f), ECC_Visibility) && Struck.GetActor() == Hurgador);
	const FVector Inside(Middle.X, Middle.Y - 20.f, 96.f);
	Bystander->SetActorLocation(Inside);
	for (int32 Frame = 0; Frame < 30; ++Frame)
	{
		Hurgador->Tick(1.f / 30.f);
	}
	Hurgador->GetMind().GetPose().Arm[0].Solve(Elbow, Wrist);
	const float Gap = FMath::PointDistToSegment(FVector(Bystander->GetActorLocation().X, Bystander->GetActorLocation().Y, Wrist.Z), Wrist, Elbow);
	TestTrue(FString::Printf(TEXT("A quien pilla dentro lo aparta (%.0f cm)"), Gap), Gap > 40.f);
	TestFalse(TEXT("...sin meterlo en la boca"), ACSHurgador::IsOverMouth(*World, Bystander->GetActorLocation()));

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHurgadorBurnTest, "ConfinesSalvajes.Hurgador.Quemado",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FHurgadorBurnTest::RunTest(const FString& Parameters)
{
	constexpr float Step = 1.f / 60.f;
	FHurgadorMind Mind;
	Mind.Tick(Step, false, FVector::ZeroVector);
	TestTrue(TEXT("Escondido, sin fuego"), Mind.GetState() == EHurgadorState::Hidden && !Mind.IsDead() && Mind.GetFire() == 0.f);

	Mind.Ignite();
	FHurgadorPose Last = Mind.GetPose();
	float Peak = 0.f, Jump = 0.f, Highest = 0.f, ShakeMax = 0.f;
	float SilenceFire = 0.f;
	for (float Time = 0.f; Time < 9.f; Time += Step)
	{
		// Aunque lo noten, no vuelve en sí
		Mind.Tick(Step, true, FVector(200.f, 0.f, 0.f));
		const FHurgadorPose& Pose = Mind.GetPose();
		Peak = FMath::Max(Peak, Mind.GetFire());
		ShakeMax = FMath::Max(ShakeMax, Mind.GetShake());
		if (Time < FHurgadorMind::BurnSilence - 0.1f)
		{
			SilenceFire = FMath::Max(SilenceFire, Mind.GetFire());
		}
		for (int32 Index = 0; Index < 2; ++Index)
		{
			FVector Elbow, Wrist;
			Pose.Arm[Index].Solve(Elbow, Wrist);
			Jump = FMath::Max(Jump, FVector::Dist(Pose.Arm[Index].Wrist, Last.Arm[Index].Wrist));
			Highest = FMath::Max(Highest, Wrist.Z);
		}
		Jump = FMath::Max(Jump, FVector::Dist(Pose.Head.At, Last.Head.At));
		TestTrue(TEXT("La postura es finita"), !Pose.Head.At.ContainsNaN() && !Pose.Arm[0].Wrist.ContainsNaN() && !Pose.Arm[1].Wrist.ContainsNaN());
		Last = Pose;
	}
	TestTrue(TEXT("Termina muerto"), Mind.IsDead() && Mind.GetState() == EHurgadorState::Burnt);
	TestTrue(FString::Printf(TEXT("Sin saltos en la postura (%.1f cm por fotograma)"), Jump), Jump < 14.f);
	TestTrue(FString::Printf(TEXT("Arde entero (%.2f)"), Peak), Peak > 0.95f);
	TestTrue(TEXT("Calla antes de reventar: sin llamas fuera"), SilenceFire == 0.f);
	TestTrue(FString::Printf(TEXT("La tierra se sacude fuerte (%.2f)"), ShakeMax), ShakeMax > 0.9f);
	TestTrue(FString::Printf(TEXT("Revienta por arriba (%.0f cm)"), Highest), Highest > 60.f);
	TestTrue(TEXT("Fuego apagado al final"), Mind.GetFire() == 0.f && Mind.GetInnerGlow() == 0.f);
	TestTrue(TEXT("Queda humo fino y todo chamuscado"), Mind.GetSmoke() > 0.1f && Mind.GetSmoke() < 0.4f && Mind.GetChar() == 1.f);
	TestTrue(TEXT("Sin sacudidas al final"), Mind.GetShake() == 0.f);

	// Caído: las manos sobre la tierra y la cabeza sobre el aro, hacia los surcos
	const FHurgadorPose& Dead = Mind.GetPose();
	for (int32 Index = 0; Index < 2; ++Index)
	{
		TArray<TPair<FVector, float>> Points;
		Dead.Arm[Index].HandPoints(Points);
		float Lowest = BIG_NUMBER;
		for (const TPair<FVector, float>& Point : Points)
		{
			Lowest = FMath::Min(Lowest, Point.Key.Z - Point.Value);
		}
		TestTrue(FString::Printf(TEXT("La mano %d descansa en el suelo (%.1f)"), Index, Lowest), Lowest > -1.f && Lowest < 2.f);
	}
	TestTrue(FString::Printf(TEXT("La cabeza cae hacia los surcos (%.0f)"), Dead.Head.At.X), Dead.Head.At.X > 60.f && Dead.Head.At.Z < 40.f && Dead.Head.At.Z > 5.f);

	// Aunque pase el tiempo y haya ruido, no vuelve
	for (int32 Frame = 0; Frame < 600; ++Frame)
	{
		Mind.Tick(Step, true, FVector(150.f, 10.f, 0.f));
	}
	TestTrue(TEXT("No vuelve a asomar"), Mind.IsDead());
	return true;
}

#endif
