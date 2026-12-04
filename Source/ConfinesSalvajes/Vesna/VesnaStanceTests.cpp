// Confines Salvajes

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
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

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
