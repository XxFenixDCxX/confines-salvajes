// Confines Salvajes

#include "CoreMinimal.h"
#include "Hurgador/HurgadorPose.h"
#include "Vesna/VesnaBurnComponent.h"
#include "Vesna/VesnaBurn.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Vesna/VesnaClimb.h"
#include "Vesna/VesnaClimbComponent.h"
#include "Vesna/VesnaBolt.h"
#include "Vesna/VesnaBoot.h"
#include "Vesna/VesnaBootComponent.h"
#include "Vesna/VesnaCombat.h"
#include "Vesna/VesnaDrag.h"
#include "Vesna/VesnaDragComponent.h"
#include "Hurgador/CSHurgador.h"
#include "Vesna/VesnaGait.h"
#include "Vesna/VesnaStanceComponent.h"
#include "Vesna/VesnaSword.h"
#include "Combat/CSHealthBarComponent.h"
#include "Vesna/VesnaFallComponent.h"
#include "Vesna/VesnaFall.h"
#include "Combat/CSCheckpoint.h"
#include "Combat/CSHealthComponent.h"
#include "Combat/CSStrikingPost.h"
#include "Combat/CSTrainingDummy.h"
#include "Kismet/GameplayStatics.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVesnaHealthTest, "ConfinesSalvajes.Vesna.Vida",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVesnaHealthTest::RunTest(const FString& Parameters)
{
	FCSHealth Health;
	Health.Grace = 0.8f;
	TestEqual(TEXT("Recibe el daño"), Health.Take(25.f), 25.f);
	TestEqual(TEXT("Protegida tras el golpe"), Health.Take(25.f), 0.f);
	Health.Update(1.f);
	TestEqual(TEXT("No baja de cero"), Health.Take(500.f), 75.f);
	TestTrue(TEXT("Cae sin vida"), Health.IsDead());
	Health.Reset();
	TestTrue(TEXT("Se recupera entera"), !Health.IsDead() && Health.Current == Health.Max);

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	ACSTrainingDummy* Dummy = World->SpawnActor<ACSTrainingDummy>();
	UGameplayStatics::ApplyPointDamage(Dummy, 25.f, FVector::ForwardVector, FHitResult(), nullptr, nullptr, nullptr);
	TestEqual(TEXT("El blanco pierde vida con el daño de Unreal"), Dummy->GetHealth()->GetHealth(), 75.f);
	for (int32 Index = 0; Index < 6; ++Index)
	{
		Dummy->Tick(1.f / 60.f);
	}
	TestTrue(TEXT("Se vence con el golpe"), Dummy->GetLean() > 1.f);
	UGameplayStatics::ApplyPointDamage(Dummy, 200.f, FVector::ForwardVector, FHitResult(), nullptr, nullptr, nullptr);
	TestTrue(TEXT("Se rompe"), Dummy->GetHealth()->IsDead());
	for (int32 Index = 0; Index < 150; ++Index)
	{
		Dummy->Tick(1.f / 60.f);
	}
	TestTrue(TEXT("Queda tumbado"), FMath::IsNearlyEqual(Dummy->GetLean(), 76.f, 0.5f));
	for (int32 Index = 0; Index < 60; ++Index)
	{
		Dummy->Tick(1.f / 60.f);
	}
	TestTrue(TEXT("Aparece uno entero"), !Dummy->GetHealth()->IsDead() && Dummy->GetLean() < 0.1f);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVesnaImpactTest, "ConfinesSalvajes.Vesna.Impacto",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVesnaImpactTest::RunTest(const FString& Parameters)
{
	constexpr float Step = 1.f / 60.f;
	// La hoja contra el blanco
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	ACSTrainingDummy* Dummy = World->SpawnActor<ACSTrainingDummy>(FVector(200.f, 0.f, 0.f), FRotator::ZeroRotator);

	// La espada tumbada, apuntando al saco, avanzando 20 cm por fotograma
	const auto Blade = [](float TipX)
	{
		TArray<FVector> Out;
		VesnaSword::BladePoints(FTransform(FRotator(-90.f, 0.f, 0.f), FVector(TipX - 65.f, 0.f, 120.f)), Out);
		return Out;
	};
	FHitResult Hit;
	TestFalse(TEXT("Lejos no choca"), VesnaSword::Sweep(*World, Blade(100.f), Blade(120.f), nullptr, Hit));
	// El saco empieza en X = 180 y la hoja tiene 1 cm de medio grosor
	TestFalse(TEXT("Justo antes de llegar, tampoco"), VesnaSword::Sweep(*World, Blade(150.f), Blade(178.5f), nullptr, Hit));
	TestTrue(TEXT("Al llegar, sí"), VesnaSword::Sweep(*World, Blade(150.f), Blade(179.5f), nullptr, Hit) && Hit.GetActor() == Dummy);
	// De un lado al otro del poste en un solo fotograma: ni antes ni después lo toca
	const auto Aside = [&Blade](float Y)
	{
		TArray<FVector> Out = Blade(210.f);
		for (FVector& Point : Out) { Point.Y = Y; }
		return Out;
	};
	TestTrue(TEXT("Un barrido rápido no se lo salta"), !VesnaSword::Touches(*World, Aside(-60.f), nullptr, Hit)
		&& !VesnaSword::Touches(*World, Aside(60.f), nullptr, Hit) && VesnaSword::Sweep(*World, Aside(-60.f), Aside(60.f), nullptr, Hit));
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);

	// El golpe se frena, desanda y vuelve a guardia sin saltos
	for (const EVesnaAttack Attack : { EVesnaAttack::Slash, EVesnaAttack::Backhand, EVesnaAttack::Thrust })
	{
		FVesnaCombat Combat;
		const auto Run = [&Combat](float Seconds)
		{
			for (float Time = 0.f; Time < Seconds; Time += Step)
			{
				Combat.Update(Step, true, EVesnaWeapon::Sword);
			}
		};
		Combat.PressAttack();
		if (Attack == EVesnaAttack::Thrust)
		{
			Run(FVesnaCombat::HoldTime + Step);
		}
		else
		{
			Combat.ReleaseAttack();
			Run(Step);
			if (Attack == EVesnaAttack::Backhand)
			{
				Combat.PressAttack();
				Combat.ReleaseAttack();
				Run(0.5f);
			}
		}
		TestTrue(TEXT("Está golpeando"), Combat.GetState().Attack == Attack);
		const FVector2f Window = VesnaGait::BladeWindow(Attack);
		const float Contact = (Window.X + Window.Y) * 0.5f;
		FVesnaGaitState State;
		State.Draw = 1.f;
		State.Weapon = EVesnaWeapon::Sword;
		State.Attack = Combat.GetState();
		State.Attack.Time = Contact;
		FVesnaTargets Previous = VesnaGait::Evaluate(State);
		Combat.Impact(Contact);
		Combat.PressAttack();
		Combat.ReleaseAttack();
		int32 Frames = 0;
		while (Combat.IsBusy() && Frames < 60)
		{
			State.Attack = Combat.GetState();
			const FVesnaTargets Targets = VesnaGait::Evaluate(State);
			TestTrue(TEXT("Rebotando no avanza el golpe"), State.Attack.Attack == Attack && State.Attack.Time <= Contact);
			TestTrue(TEXT("La mano no salta"), FMath::Abs(Targets.AttackWeight - Previous.AttackWeight) < 0.2f
				&& FVector::Dist(Targets.WeaponGrip, Previous.WeaponGrip) < 12.f);
			Previous = Targets;
			Combat.Update(Step, true, EVesnaWeapon::Sword);
			++Frames;
		}
		TestTrue(TEXT("Vuelve a guardia pronto"), !Combat.IsBusy() && Frames <= FMath::CeilToInt(VesnaGait::ReboundTime / Step) + 1);
		TestTrue(TEXT("Termina en guardia"), Previous.AttackWeight < 0.05f);
		Run(Step);
		TestFalse(TEXT("Un toque dado al rebotar no se guarda"), Combat.IsBusy());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVesnaBoltTest, "ConfinesSalvajes.Vesna.Virote",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVesnaBoltTest::RunTest(const FString& Parameters)
{
	constexpr float Step = 1.f / 60.f;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	ACSTrainingDummy* Dummy = World->SpawnActor<ACSTrainingDummy>(FVector(400.f, 0.f, 0.f), FRotator::ZeroRotator);
	AActor* Shooter = World->SpawnActor<AActor>();

	const auto Shoot = [&](float From, float Toward = 1.f)
	{
		AVesnaBolt* Bolt = AVesnaBolt::Shoot(*Shooter, nullptr, FVector(From, 0.f, 120.f), FVector(2200.f * Toward, 0.f, 0.f), 35.f);
		for (int32 Frame = 0; Frame < 60 && !Bolt->IsStuck(); ++Frame)
		{
			Bolt->Tick(Step);
		}
		return Bolt;
	};
	const auto Swing = [&](int32 Frames)
	{
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Dummy->Tick(Step);
		}
	};

	AVesnaBolt* First = Shoot(100.f);
	TestTrue(TEXT("Se clava en el blanco"), First->IsStuck() && First->GetAttachParentActor() == Dummy);
	TestEqual(TEXT("Le quita 35"), Dummy->GetHealth()->GetHealth(), 65.f);
	// El saco empieza en X = 380 y la punta entra 6 cm
	TestTrue(TEXT("Con la punta dentro y la culata fuera"), First->GetTip().X > 382.f && First->GetTip().X < 387.f && First->GetNock().X < 365.f);
	const USceneComponent* Sack = First->GetRootComponent()->GetAttachParent();
	const FVector Held = Sack->GetComponentTransform().InverseTransformPosition(First->GetTip());
	const FVector Before = First->GetTip();
	Swing(10);
	TestTrue(TEXT("Se mueve con el saco"), FVector::Dist(Before, First->GetTip()) > 3.f
		&& FVector::Dist(Sack->GetComponentTransform().InverseTransformPosition(First->GetTip()), Held) < 0.01f);

	Swing(300);
	// Con la culata ya dentro del saco, como al disparar pegada a él
	AVesnaBolt* Close = Shoot(385.f);
	TestTrue(TEXT("A quemarropa no lo atraviesa"), Close->GetAttachParentActor() == Dummy && Close->GetTip().X < 388.f);
	TestEqual(TEXT("Y hace daño"), Dummy->GetHealth()->GetHealth(), 30.f);

	// Uno por detrás: al romperse hacia ese lado, el saco cae encima de él
	Swing(300);
	AVesnaBolt* Under = Shoot(500.f, -1.f);
	TestTrue(TEXT("También por detrás"), Under->GetAttachParentActor() == Dummy);
	UGameplayStatics::ApplyPointDamage(Dummy, 100.f, -FVector::ForwardVector, FHitResult(), nullptr, nullptr, nullptr);
	TestTrue(TEXT("Se rompe"), Dummy->GetHealth()->IsDead());
	Swing(170);
	TWeakObjectPtr<AVesnaBolt> Gone = First;
	TestTrue(TEXT("El suelo no lo deja pasar"), Under->GetNock().Z > 0.f);
	Swing(30);
	TArray<AActor*> Stuck;
	Dummy->GetAttachedActors(Stuck);
	TestFalse(TEXT("Aparece uno entero"), Dummy->GetHealth()->IsDead());
	TestTrue(TEXT("Y sin virotes"), Stuck.IsEmpty() && !Gone.IsValid());

	// De refilón por un costado (el saco tiene 20 cm de radio)
	AVesnaBolt* Graze = AVesnaBolt::Shoot(*Shooter, nullptr, FVector(100.f, 18.5f, 120.f), FVector(2200.f, 0.f, 0.f), 35.f);
	for (int32 Frame = 0; Frame < 60 && !Graze->IsStuck(); ++Frame)
	{
		Graze->Tick(Step);
	}
	TestTrue(TEXT("De refilón también muerde"), Graze->GetAttachParentActor() == Dummy
		&& FVector::Dist2D(Graze->GetTip(), Dummy->GetActorLocation()) < 18.f);

	AStaticMeshActor* Wall = World->SpawnActor<AStaticMeshActor>(FVector(0.f, 600.f, 120.f), FRotator::ZeroRotator);
	Wall->SetMobility(EComponentMobility::Movable);
	Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	AVesnaBolt* Flying = AVesnaBolt::Shoot(*Shooter, nullptr, FVector(0.f, 300.f, 120.f), FVector(0.f, 2200.f, 0.f), 35.f);
	for (int32 Frame = 0; Frame < 60 && !Flying->IsStuck(); ++Frame)
	{
		Flying->Tick(Step);
	}
	TestTrue(TEXT("En un muro también se queda"), Flying->GetAttachParentActor() == Wall && Flying->GetTip().Y > 554.f && Flying->GetTip().Y < 558.f);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVesnaHurtTest, "ConfinesSalvajes.Vesna.Golpe",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVesnaHurtTest::RunTest(const FString& Parameters)
{
	constexpr float Step = 1.f / 60.f;

	// Le den cuando le den, el pie y la contera no patinan: quietos en el suelo, y si cambian de sitio es por el aire y de uno en uno
	const FVector2D Sides[] = { FVector2D(0.f, -1.f), FVector2D(0.f, 1.f), FVector2D(1.f, 0.f), FVector2D(-1.f, 0.f) };
	int32 Case = 0;
	for (const FVector2f& Mode : { FVector2f(0.f, 0.f), FVector2f(1.f, 0.f), FVector2f(0.f, 1.f), FVector2f(1.f, 1.f) })
	{
		for (int32 Gait = 0; Gait < 3; ++Gait)
		{
			for (int32 Beat = 0; Beat < 20; ++Beat, ++Case)
			{
				FVesnaGaitState State;
				State.Draw = Mode.X;
				State.Crouch = Mode.Y;
				State.Move = Gait > 0 ? 1.f : 0.f;
				State.Run = Gait > 1 && State.Draw <= 0.f && State.Crouch <= 0.f ? 1.f : 0.f;
				State.Phase = Beat / 20.f;
				State.Time = 3.f;
				const FVesnaTargets Before = VesnaGait::Evaluate(State);
				State.Hurt.Push = Sides[Case % 4];
				FVesnaTargets Landed, Previous = Before;
				float Slid = 0.f, Both = 0.f, Jump = 0.f, Bent = 0.f, Under = 0.f;
				for (float Time = 0.f; Time < VesnaGait::HurtTime; Time += Step)
				{
					State.Hurt.Time = Time;
					const FVesnaTargets Now = VesnaGait::Evaluate(State);
					const float Foot = FVector::Dist2D(Now.Ankle, Previous.Ankle);
					const float Tip = FVector::Dist2D(Now.CrutchTip, Previous.CrutchTip);
					// Ya bajado lo que fuera en el aire
					if (Time > VesnaGait::HurtIn + Step)
					{
						if (Time < VesnaGait::HurtFootFrom)
						{
							Slid = FMath::Max3(Slid, Foot, Tip);
						}
						if (Foot > 0.6f && Tip > 0.6f)
						{
							Both = FMath::Max(Both, FMath::Min(Foot, Tip));
						}
					}
					Jump = FMath::Max(Jump, static_cast<float>(FVector::Dist(Now.PelvisOffset, Previous.PelvisOffset)));
					if (Now.Combat <= 0.f)
					{
						Bent = FMath::Max(Bent, FMath::Abs(static_cast<float>(FVector::Dist(Now.CrutchGrip, Now.CrutchTip)) - VesnaGait::CrutchLength));
					}
					Under = FMath::Max(Under, static_cast<float>(-Now.CrutchTip.Z));
					Previous = Now;
				}
				const FString Name = FString::Printf(TEXT("Golpe en arma %.0f agachada %.0f marcha %d fase %d:"), Mode.X, Mode.Y, Gait, Beat);
				TestTrue(FString::Printf(TEXT("%s apoyos quietos (%.2f)"), *Name, Slid), Slid < 0.01f);
				TestTrue(FString::Printf(TEXT("%s recoloca de uno en uno (%.2f)"), *Name, Both), Both <= 0.f);
				TestTrue(FString::Printf(TEXT("%s sin saltos de cadera (%.1f)"), *Name, Jump), Jump < 5.f);
				TestTrue(FString::Printf(TEXT("%s muleta rígida (%.2f)"), *Name, Bent), Bent < 0.15f);
				TestTrue(FString::Printf(TEXT("%s contera sobre el suelo"), *Name), Under < 0.01f);

				State.Hurt.Time = VesnaGait::HurtTime - 0.001f;
				const FVesnaTargets End = VesnaGait::Evaluate(State);
				State.Hurt.Time = -1.f;
				State.Move = State.Run = 0.f;
				const FVesnaTargets Rest = VesnaGait::Evaluate(State);
				TestTrue(FString::Printf(TEXT("%s acaba en reposo"), *Name), End.Ankle.Equals(Rest.Ankle, 0.2f)
					&& End.CrutchTip.Equals(Rest.CrutchTip, 0.2f) && End.PelvisOffset.Equals(Rest.PelvisOffset, 0.2f));
			}
		}
	}

	// Se encoge hacia el lado contrario, y de rodillas sin levantarse
	for (const float Kneel : { 0.f, 1.f })
	{
		for (const FVector2D& Push : Sides)
		{
			FVesnaGaitState State;
			State.Crouch = State.Kneel = Kneel;
			const FVesnaTargets Calm = VesnaGait::Evaluate(State);
			State.Hurt.Push = Push;
			State.Hurt.Time = 0.16f;
			const FVesnaTargets Now = VesnaGait::Evaluate(State);
			const FVector Moved = Now.PelvisOffset - Calm.PelvisOffset;
			TestTrue(TEXT("La cadera se va con el golpe"), FVector2D(Moved.X, Moved.Y).Dot(Push) > 0.5f);
			TestTrue(TEXT("Esconde la cabeza"), Now.HeadPitch > Calm.HeadPitch + 5.f);
			TestTrue(TEXT("No se levanta"), Now.PelvisOffset.Z <= Calm.PelvisOffset.Z + 0.01f && Now.CrutchLay == Calm.CrutchLay);
		}
	}

	// Corta lo que esté haciendo con el arma
	FVesnaCombat Combat;
	int32 Fired = 0;
	const auto Run = [&Combat, &Fired](float Seconds, EVesnaWeapon Weapon)
	{
		for (float Time = 0.f; Time < Seconds; Time += Step)
		{
			Fired += Combat.Update(Step, true, Weapon) ? 1 : 0;
		}
	};
	const auto Tap = [&Combat, &Run](EVesnaWeapon Weapon)
	{
		Combat.PressAttack();
		Combat.ReleaseAttack();
		Run(Step, Weapon);
	};
	Tap(EVesnaWeapon::Sword);
	Run(0.15f, EVesnaWeapon::Sword);
	Combat.Stun(VesnaGait::HurtTime);
	TestTrue(TEXT("El tajo se frena donde iba"), Combat.GetState().Rebound >= 0.f);
	Tap(EVesnaWeapon::Sword);
	Run(1.f, EVesnaWeapon::Sword);
	TestFalse(TEXT("Y un toque dado mientras tanto no se guarda"), Combat.IsBusy());

	// Cortes en distintos momentos de la recarga: antes de enganchar, tensando, ya tensada, con el virote en los dedos y ya puesto
	for (const float At : { 0.2f, 0.55f, 0.8f, 1.0f, 1.3f })
	{
		Combat = FVesnaCombat();
		Fired = 0;
		Combat.SetAimHeld(true);
		Run(0.5f, EVesnaWeapon::Crossbow);
		Tap(EVesnaWeapon::Crossbow);
		while (Combat.GetState().Attack != EVesnaAttack::Reload || Combat.GetState().Time < At)
		{
			Run(Step, EVesnaWeapon::Crossbow);
		}
		FVesnaGaitState State;
		State.Draw = 1.f;
		State.Weapon = EVesnaWeapon::Crossbow;
		State.Attack = Combat.GetState();
		FVesnaTargets Previous = VesnaGait::Evaluate(State);
		Combat.Stun(VesnaGait::HurtTime);
		const bool bSet = At >= VesnaGait::ReloadBoltSet;
		float Weight = 0.f, Left = 0.f;
		bool bAgain = false;
		for (float Time = 0.f; Time < 3.f; Time += Step)
		{
			Run(Step, EVesnaWeapon::Crossbow);
			State.Attack = Combat.GetState();
			const FVesnaTargets Now = VesnaGait::Evaluate(State);
			Weight = FMath::Max(Weight, FMath::Abs(Now.AttackWeight - Previous.AttackWeight));
			Left = FMath::Max(Left, FMath::Abs(Now.LeftOff - Previous.LeftOff));
			if (Time < VesnaGait::HurtTime - Step)
			{
				TestTrue(TEXT("Encajando no apunta ni empieza otra recarga"), State.Attack.Aim <= 1.f
					&& (State.Attack.Attack == EVesnaAttack::None || State.Attack.Cut >= 0.f));
			}
			bAgain |= Time > VesnaGait::HurtTime - Step && State.Attack.Attack == EVesnaAttack::Reload;
			if (At >= VesnaGait::ReloadDrawn)
			{
				TestTrue(TEXT("Tensada, la cuerda no se suelta"), Now.StringDraw >= 0.999f);
			}
			Previous = Now;
		}
		TestTrue(FString::Printf(TEXT("Corte en %.2f: manos sin saltos (%.2f, %.2f)"), At, Weight, Left), Weight < 0.12f && Left < 0.16f);
		TestEqual(FString::Printf(TEXT("Corte en %.2f: repite solo si faltaba el virote"), At), bAgain, !bSet);
		TestTrue(TEXT("Y acaba cargada y apuntando"), Combat.GetState().bLoaded && Combat.GetState().Aim >= 1.f);
	}

	// En el mundo: daño, invulnerabilidad, parada e inmunidad
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	// Un personaje solo recibe daño si hay reglas de juego
	World->SetGameInstance(NewObject<UGameInstance>(GEngine));
	World->SetGameMode(FURL());
	ACharacter* Character = World->SpawnActor<ACharacter>(FVector(0.f, 0.f, 96.f), FRotator::ZeroRotator);
	UCSHealthComponent* Health = NewObject<UCSHealthComponent>(Character);
	Health->GraceTime = 0.8f;
	Health->RegisterComponent();
	UVesnaStanceComponent* Stance = NewObject<UVesnaStanceComponent>(Character);
	Stance->RegisterComponent();
	Stance->WatchHealth(Health);
	const auto Hit = [Character](float Damage)
	{
		UGameplayStatics::ApplyPointDamage(Character, Damage, FVector::ForwardVector, FHitResult(), nullptr, nullptr, nullptr);
	};
	const auto Pass = [&](float Seconds)
	{
		for (float Time = 0.f; Time < Seconds; Time += Step)
		{
			static_cast<UActorComponent*>(Health)->TickComponent(Step, LEVELTICK_All, nullptr);
			static_cast<UActorComponent*>(Stance)->TickComponent(Step, LEVELTICK_All, nullptr);
		}
	};
	Hit(20.f);
	TestEqual(TEXT("Pierde vida"), Health->GetHealth(), 80.f);
	TestTrue(TEXT("Y encaja el golpe, sin andar"), Stance->IsHurt() && Stance->GetTargetSpeed() == 0.f);
	Hit(20.f);
	TestEqual(TEXT("Justo después no le entra otro"), Health->GetHealth(), 80.f);
	Stance->PressCrouch();
	TestTrue(TEXT("Encajando no se agacha"), Stance->GetPosture() == EVesnaPosture::Standing);
	Pass(0.72f);
	TestTrue(TEXT("Se rehace"), !Stance->IsHurt() && Stance->GetTargetSpeed() > 0.f);
	Pass(0.15f);
	Health->SetImmune(true);
	Hit(20.f);
	TestTrue(TEXT("Inmune (trepando) no le pasa nada"), Health->GetHealth() == 80.f && !Stance->IsHurt());
	Health->SetImmune(false);
	TestTrue(TEXT("La barra no se ve sin golpes y se va tras ellos"), UCSHealthBarComponent::Opacity(-1.f) == 0.f
		&& UCSHealthBarComponent::Opacity(1.f) == 1.f && UCSHealthBarComponent::Opacity(5.f) == 0.f);

	// El poste avisa antes de barrer, pega una vez y se frena en el cuerpo
	Health->Restore();
	Pass(1.f);
	ACSStrikingPost* Post = World->SpawnActor<ACSStrikingPost>(FVector(-90.f, 0.f, 0.f), FRotator::ZeroRotator);
	Post->Provoke();
	float Warned = 0.f, Stopped = ACSStrikingPost::EndAngle;
	for (float Time = 0.f; Time < 4.f; Time += Step)
	{
		Post->Tick(Step);
		static_cast<UActorComponent*>(Health)->TickComponent(Step, LEVELTICK_All, nullptr);
		if (Health->GetHealth() == 100.f)
		{
			Warned += Step;
		}
		else if (Stopped == ACSStrikingPost::EndAngle)
		{
			Stopped = Post->GetArmAngle();
		}
	}
	TestEqual(TEXT("Una brazada, un golpe"), Health->GetHealth(), 80.f);
	TestTrue(TEXT("Con aviso"), Warned > ACSStrikingPost::WarnTime);
	TestTrue(FString::Printf(TEXT("No la atraviesa (%.0f)"), Stopped), Stopped < 0.f);
	TestTrue(TEXT("Y vuelve a su sitio"), Post->IsResting() && FMath::IsNearlyEqual(Post->GetArmAngle(), ACSStrikingPost::RestAngle, 0.1f));

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVesnaFallTest, "ConfinesSalvajes.Vesna.Caida",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FVesnaFallTest::RunTest(const FString& Parameters)
{
	constexpr float Step = 1.f / 30.f;

	// La pose, desde cualquier postura: sin saltos, con el pie plantado hasta que la cadera llega, y tendida al final
	for (int32 Case = 0; Case < 6 * 8; ++Case)
	{
		FVesnaGaitState State;
		State.Move = Case % 6 == 1 || Case % 6 == 2 ? 1.f : 0.f;
		State.Run = Case % 6 == 2 ? 1.f : 0.f;
		State.Draw = Case % 6 == 3 ? 1.f : 0.f;
		State.Crouch = Case % 6 >= 4 ? 1.f : 0.f;
		State.Kneel = Case % 6 == 5 ? 1.f : 0.f;
		State.Phase = (Case / 6) / 8.f;
		State.Hurt.Time = VesnaGait::HurtOut;
		const FVesnaTargets Base = VesnaGait::Evaluate(State);
		FVesnaTargets Previous = VesnaFall::Pose(Base, 0.f);
		float Worst = 0.f;
		bool bPlanted = true;
		for (float Time = Step; Time < 2.f; Time += Step)
		{
			const FVesnaTargets Now = VesnaFall::Pose(Base, Time);
			if (Previous.PelvisPlaced > 0.99f)
			{
				Worst = FMath::Max(Worst, static_cast<float>(FVector::Dist(Now.PelvisGoal, Previous.PelvisGoal)));
			}
			Worst = FMath::Max(Worst, static_cast<float>(FVector::Dist(Now.Ankle, Previous.Ankle)));
			bPlanted &= Time > VesnaFall::HipDown - 0.12f || Now.Ankle.Equals(Base.Ankle, 0.01f);
			Previous = Now;
		}
		TestTrue(FString::Printf(TEXT("Caso %d: sin saltos (%.1f)"), Case, Worst), Worst < 9.f);
		TestTrue(TEXT("El pie aguanta plantado hasta que la cadera llega al suelo"), bPlanted);
		TestTrue(TEXT("Acaba tendida de lado sobre la izquierda"), Previous.PelvisPlaced >= 1.f && Previous.PelvisRoll > 70.f
			&& Previous.PelvisGoal.Z < 24.f && Previous.LimpRight.Weight >= 1.f && Previous.LimpLeft.Weight >= 1.f);
	}

	// En el mundo: cae, no atiende a nada, y reaparece en el último punto de control con la vida entera
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->SetGameInstance(NewObject<UGameInstance>(GEngine));
	World->SetGameMode(FURL());
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	const auto Block = [World, Cube](const FVector& At, const FVector& Size)
	{
		AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(At, FRotator::ZeroRotator);
		Actor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Actor->GetStaticMeshComponent()->SetStaticMesh(Cube);
		Actor->SetActorScale3D(Size / 100.f);
	};
	Block(FVector(0.f, 0.f, -50.f), FVector(2000.f, 2000.f, 100.f));
	ACharacter* Character = World->SpawnActor<ACharacter>(FVector(0.f, 0.f, 96.f), FRotator::ZeroRotator);
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	UCSHealthComponent* Health = NewObject<UCSHealthComponent>(Character);
	Health->RegisterComponent();
	UVesnaStanceComponent* Stance = NewObject<UVesnaStanceComponent>(Character);
	Stance->RegisterComponent();
	UVesnaFallComponent* Fall = NewObject<UVesnaFallComponent>(Character);
	Fall->RegisterComponent();
	Stance->WatchHealth(Health);
	Fall->WatchHealth(Health);
	Fall->SetCheckpoint(FVector(0.f, 0.f, 98.f), 0.f);

	ACSCheckpoint* Checkpoint = World->SpawnActor<ACSCheckpoint>(FVector(400.f, 100.f, 120.f), FRotator(0.f, 90.f, 0.f));
	Checkpoint->Reach(Character);
	TestTrue(TEXT("El punto de control queda de pie sobre el suelo"), Fall->GetCheckpoint().Equals(FVector(400.f, 100.f, 90.f), 3.f));

	const auto Die = [&]()
	{
		UGameplayStatics::ApplyPointDamage(Character, 500.f, FVector::ForwardVector, FHitResult(), nullptr, nullptr, nullptr);
	};
	const auto Pass = [&](float Seconds)
	{
		for (float Time = 0.f; Time < Seconds; Time += Step)
		{
			static_cast<UActorComponent*>(Fall)->TickComponent(Step, LEVELTICK_All, nullptr);
			static_cast<UActorComponent*>(Stance)->TickComponent(Step, LEVELTICK_All, nullptr);
		}
	};
	Die();
	TestTrue(TEXT("Sin vida, cae"), Fall->IsDown());
	Pass(1.f);
	Stance->DrawWeapon(EVesnaWeapon::Sword);
	Stance->PressCrouch();
	TestTrue(TEXT("Caída no atiende a nada"), Fall->IsDown() && Stance->GetStance() == EVesnaStance::Movement
		&& Stance->GetPosture() == EVesnaPosture::Standing);
	TestEqual(TEXT("Sin nada alrededor, cae sin girarse"), Fall->GetTurn(), 0.f);
	Checkpoint->Reach(Character);
	Pass(UVesnaFallComponent::RespawnAt);
	TestTrue(TEXT("Reaparece en el punto de control, en pie y con la vida entera"), !Fall->IsDown() && !Health->IsDead()
		&& Health->GetHealth() == 100.f && Character->GetActorLocation().Equals(Fall->GetCheckpoint(), 1.f)
		&& FMath::IsNearlyEqual(Character->GetActorRotation().Yaw, 90.f, 0.1f));
	Stance->DrawWeapon(EVesnaWeapon::Sword);
	TestTrue(TEXT("Y vuelve a atender"), Stance->GetStance() == EVesnaStance::Combat);

	// Con una pared donde iba a caer, se gira hacia el hueco
	Character->SetActorLocationAndRotation(FVector(-500.f, 0.f, 98.f), FRotator::ZeroRotator);
	Block(FVector(-500.f + 85.f, 0.f, 100.f), FVector(20.f, 160.f, 200.f));
	Die();
	Pass(1.f);
	TestTrue(FString::Printf(TEXT("Junto a una pared cae hacia otro lado (%.0f)"), Fall->GetTurn()), Fall->GetTurn() != 0.f);
	Pass(UVesnaFallComponent::RespawnAt);
	TestTrue(TEXT("Y reaparece otra vez"), !Fall->IsDown() && !Health->IsDead());

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVesnaDragTest, "ConfinesSalvajes.Vesna.Arrastre",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FVesnaDragTest::RunTest(const FString& Parameters)
{
	using VesnaDrag::ETool;
	constexpr float Step = 1.f / 30.f;

	for (const ETool Tool : { ETool::Crutch, ETool::Sword, ETool::Crossbow })
	{
		FVesnaGaitState Gait;
		Gait.Draw = Tool == ETool::Crutch ? 0.f : 1.f;
		const FVesnaTargets Base = VesnaGait::Evaluate(Gait);
		const FString Case = Tool == ETool::Crutch ? TEXT("Con la muleta") : Tool == ETool::Sword ? TEXT("Con la espada") : TEXT("Con la ballesta");
		const bool bShot = Tool == ETool::Crossbow;
		const float BlowTime = bShot ? VesnaDrag::ShotTime : VesnaDrag::SwingTime;

		// Cae, forcejea, da un golpe, la sueltan y se levanta
		VesnaDrag::FState State;
		State.Tool = Tool;
		FVesnaTargets Previous = VesnaDrag::Pose(Base, State);
		float Jump = 0.f, Whip = 0.f, Lowest = BIG_NUMBER, Slid = 0.f, Short = BIG_NUMBER, Long = 0.f, Missed = BIG_NUMBER;
		for (float Time = Step; Time < 3.f + VesnaDrag::RiseTime; Time += Step)
		{
			State.Time = Time;
			State.Swing = Time >= 1.5f && Time < 1.5f + BlowTime ? Time - 1.5f : -1.f;
			State.Rise = Time >= 3.f ? Time - 3.f : -1.f;
			const FVesnaTargets Now = VesnaDrag::Pose(Base, State);
			if (Now.PelvisPlaced > 0.5f && Previous.PelvisPlaced > 0.5f)
			{
				Jump = FMath::Max(Jump, static_cast<float>(FVector::Dist(Now.PelvisGoal, Previous.PelvisGoal)));
			}
			if (Now.ClimbRight.Weight > 0.9f && Previous.ClimbRight.Weight > 0.9f)
			{
				const float Moved = static_cast<float>(FVector::Dist(Now.ClimbRight.Grip, Previous.ClimbRight.Grip));
				// El golpe es un latigazo; lo demás, despacio
				(State.Swing >= 0.f ? Whip : Jump) = FMath::Max(State.Swing >= 0.f ? Whip : Jump, Moved);
			}
			Previous = Now;

			if (State.Rise < 0.f && Time > VesnaDrag::FallTime)
			{
				// El tobillo no se mueve de donde lo tienen cogido y nada baja del suelo
				Slid = FMath::Max(Slid, static_cast<float>(FVector::Dist(Now.Ankle, FVector(9.f, 0.f, VesnaDrag::HookedAnkle))));
				Lowest = FMath::Min3(Lowest, static_cast<float>(Now.PelvisGoal.Z) - 17.f, static_cast<float>(Now.ClimbRight.Grip.Z) - 5.f);
				Lowest = FMath::Min(Lowest, static_cast<float>(Now.CrutchTip.Z));
				TestTrue(Case + TEXT(": la mano derecha no suelta lo que lleva"), Now.ClimbRight.Weight > 0.99f);
			}
			if (Tool == ETool::Crutch && Time > VesnaDrag::FallTime && Now.ClimbRight.Weight > 0.99f)
			{
				const float Reach = static_cast<float>(FVector::Dist(Now.ClimbRight.Grip, Now.CrutchTip));
				Short = FMath::Min(Short, Reach);
				Long = FMath::Max(Long, Reach);
			}
		}
		TestTrue(FString::Printf(TEXT("%s: sin saltos (%.0f cm; golpeando %.0f)"), *Case, Jump, Whip), Jump < 14.f && Whip < 50.f);
		TestTrue(FString::Printf(TEXT("%s: el pie no resbala del garfio (%.1f cm)"), *Case, Slid), Slid < 0.1f);
		TestTrue(FString::Printf(TEXT("%s: nada atraviesa el suelo (%.1f cm)"), *Case, Lowest), Lowest > -0.1f);
		if (Tool == ETool::Crutch)
		{
			TestTrue(FString::Printf(TEXT("La muleta sigue en la mano a su medida (%.0f a %.0f cm)"), Short, Long), Short > 83.f && Long < 100.f);
		}
		TestTrue(Case + TEXT(": acaba en pie, como estaba"), Previous.PelvisPlaced < 0.01f && Previous.ClimbRight.Weight < 0.01f
			&& Previous.Ankle.Equals(Base.Ankle, 0.5f) && Previous.CrutchTip.Equals(Base.CrutchTip, 1.f));

		// El golpe llega adonde está el brazo
		State = VesnaDrag::FState();
		State.Tool = Tool;
		State.Time = 2.f;
		State.Swing = bShot ? VesnaDrag::ShotHit : VesnaDrag::SwingHit;
		for (const FVector& Mark : { FVector(9.f, 42.f, 42.f), FVector(22.f, 38.f, 34.f), FVector(0.f, 48.f, 52.f) })
		{
			State.Mark = Mark;
			const FVesnaTargets Hit = VesnaDrag::Pose(Base, State);
			const FVesnaClimbHand& Hand = Hit.ClimbRight;
			if (bShot)
			{
				const float Off = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(Hand.Fingers, (Mark - Hand.Grip).GetSafeNormal())));
				TestTrue(FString::Printf(TEXT("%s: apunta al brazo (%.1f grados)"), *Case, Off), Off < 3.f);
				continue;
			}
			const FVector End = Tool == ETool::Crutch ? Hit.CrutchTip : Hand.Grip + Hand.Thumb * 70.f;
			Missed = FMath::PointDistToSegment(Mark, Hand.Grip, End);
			TestTrue(FString::Printf(TEXT("%s: da en el brazo (a %.1f cm)"), *Case, Missed), Missed < 3.f);
		}

		// Una herida la sacude; sin vida deja de forcejear
		State = VesnaDrag::FState();
		State.Tool = Tool;
		State.Time = 2.f;
		const FVesnaTargets Calm = VesnaDrag::Pose(Base, State);
		State.Pain = 0.1f;
		const FVesnaTargets Sore = VesnaDrag::Pose(Base, State);
		TestTrue(Case + TEXT(": la herida se le nota"), Sore.SpinePitch > Calm.SpinePitch + 10.f && Sore.Ankle.Equals(Calm.Ankle, 0.1f));
		State.Pain = -1.f;
		State.Limp = 2.f;
		const FVesnaTargets Slack = VesnaDrag::Pose(Base, State);
		State.Time = 2.4f;
		const FVesnaTargets Later = VesnaDrag::Pose(Base, State);
		TestTrue(Case + TEXT(": sin vida, quieta y sin soltar"), FMath::IsNearlyEqual(Slack.SpineRoll, Later.SpineRoll, 0.01f)
			&& FMath::IsNearlyEqual(Slack.StumpFlex, Later.StumpFlex, 0.01f) && Later.ClimbRight.Weight > 0.99f);
		TestTrue(Case + TEXT(": desfallecida, la mano llega al suelo sin atravesarlo"), Later.ClimbRight.Grip.Z < 18.f && Later.ClimbRight.Grip.Z > 5.f
			&& Later.CrutchTip.Z > -0.1f && Later.HeadPitch > Calm.HeadPitch + 20.f);
	}

	// Enganchada pierde vida, y si se queda sin ella no cae ahí mismo: se la lleva y reaparece
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->SetGameInstance(NewObject<UGameInstance>(GEngine));
	World->SetGameMode(FURL());
	ACharacter* Character = World->SpawnActor<ACharacter>(FVector(200.f, 0.f, 98.f), FRotator::ZeroRotator);
	const auto Add = [Character](auto* Component)
	{
		Component->RegisterComponent();
		return Component;
	};
	UVesnaStanceComponent* Stance = Add(NewObject<UVesnaStanceComponent>(Character));
	UCSHealthComponent* Health = NewObject<UCSHealthComponent>(Character);
	Health->GraceTime = 0.8f;
	Add(Health);
	UVesnaFallComponent* Fall = Add(NewObject<UVesnaFallComponent>(Character));
	UVesnaDragComponent* Drag = Add(NewObject<UVesnaDragComponent>(Character));
	Stance->WatchHealth(Health);
	Fall->WatchHealth(Health);
	Fall->SetCheckpoint(FVector(600.f, 0.f, 98.f), 0.f);
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	ACSHurgador* Hurgador = World->SpawnActor<ACSHurgador>(FVector::ZeroVector, FRotator::ZeroRotator);

	const auto Hit = [Character](float Damage)
	{
		UGameplayStatics::ApplyPointDamage(Character, Damage, FVector::ForwardVector, FHitResult(), nullptr, nullptr, nullptr);
	};
	Hit(10.f);
	Drag->Seize(*Hurgador);
	TestTrue(FString::Printf(TEXT("El garfio hiere aunque venga de otro golpe (%.0f)"), Health->GetHealth()),
		Drag->IsSeized() && FMath::IsNearlyEqual(Health->GetHealth(), 90.f - Hurgador->BiteDamage));
	const float Bitten = Health->GetHealth();
	Hit(30.f);
	TestEqual(TEXT("Enganchada, lo demás no le hace nada"), Health->GetHealth(), Bitten);
	Health->Wound(500.f);
	TestTrue(TEXT("Sin vida sigue enganchada, sin caer ahí mismo"), Health->IsDead() && Drag->IsSeized() && !Fall->IsDown());
	for (float Time = 0.f; Time < 4.f; Time += Step)
	{
		static_cast<UActorComponent*>(Drag)->TickComponent(Step, LEVELTICK_All, nullptr);
	}
	TestTrue(TEXT("Y reaparece en el punto de control con la vida entera"), !Drag->IsSeized() && !Health->IsDead()
		&& Health->GetHealth() == 100.f && Character->GetActorLocation().Equals(Fall->GetCheckpoint(), 1.f));

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVesnaBootTest, "ConfinesSalvajes.Vesna.Bota",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVesnaBootTest::RunTest(const FString& Parameters)
{
	constexpr float Step = 1.f / 60.f;
	const FVesnaTargets Base = VesnaGait::Evaluate(FVesnaGaitState());

	// Empieza y acaba de pie, como estaba
	for (const float End : { 0.f, VesnaBoot::Total })
	{
		const FVesnaTargets Pose = VesnaBoot::Pose(Base, End);
		TestTrue(FString::Printf(TEXT("En %.1f s está en pie"), End), Pose.PelvisPlaced < 0.01f && Pose.Ankle.Equals(Base.Ankle, 0.1f)
			&& Pose.ClimbRight.Weight < 0.01f && Pose.ClimbLeft.Weight < 0.01f && Pose.CrutchTip.Equals(Base.CrutchTip, 0.5f));
	}

	// La bota que sale es la que llevaba: mismo sitio y mismo giro
	{
		const FTransform Worn = VesnaBoot::OnFoot(VesnaBoot::Pose(Base, VesnaBoot::Detach - 0.001f));
		const FTransform Out = VesnaBoot::Boot(Base, VesnaBoot::Detach);
		TestTrue(FString::Printf(TEXT("Sale desde el pie sin saltar (%.1f cm)"), FVector::Dist(Worn.GetLocation(), Out.GetLocation())),
			Worn.GetLocation().Equals(Out.GetLocation(), 0.6f)
			&& FMath::RadiansToDegrees(Worn.GetRotation().AngularDistance(Out.GetRotation())) < 5.f);
	}

	FVesnaTargets Last = VesnaBoot::Pose(Base, 0.f);
	FTransform LastBoot = VesnaBoot::Boot(Base, VesnaBoot::Detach);
	float Ankle = 0.f, Pelvis = 0.f, Right = 0.f, Left = 0.f, Boot = 0.f, Held = 0.f, Low = 100.f, Short = 87.f, Long = 87.f, Handover = 0.f;
	for (float Time = Step; Time <= VesnaBoot::Total; Time += Step)
	{
		const FVesnaTargets Pose = VesnaBoot::Pose(Base, Time);
		Ankle = FMath::Max(Ankle, FVector::Dist(Pose.Ankle, Last.Ankle));
		Pelvis = FMath::Max(Pelvis, FVector::Dist(Pose.PelvisGoal, Last.PelvisGoal) * (Last.PelvisPlaced > 0.99f ? 1.f : 0.f));
		if (Last.ClimbRight.Weight > 0.99f && Pose.ClimbRight.Weight > 0.99f)
		{
			Right = FMath::Max(Right, FVector::Dist(Pose.ClimbRight.Grip, Last.ClimbRight.Grip));
			Left = FMath::Max(Left, FVector::Dist(Pose.ClimbLeft.Grip, Last.ClimbLeft.Grip));
		}
		// El extremo de arriba de la muleta: la mano, o donde quedó tumbada
		const auto Top = [](const FVesnaTargets& T) { return T.CrutchLay > 0.5f ? T.LaidTop : T.ClimbRight.Grip; };
		const auto Tip = [](const FVesnaTargets& T) { return T.CrutchLay > 0.5f ? T.LaidTip : T.CrutchTip; };
		if (Pose.ClimbRight.Weight > 0.99f && Last.ClimbRight.Weight > 0.99f)
		{
			Handover = FMath::Max3(Handover, static_cast<float>(FVector::Dist(Top(Pose), Top(Last))), 0.f);
			const float Stretch = FVector::Dist(Top(Pose), Tip(Pose));
			Short = FMath::Min(Short, Stretch);
			Long = FMath::Max(Long, Stretch);
		}
		if (Time >= VesnaBoot::Detach)
		{
			const FTransform At = VesnaBoot::Boot(Base, Time);
			Boot = FMath::Max(Boot, FVector::Dist(At.GetLocation(), LastBoot.GetLocation()));
			LastBoot = At;
			for (const FVector& Corner : { FVector(0.f, -6.f, -7.4f), FVector(0.f, 23.f, -7.4f), FVector(0.f, 6.f, 45.f) })
			{
				Low = FMath::Min(Low, static_cast<float>(At.TransformPosition(Corner).Z));
			}
			if (Time <= VesnaBoot::Down)
			{
				// La lleva en la izquierda, cogida por la boca
				Held = FMath::Max(Held, static_cast<float>(FVector::Dist(At.InverseTransformPosition(Pose.ClimbLeft.Grip), FVector(9.5f, 3.f, 33.f))));
			}
		}
		const bool bPulling = Time >= VesnaBoot::Detach && Time < VesnaBoot::Pulled;
		if (!bPulling && Pose.FootScale != 1.f)
		{
			AddError(FString::Printf(TEXT("El pie solo se recoge dentro de la bota (%.2f s)"), Time));
		}
		Last = Pose;
	}
	TestTrue(FString::Printf(TEXT("El pie no salta (%.1f cm)"), Ankle), Ankle < 3.f);
	TestTrue(FString::Printf(TEXT("La cadera no salta (%.1f cm)"), Pelvis), Pelvis < 2.f);
	TestTrue(FString::Printf(TEXT("Las manos no saltan (%.1f y %.1f cm)"), Right, Left), Right < 4.f && Left < 4.f);
	TestTrue(FString::Printf(TEXT("La muleta no salta al soltarla ni al cogerla (%.1f cm)"), Handover), Handover < 4.f);
	TestTrue(FString::Printf(TEXT("La muleta no cambia de largo más de lo que da (%.0f a %.0f cm)"), Short, Long), Short > 83.f && Long < 100.f);
	TestTrue(FString::Printf(TEXT("La bota no salta (%.1f cm)"), Boot), Boot < 4.f);
	TestTrue(FString::Printf(TEXT("La bota no atraviesa el suelo (%.1f cm)"), Low), Low > -1.f);
	TestTrue(FString::Printf(TEXT("La mano no suelta la bota mientras la lleva (%.1f cm)"), Held), Held < 0.5f);
	const FTransform Rest = VesnaBoot::Boot(Base, VesnaBoot::Total);
	TestTrue(TEXT("Queda de pie en el suelo a su izquierda"), Rest.GetLocation().Equals(VesnaBoot::RestAt, 0.1f)
		&& Rest.GetRotation().GetUpVector().Z > 0.999f);

	// En un mundo: se la quita, queda con la piel al aire y la bota en el suelo; se la pone; de lejos no
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	ACharacter* Character = World->SpawnActor<ACharacter>(FVector(0.f, 0.f, 98.f), FRotator::ZeroRotator);
	const auto Add = [Character](auto* Component)
	{
		Component->RegisterComponent();
		return Component;
	};
	UVesnaStanceComponent* Stance = Add(NewObject<UVesnaStanceComponent>(Character));
	UVesnaBootComponent* Changer = Add(NewObject<UVesnaBootComponent>(Character));
	const auto Run = [Changer](float Seconds)
	{
		for (float Time = 0.f; Time < Seconds; Time += Step)
		{
			static_cast<UActorComponent*>(Changer)->TickComponent(Step, LEVELTICK_All, nullptr);
		}
	};
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Changer->Press();
	TestTrue(TEXT("Al empezar queda sin atender a lo demás"), Changer->IsBusy() && Stance->IsLocked());
	Run(VesnaBoot::Detach - 0.2f);
	TestFalse(TEXT("Con la bota aún puesta no tiene piel al aire"), Character->ActorHasTag(ACSHurgador::BareSkinTag));
	Run(VesnaBoot::Total);
	TestTrue(TEXT("Descalza: en pie, libre, con la piel al aire"), Changer->IsBare() && !Changer->IsBusy() && !Stance->IsLocked()
		&& Character->ActorHasTag(ACSHurgador::BareSkinTag));
	const FVector Dropped = Changer->GetBootTransform().GetLocation();
	Character->SetActorLocation(FVector(UVesnaBootComponent::PickupRange + 60.f, 0.f, 98.f));
	Changer->Press();
	TestFalse(TEXT("De lejos no se la pone"), Changer->IsBusy());
	TestTrue(TEXT("La bota se queda donde la dejó"), Changer->GetBootTransform().GetLocation().Equals(Dropped, 0.1f));
	Character->SetActorLocation(FVector(0.f, 0.f, 98.f));
	Changer->Press();
	Run(VesnaBoot::Total + 1.f);
	TestTrue(TEXT("Calzada otra vez"), !Changer->IsBare() && !Changer->IsBusy() && !Character->ActorHasTag(ACSHurgador::BareSkinTag));
	Changer->Press();
	Run(VesnaBoot::Total);
	Stance->Revive();
	TestTrue(TEXT("Al reaparecer vuelve calzada"), !Changer->IsBare() && !Character->ActorHasTag(ACSHurgador::BareSkinTag));

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVesnaBurnTest, "ConfinesSalvajes.Vesna.Quema",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVesnaBurnTest::RunTest(const FString& Parameters)
{
	constexpr float Step = 1.f / 60.f;
	const FVesnaGaitState Idle;
	const FVesnaTargets Base = VesnaGait::Evaluate(Idle);

	// Empieza y acaba de pie, como estaba
	for (const float End : { 0.f, VesnaBurn::Total })
	{
		const FVesnaTargets Pose = VesnaBurn::Pose(Idle, End);
		TestTrue(FString::Printf(TEXT("En %.1f s está en pie"), End), Pose.PelvisOffset.Equals(Base.PelvisOffset, 0.1f)
			&& Pose.ClimbRight.Weight < 0.01f && Pose.ClimbLeft.Weight < 0.01f && Pose.CrutchTip.Equals(Base.CrutchTip, 0.5f)
			&& VesnaBurn::Forward(End) < 0.001f);
	}

	FVesnaTargets Last = VesnaBurn::Pose(Idle, 0.f);
	FTransform LastBundle, LastCord;
	VesnaBurn::Bundle(VesnaBurn::Reached, LastBundle, LastCord);
	float Pelvis = 0.f, Right = 0.f, Left = 0.f, Tip = 0.f, Moved = 0.f, Held = 0.f, Pushing = 0.f, Ahead = -1000.f;
	for (float Time = Step; Time <= VesnaBurn::Total; Time += Step)
	{
		const FVesnaTargets Pose = VesnaBurn::Pose(Idle, Time);
		Pelvis = FMath::Max(Pelvis, static_cast<float>(FVector::Dist(Pose.PelvisOffset, Last.PelvisOffset)));
		// El eslabón golpea deprisa: ahí no se mide
		const bool bStriking = Time > VesnaBurn::Ready && Time < VesnaBurn::Strike2 + 0.12f;
		if (!bStriking && Pose.ClimbRight.Weight > 0.99f && Last.ClimbRight.Weight > 0.99f)
		{
			Right = FMath::Max(Right, static_cast<float>(FVector::Dist(Pose.ClimbRight.Grip, Last.ClimbRight.Grip)));
		}
		if (Pose.ClimbLeft.Weight > 0.99f && Last.ClimbLeft.Weight > 0.99f)
		{
			Left = FMath::Max(Left, static_cast<float>(FVector::Dist(Pose.ClimbLeft.Grip, Last.ClimbLeft.Grip)));
		}
		Tip = FMath::Max(Tip, static_cast<float>(FVector::Dist(Pose.CrutchTip, Last.CrutchTip)));
		if (Pose.CrutchLay >= 1.f)
		{
			Ahead = FMath::Max3(Ahead, static_cast<float>(Pose.LaidTip.Y), static_cast<float>(Pose.LaidTop.Y));
		}
		if (Time > VesnaBurn::Reached && Time <= VesnaBurn::Swallowed)
		{
			FTransform Bundle, Cord;
			VesnaBurn::Bundle(Time, Bundle, Cord);
			if (Time < VesnaBurn::Pushed)
			{
				Moved = FMath::Max(Moved, static_cast<float>(FVector::Dist(Bundle.GetLocation(), LastBundle.GetLocation())));
			}
			// Mientras lo lleva, la mano en el nudo; posado no se mueve solo
			if (Time <= VesnaBurn::Placed)
			{
				Held = FMath::Max(Held, static_cast<float>(FVector::Dist(Cord.GetLocation(), Pose.ClimbLeft.Grip)));
			}
			else if (Time >= VesnaBurn::Gripped && Time <= VesnaBurn::Pushed)
			{
				Pushing = FMath::Max(Pushing, static_cast<float>(FVector::Dist(Cord.GetLocation(), Pose.ClimbRight.Grip)));
			}
			else if (Time > VesnaBurn::Placed + Step && Time < VesnaBurn::Gripped)
			{
				if (!Bundle.GetLocation().Equals(LastBundle.GetLocation(), 0.01f))
				{
					AddError(FString::Printf(TEXT("Posado, el hato no se mueve (%.2f s)"), Time));
				}
			}
			LastBundle = Bundle;
		}
		Last = Pose;
	}
	TestTrue(FString::Printf(TEXT("La cadera no salta (%.1f cm)"), Pelvis), Pelvis < 3.f);
	TestTrue(FString::Printf(TEXT("Las manos no saltan (%.1f y %.1f cm)"), Right, Left), Right < 6.f && Left < 6.f);
	TestTrue(FString::Printf(TEXT("La contera no salta (%.1f cm)"), Tip), Tip < 9.f);
	TestTrue(FString::Printf(TEXT("El hato no salta mientras lo lleva o lo empuja (%.1f cm)"), Moved), Moved < 4.f);
	TestTrue(FString::Printf(TEXT("La mano no suelta el nudo al llevarlo ni al empujarlo (%.1f y %.1f cm)"), Held, Pushing), Held < 3.f && Pushing < 8.f);
	TestTrue(FString::Printf(TEXT("La muleta queda tumbada hacia atrás, lejos de la boca (%.0f cm por delante)"), Ahead), Ahead < 25.f);
	{
		FVesnaTargets Hit = VesnaBurn::Pose(Idle, VesnaBurn::Strike2);
		FTransform Flint, Steel, Bundle, Cord;
		VesnaBurn::Tools(Hit, Flint, Steel);
		const float Gap = FVector::Dist(Steel.TransformPosition(FVector(5.f, 0.f, 0.f)), Flint.GetLocation());
		TestTrue(FString::Printf(TEXT("El eslabón llega al pedernal (%.1f cm)"), Gap), Gap < 7.f);
		TestTrue(TEXT("Prende con el segundo golpe, no antes"), VesnaBurn::Fire(VesnaBurn::Strike2) <= 0.f
			&& VesnaBurn::Fire(VesnaBurn::Swallowed) > 0.99f);
		VesnaBurn::Bundle(VesnaBurn::Swallowed, Bundle, Cord);
		TestTrue(FString::Printf(TEXT("Acaba dentro de la boca, bajo el suelo (a %.0f cm por delante y %.0f de alto)"),
			Bundle.GetLocation().Y, Bundle.GetLocation().Z), Bundle.GetLocation().Y > VesnaBurn::StandOff - VesnaBurn::Lean + 10.f
			&& Bundle.GetLocation().Z < -10.f);
	}

	// En un mundo: solo con el Hurgador herido; va a un costado sin pisar la boca, lo prende y se queda sin hato
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(0.f, 0.f, -50.f), FRotator::ZeroRotator);
	Floor->SetMobility(EComponentMobility::Movable);
	Floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Floor->SetActorScale3D(FVector(30.f, 30.f, 1.f));
	ACSHurgador* Hurgador = World->SpawnActor<ACSHurgador>();
	ACharacter* Character = World->SpawnActor<ACharacter>(FVector(-230.f, 0.f, 96.f), FRotator::ZeroRotator);
	const auto Add = [Character](auto* Component)
	{
		Component->RegisterComponent();
		return Component;
	};
	UVesnaStanceComponent* Stance = Add(NewObject<UVesnaStanceComponent>(Character));
	UVesnaBurnComponent* Burner = Add(NewObject<UVesnaBurnComponent>(Character));
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Burner->Press();
	TestTrue(TEXT("Con el Hurgador al acecho no hace nada"), !Burner->IsBusy() && !Stance->IsLocked() && Burner->HasBundle());

	// Herido: se ha librado a golpes y se ha escondido
	FHurgadorMind Mind;
	for (float Time = 0.f; Time < 12.f; Time += Step)
	{
		Mind.Tick(Step, true, FVector(180.f, 0.f, 0.f));
		if (Mind.HasStruck())
		{
			Mind.Seize();
			break;
		}
	}
	Mind.Hit(FHurgadorMind::HitsToRelease);
	for (float Time = 0.f; Time < FHurgadorMind::ReleaseTime + FHurgadorMind::RetreatTime + 0.2f; Time += Step)
	{
		Mind.Tick(Step, true, FVector(180.f, 0.f, 0.f));
	}
	TestTrue(TEXT("Tras soltarla a golpes se esconde herido"), Mind.IsWounded());
	{
		FHurgadorMind Late = Mind;
		for (float Time = 0.f; Time < FHurgadorMind::WoundedTime - 0.6f; Time += Step)
		{
			Late.Tick(Step, true, FVector(180.f, 0.f, 0.f));
		}
		TestTrue(TEXT("A los once segundos sigue herido"), Late.IsWounded());
		for (float Time = 0.f; Time < 1.f; Time += Step)
		{
			Late.Tick(Step, true, FVector(180.f, 0.f, 0.f));
		}
		TestFalse(TEXT("Pasados doce vuelve en sí"), Late.IsWounded());
		FHurgadorMind Kept = Mind;
		Kept.HoldStill(true);
		for (float Time = 0.f; Time < 20.f; Time += Step)
		{
			Kept.Tick(Step, true, FVector(180.f, 0.f, 0.f));
		}
		TestTrue(TEXT("Empezada la quema, no vuelve en sí"), Kept.IsWounded());
		Kept.Ignite();
		Kept.HoldStill(false);
		for (float Time = 0.f; Time < 20.f; Time += Step)
		{
			Kept.Tick(Step, true, FVector(180.f, 0.f, 0.f));
		}
		TestEqual(TEXT("Con el fuego dentro no vuelve a asomar: muere"), Kept.GetState(), EHurgadorState::Burnt);
	}

	// El sitio: a un costado o por detrás, a su distancia del borde y mirando a la boca
	{
		const float Around = HurgadorShape::Outside(FVector2D(HurgadorShape::Around(PI, VesnaBurn::StandOff)));
		TestTrue(FString::Printf(TEXT("El contorno apartado queda a su distancia (%.1f cm)"), Around), FMath::IsNearlyEqual(Around, VesnaBurn::StandOff, 1.f));
		TestTrue(TEXT("El centro de la boca cae dentro"), HurgadorShape::Outside(FVector2D::ZeroVector) < -30.f);
	}

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
