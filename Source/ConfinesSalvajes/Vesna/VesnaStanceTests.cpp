// Confines Salvajes

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Vesna/VesnaClimb.h"
#include "Vesna/VesnaClimbComponent.h"
#include "Vesna/VesnaCombat.h"
#include "Vesna/VesnaGait.h"
#include "Vesna/VesnaStanceComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVesnaStanceTest, "ConfinesSalvajes.Vesna.Stance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVesnaStanceTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);

	ACharacter* Character = World->SpawnActor<ACharacter>();
	UVesnaStanceComponent* Stance = NewObject<UVesnaStanceComponent>(Character);
	Stance->RegisterComponent();
	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();

	TestTrue(TEXT("Empieza en modo movimiento"), Stance->GetStance() == EVesnaStance::Movement);
	TestNotNull(TEXT("Está el fuste de la muleta"), Stance->CrutchMesh.LoadSynchronous());
	TestNotNull(TEXT("Está el vástago de la muleta"), Stance->CrutchTopMesh.LoadSynchronous());

	Stance->SetWantsToRun(true);
	TestTrue(TEXT("Con la muleta puede correr"), Stance->IsRunning());
	TestEqual(TEXT("Velocidad corriendo"), Movement->MaxWalkSpeed, Stance->CrutchRunSpeed);

	Stance->ToggleStance();
	TestFalse(TEXT("Con el arma no corre aunque se pida"), Stance->IsRunning());
	TestEqual(TEXT("Velocidad en combate"), Movement->MaxWalkSpeed, Stance->CombatWalkSpeed);

	Stance->SetWantsToRun(false);
	Stance->SetWantsToRun(true);
	TestEqual(TEXT("Pulsar correr en combate no acelera"), Movement->MaxWalkSpeed, Stance->CombatWalkSpeed);

	Stance->ToggleStance();
	TestEqual(TEXT("Al volver a la muleta con el botón mantenido, corre"), Movement->MaxWalkSpeed, Stance->CrutchRunSpeed);

	Stance->SetWantsToRun(false);
	TestEqual(TEXT("Al soltar, anda"), Movement->MaxWalkSpeed, Stance->CrutchWalkSpeed);

	Stance->DrawWeapon(EVesnaWeapon::Crossbow);
	TestTrue(TEXT("Elegir un arma pasa a combate"), Stance->GetStance() == EVesnaStance::Combat);
	Stance->ToggleStance();
	Stance->ToggleStance();
	TestTrue(TEXT("Recuerda la última arma"), Stance->GetWeapon() == EVesnaWeapon::Crossbow);

	Stance->ToggleStance();
	Stance->PressCrouch();
	Stance->ReleaseCrouch();
	TestTrue(TEXT("Un toque la agacha"), Stance->GetPosture() == EVesnaPosture::Crouched);
	TestEqual(TEXT("Agachada va despacio"), Movement->MaxWalkSpeed, Stance->CrouchSpeed);
	Stance->PressCrouch();
	Stance->ReleaseCrouch();
	TestTrue(TEXT("Otro la levanta"), Stance->GetPosture() == EVesnaPosture::Standing);
	Stance->SetPosture(EVesnaPosture::Kneeling);
	TestEqual(TEXT("De rodillas no se desplaza"), Movement->MaxWalkSpeed, 0.f);
	Stance->DrawWeapon(EVesnaWeapon::Sword);
	TestTrue(TEXT("Para sacar el arma levanta la rodilla"), Stance->GetPosture() == EVesnaPosture::Crouched);
	Stance->ToggleStance();
	Stance->SetWantsToRun(true);
	TestTrue(TEXT("Echar a correr la pone en pie"), Stance->GetPosture() == EVesnaPosture::Standing && Stance->IsRunning());
	Stance->SetWantsToRun(false);

	Stance->SetLook(EVesnaLook::Gardens);
	TestTrue(TEXT("En los huertos no hay armas"), Stance->GetStance() == EVesnaStance::Movement);
	Stance->DrawWeapon(EVesnaWeapon::Sword);
	TestTrue(TEXT("Ni se pueden sacar"), Stance->GetStance() == EVesnaStance::Movement);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVesnaGaitTest, "ConfinesSalvajes.Vesna.Marcha",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVesnaGaitTest::RunTest(const FString& Parameters)
{
	// Un apoyo en el suelo retrocede lo mismo que avanza el cuerpo, en las tres marchas
	for (const FVector2f& Gait : { FVector2f(105.f, VesnaGait::WalkDuty), FVector2f(210.f, VesnaGait::RunFootDuty), FVector2f(125.f, VesnaGait::CombatDuty) })
	{
		float First, Second, Swing;
		VesnaGait::Contact(0.05f, 0.f, Gait.X, Gait.Y, 0.4f, First, Swing);
		TestTrue(TEXT("En apoyo"), Swing < 0.f);
		VesnaGait::Contact(0.15f, 0.f, Gait.X, Gait.Y, 0.4f, Second, Swing);
		TestEqual(TEXT("El apoyo no patina"), First - Second, Gait.X * 0.1f, 0.01f);
	}

	// La muleta en la mano es rígida durante todo el ciclo, andando y corriendo
	for (int32 Step = 0; Step < 100; ++Step)
	{
		FVesnaGaitState State;
		State.Phase = Step / 100.f;
		State.Move = 1.f;
		State.Run = Step % 2 ? 1.f : 0.f;
		const FVesnaTargets Targets = VesnaGait::Evaluate(State);
		TestEqual(TEXT("Largo de la muleta"), static_cast<float>(FVector::Dist(Targets.CrutchGrip, Targets.CrutchTip)), VesnaGait::CrutchLength, 0.1f);
		TestTrue(TEXT("El pie no atraviesa el suelo"), Targets.Ankle.Z > 6.f);
		TestTrue(TEXT("La contera no atraviesa el suelo"), Targets.CrutchTip.Z >= -0.01f);
	}

	// Agachada y avanzando, ni el pie ni la contera atraviesan el suelo, y el apoyo no patina
	for (int32 Step = 0; Step < 100; ++Step)
	{
		FVesnaGaitState State;
		State.Phase = Step / 100.f;
		State.Move = 1.f;
		State.Crouch = 1.f;
		State.Draw = Step % 2 ? 1.f : 0.f;
		const FVesnaTargets Targets = VesnaGait::Evaluate(State);
		TestTrue(TEXT("Agachada: pie sobre el suelo"), Targets.Ankle.Z > 6.f);
		TestTrue(TEXT("Agachada: contera sobre el suelo"), Targets.CrutchTip.Z >= -0.01f);
		TestTrue(TEXT("Agachada: cadera baja"), Targets.PelvisOffset.Z < -25.f);
	}

	// El gesto de sacar el arma es continuo y sus fases van en orden
	float Before = 0.f;
	for (int32 Step = 0; Step <= 100; ++Step)
	{
		const FVesnaDrawPhases Phases = VesnaGait::DrawPhases(Step / 100.f);
		const float Sum = Phases.Carry + Phases.Transfer + Phases.Reach + Phases.Present;
		TestTrue(TEXT("El gesto avanza sin saltos"), Sum >= Before && Sum - Before < 0.2f);
		TestTrue(TEXT("El arma solo sale con la muleta ya en la otra mano"), !Phases.bInHand || Phases.Transfer >= 1.f);
		Before = Sum;
	}

	// Quieta, la contera no se despega del suelo al cambiar la muleta de mano
	for (int32 Step = 0; Step <= 100; ++Step)
	{
		FVesnaGaitState State;
		State.Draw = Step / 100.f;
		TestEqual(TEXT("La contera sigue en el suelo"), static_cast<float>(VesnaGait::Evaluate(State).CrutchTip.Z), 0.f, 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVesnaCombatTest, "ConfinesSalvajes.Vesna.Ataque",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVesnaCombatTest::RunTest(const FString& Parameters)
{
	constexpr float Step = 1.f / 60.f;
	FVesnaCombat Combat;
	int32 Fired = 0;
	const auto Run = [&Combat, &Fired](float Seconds, EVesnaWeapon Weapon, bool bReady = true)
	{
		for (float Time = 0.f; Time < Seconds; Time += Step)
		{
			Fired += Combat.Update(Step, bReady, Weapon) ? 1 : 0;
		}
	};
	const auto Tap = [&Combat, &Run](EVesnaWeapon Weapon)
	{
		Combat.PressAttack();
		Run(0.08f, Weapon);
		Combat.ReleaseAttack();
		Run(Step, Weapon);
	};

	Tap(EVesnaWeapon::Sword);
	TestTrue(TEXT("Un toque es un tajo"), Combat.GetState().Attack == EVesnaAttack::Slash);
	Tap(EVesnaWeapon::Sword);
	Run(0.45f, EVesnaWeapon::Sword);
	TestTrue(TEXT("Otro toque antes de volver encadena el revés"), Combat.GetState().Attack == EVesnaAttack::Backhand);
	Run(1.f, EVesnaWeapon::Sword);
	TestFalse(TEXT("Y vuelve a guardia"), Combat.IsBusy());

	Combat.PressAttack();
	Run(FVesnaCombat::HoldTime + 0.05f, EVesnaWeapon::Sword);
	TestTrue(TEXT("Mantener es una estocada"), Combat.GetState().Attack == EVesnaAttack::Thrust);
	Combat.ReleaseAttack();
	Run(1.f, EVesnaWeapon::Sword);
	TestFalse(TEXT("Soltar tras la estocada no da otro golpe"), Combat.IsBusy());

	Tap(EVesnaWeapon::Sword);
	Combat = FVesnaCombat();
	Combat.PressAttack();
	Combat.ReleaseAttack();
	Run(0.1f, EVesnaWeapon::Sword, false);
	TestFalse(TEXT("Sin el arma en guardia no golpea"), Combat.IsBusy());

	Tap(EVesnaWeapon::Crossbow);
	TestEqual(TEXT("Sin apuntar no dispara"), Fired, 0);
	Combat.SetAimHeld(true);
	Run(0.5f, EVesnaWeapon::Crossbow);
	TestTrue(TEXT("Apunta"), Combat.GetState().Aim >= 1.f);
	Tap(EVesnaWeapon::Crossbow);
	TestEqual(TEXT("Apuntando dispara"), Fired, 1);
	TestFalse(TEXT("Queda descargada"), Combat.GetState().bLoaded);
	Run(0.4f, EVesnaWeapon::Crossbow);
	TestTrue(TEXT("Recarga sola"), Combat.GetState().Attack == EVesnaAttack::Reload);
	Tap(EVesnaWeapon::Crossbow);
	Run(2.f, EVesnaWeapon::Crossbow);
	TestEqual(TEXT("No dispara a mitad de la recarga"), Fired, 1);
	TestTrue(TEXT("Cargada y apuntando otra vez"), Combat.GetState().bLoaded && Combat.GetState().Aim >= 1.f);

	// Los golpes son continuos y empiezan y acaban en guardia
	for (const EVesnaAttack Attack : { EVesnaAttack::Slash, EVesnaAttack::Backhand, EVesnaAttack::Thrust, EVesnaAttack::Reload })
	{
		FVesnaGaitState State;
		State.Draw = 1.f;
		State.Weapon = Attack == EVesnaAttack::Reload ? EVesnaWeapon::Crossbow : EVesnaWeapon::Sword;
		State.Attack.Attack = Attack;
		State.Attack.ChainFrom = VesnaGait::SlashChain;
		const float Duration = VesnaGait::AttackDuration(Attack);
		FVector Previous = FVector::ZeroVector;
		float Weight = 0.f;
		for (int32 Index = 0; Index <= 90; ++Index)
		{
			State.Attack.Time = Duration * Index / 90.f;
			const FVesnaTargets Targets = VesnaGait::Evaluate(State);
			if (Index > 0 && Weight > 0.99f && Targets.AttackWeight > 0.99f)
			{
				TestTrue(TEXT("Sin saltos de la mano"), FVector::Dist(Previous, Targets.AttackGrip) < 9.f);
			}
			TestTrue(TEXT("El pie no se despega"), FMath::IsNearlyEqual(Targets.Ankle.Z, VesnaGait::AnkleHeight, 0.01f));
			Previous = Targets.AttackGrip;
			Weight = Targets.AttackWeight;
		}
		TestTrue(TEXT("Termina en guardia"), Weight < 0.01f);
		if (Attack == EVesnaAttack::Thrust)
		{
			State.Attack.Time = 0.55f;
			const FVesnaTargets Targets = VesnaGait::Evaluate(State);
			TestTrue(TEXT("La estocada sale recta al frente"), Targets.WeaponDir.Y > 0.9f && Targets.WeaponGrip.Y > 70.f);
		}
		if (Attack == EVesnaAttack::Reload)
		{
			// Mientras tensa, la cuerda no se separa del gancho
			State.Attack.Time = 0.55f;
			const FVesnaTargets Targets = VesnaGait::Evaluate(State);
			const FVector Nock = Targets.AttackGrip + Targets.AttackRotation.RotateVector(VesnaGait::StringNock(Targets.StringDraw));
			TestTrue(TEXT("La cuerda sigue en el gancho"), Nock.Equals(VesnaGait::BeltHook, 0.1f));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVesnaClimbTest, "ConfinesSalvajes.Vesna.Trepar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVesnaClimbTest::RunTest(const FString& Parameters)
{
	for (const float Height : { 45.f, 90.f, 110.f, 111.f, 150.f, 180.f, 205.f })
	{
		const float Duration = VesnaClimb::Duration(Height);
		const auto OnLedge = [](const VesnaClimb::FFrame& Frame, const FVector& Point)
		{
			return Frame.Root + FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Frame.Yaw)).RotateVector(Point);
		};
		VesnaClimb::FFrame Before = VesnaClimb::Evaluate(Height, 0.f, 0.f);
		float Jump = 0.f, Through = 0.f, Stuck = 0.f, Alone = 0.f;
		for (float Time = 1.f / 60.f; Time <= Duration; Time += 1.f / 60.f)
		{
			const VesnaClimb::FFrame Now = VesnaClimb::Evaluate(Height, Time, 0.f);
			const FVector Foot = OnLedge(Now, Now.Targets.Ankle);
			Jump = FMath::Max3(Jump, static_cast<float>(FVector::Dist(Foot, OnLedge(Before, Before.Targets.Ankle))),
				static_cast<float>(FVector::Dist(Now.Root, Before.Root)));
			for (const bool bRight : { true, false })
			{
				const FVesnaClimbHand& Hand = bRight ? Now.Targets.ClimbRight : Now.Targets.ClimbLeft;
				const FVesnaClimbHand& Last = bRight ? Before.Targets.ClimbRight : Before.Targets.ClimbLeft;
				if (Hand.Weight > 0.99f && Last.Weight > 0.99f)
				{
					Jump = FMath::Max(Jump, static_cast<float>(FVector::Dist(OnLedge(Now, Hand.Grip), OnLedge(Before, Last.Grip))));
				}
			}
			if (Foot.Y > 0.f)
			{
				Through = FMath::Max(Through, static_cast<float>(Height + 4.f - Foot.Z));
			}
			// La muleta: ni dentro de la pared, ni moviéndose sola una vez tumbada
			const FVesnaTargets& T = Now.Targets;
			const FVector Fist = FMath::Lerp(T.CrutchGrip, T.ClimbRight.Grip, T.ClimbRight.Weight);
			const FVector Top = OnLedge(Now, FMath::Lerp(Fist, T.LaidTop, T.CrutchLay));
			const FVector Tip = OnLedge(Now, FMath::Lerp(T.CrutchTip, T.LaidTip, T.CrutchLay));
			for (int32 Step = 0; Step <= 50; ++Step)
			{
				const FVector Point = FMath::Lerp(Tip, Top, Step / 50.f);
				if (Point.Y > 1.f)
				{
					Stuck = FMath::Max(Stuck, static_cast<float>(Height - 1.f - Point.Z));
				}
			}
			if (T.CrutchLay >= 0.999f && Before.Targets.CrutchLay >= 0.999f && Time < Duration - 0.05f
				&& !OnLedge(Now, T.LaidTop).Equals(OnLedge(Before, Before.Targets.LaidTop), 0.05f))
			{
				Alone = FMath::Max(Alone, static_cast<float>(FVector::Dist(Fist, T.LaidTop + FVector(0.f, 0.f, 2.f))));
			}
			Before = Now;
		}
		TestTrue(FString::Printf(TEXT("Trepar %.0f: la muleta no atraviesa la pared (%.1f)"), Height, Stuck), Stuck <= 0.f);
		TestTrue(FString::Printf(TEXT("Trepar %.0f: tumbada, solo se mueve en la mano (%.1f)"), Height, Alone), Alone < 1.5f);
		TestTrue(FString::Printf(TEXT("Trepar %.0f: sin saltos (%.1f)"), Height, Jump), Jump < 8.f);
		TestTrue(FString::Printf(TEXT("Trepar %.0f: el pie no atraviesa lo de arriba (%.1f)"), Height, Through), Through <= 0.f);

		const VesnaClimb::FFrame End = VesnaClimb::Evaluate(Height, Duration, 0.f);
		TestTrue(TEXT("Acaba arriba, de cara adentro"), End.Root.Equals(FVector(0.f, VesnaClimb::EndDistance, Height), 0.1f) && FMath::IsNearlyZero(End.Yaw, 0.1f));
		TestTrue(TEXT("Con la muleta tumbada a su lado"), End.Targets.CrutchLay >= 1.f
			&& FMath::IsNearlyEqual(static_cast<float>(FVector::Dist(End.Targets.LaidTip, End.Targets.LaidTop)), VesnaGait::CrutchLength, 0.1f));
		if (Height > VesnaClimb::WaistHeight)
		{
			// Mientras se iza, las dos manos no se mueven del canto
			for (const float Time : { 2.8f, 3.5f, 4.2f })
			{
				const VesnaClimb::FFrame Frame = VesnaClimb::Evaluate(Height, Time, 0.f);
				TestTrue(TEXT("Mano derecha en el canto"), OnLedge(Frame, Frame.Targets.ClimbRight.Grip).Equals(FVector(-21.f, 1.f, Height + 0.5f), 0.5f));
				TestTrue(TEXT("Mano izquierda en el canto"), OnLedge(Frame, Frame.Targets.ClimbLeft.Grip).Equals(FVector(21.f, 1.f, Height + 0.5f), 0.5f));
			}
		}
	}

	// Solo se trepa a lo marcado, si no es demasiado alto
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	ACharacter* Character = World->SpawnActor<ACharacter>(FVector(0.f, 0.f, 1000.f), FRotator::ZeroRotator);
	UVesnaClimbComponent* Climb = NewObject<UVesnaClimbComponent>(Character);
	Climb->RegisterComponent();
	const float Feet = 1000.f - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	AStaticMeshActor* Block = World->SpawnActor<AStaticMeshActor>();
	Block->SetMobility(EComponentMobility::Movable);
	Block->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	const auto Size = [Block, Feet](float Height)
	{
		Block->SetActorScale3D(FVector(2.f, 2.f, Height / 100.f));
		Block->SetActorLocation(FVector(180.f, 0.f, Feet + Height * 0.5f));
	};
	FVesnaLedge Ledge;
	Size(150.f);
	TestFalse(TEXT("Sin la etiqueta no se trepa"), Climb->FindLedge(Ledge));
	Block->Tags.Add(UVesnaClimbComponent::LedgeTag);
	TestTrue(TEXT("Marcado, sí"), Climb->FindLedge(Ledge));
	TestEqual(TEXT("Mide la altura"), Ledge.Height, 150.f, 1.f);
	TestTrue(TEXT("El canto está en la cara de la pared"), Ledge.Origin.Equals(FVector(80.f, 0.f, Feet), 1.f));
	Size(240.f);
	TestFalse(TEXT("Demasiado alto"), Climb->FindLedge(Ledge));
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
