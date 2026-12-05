// Confines Salvajes

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Hurgador/CSHurgador.h"
#include "Hurgador/HurgadorPose.h"

using namespace HurgadorShape;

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
				Out.Add(FVector2D(Teardrop(2.f * PI * Index / 180.f)));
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
		return RimHeight * (1.f - 0.8f * Notch);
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
			Skull.Emplace(Pose.Head.At + Face.RotateVector(JawAt) + Jaw.RotateVector(FVector(Along, 0.f, -3.f)), 5.f);
		}
		Out.Append(Skull);
	}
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
		float Time = 0.f, WorstRim = 0.f, WorstGround = 0.f, WorstClash = 0.f, Slide = 0.f, Jump = 0.f;
		FString RimAt, GroundAt, ClashAt;
		FHurgadorPose Last = Mind.GetPose();
		bool bSeen[5] = {};
		bool bWasDown[2] = {};
		for (int32 Step = 0; Step < 60 * 22; ++Step, Time += Frame)
		{
			// Lo nota 14 s y luego lo pierde
			Mind.Tick(Frame, Time < 14.f, Target);
			bSeen[int32(Mind.GetState())] = true;
			const FHurgadorPose& Pose = Mind.GetPose();
			TArray<TPair<FVector, float>> All, Skull, Limbs[2];
			Bulk(Pose, All, Skull, Limbs);
			const FString When = FString::Printf(TEXT("t %.2f estado %d"), Time, int32(Mind.GetState()));
			for (const auto& Ball : All)
			{
				const float Out = OutsideDen(Ball.Key);
				const float Bottom = Ball.Key.Z - Ball.Value;
				const float Top = Ball.Key.Z + Ball.Value;
				if (Top < 0.f)
				{
					continue;
				}
				// Contra lo que levanta el aro
				if (Out > -RimInner - Ball.Value * 0.5f && Out < RimOuter && RimAbove(Ball.Key) - Bottom > WorstRim)
				{
					WorstRim = RimAbove(Ball.Key) - Bottom;
					RimAt = FString::Printf(TEXT("%s en %s r %.1f"), *When, *Ball.Key.ToCompactString(), Ball.Value);
				}
				// Fuera del aro no se sale ni se entra en la tierra
				if (Out >= RimOuter && -Bottom > WorstGround)
				{
					WorstGround = -Bottom;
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
						if (Limb.Key.Z > 0.f && Deep > WorstClash)
						{
							WorstClash = Deep;
							ClashAt = FString::Printf(TEXT("%s brazo %d en %s"), *When, Index, *Limb.Key.ToCompactString());
						}
					}
				}
				// Una mano posada no se arrastra
				const bool bDown = Mind.GetState() == EHurgadorState::Probing && !Mind.IsHandLifted(Index);
				if (bDown && bWasDown[Index])
				{
					Slide = FMath::Max(Slide, FVector::Dist(Pose.Arm[Index].Wrist, Last.Arm[Index].Wrist));
				}
				bWasDown[Index] = bDown;
				Jump = FMath::Max(Jump, FVector::Dist(Pose.Arm[Index].Wrist, Last.Arm[Index].Wrist));
			}
			Jump = FMath::Max(Jump, FVector::Dist(Pose.Head.At, Last.Head.At));
			Last = Pose;
		}
		const FString Case = FString::Printf(TEXT("A %.0f grados"), Bearing);
		TestTrue(Case + TEXT(": pasa por todos los estados"), bSeen[1] && bSeen[2] && bSeen[3] && bSeen[4]);
		TestTrue(Case + TEXT(": al perderlo vuelve a ocultarse"), Mind.GetState() == EHurgadorState::Hidden);
		TestTrue(FString::Printf(TEXT("%s: no se mete en el aro (%.1f cm, %s)"), *Case, WorstRim, *RimAt), WorstRim < 4.f);
		TestTrue(FString::Printf(TEXT("%s: no se mete en el suelo (%.1f cm, %s)"), *Case, WorstGround, *GroundAt), WorstGround < 1.f);
		TestTrue(FString::Printf(TEXT("%s: la cabeza no atraviesa los brazos (%.1f cm, %s)"), *Case, WorstClash, *ClashAt), WorstClash < 2.f);
		TestTrue(FString::Printf(TEXT("%s: las manos posadas no resbalan (%.2f cm)"), *Case, Slide), Slide < 0.05f);
		TestTrue(FString::Printf(TEXT("%s: sin saltos entre fotogramas (%.1f cm)"), *Case, Jump), Jump < 12.f);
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

#endif
