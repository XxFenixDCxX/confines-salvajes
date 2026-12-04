// Confines Salvajes

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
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

#endif // WITH_DEV_AUTOMATION_TESTS
