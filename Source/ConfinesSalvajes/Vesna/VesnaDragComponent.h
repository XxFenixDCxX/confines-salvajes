// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Vesna/VesnaDrag.h"
#include "VesnaDragComponent.generated.h"

class ACSHurgador;

/**
 *  Cuando el Hurgador engancha a Vesna: la lleva del tobillo, convierte el botón de atacar en golpes al brazo
 *  y, según acabe, la levanta o deja que se la trague, y entonces reaparece en el último punto de control.
 */
UCLASS(ClassGroup = (Vesna), meta = (BlueprintSpawnableComponent))
class CONFINESSALVAJES_API UVesnaDragComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVesnaDragComponent();

	/** En el suelo, viva y sin nada entre manos que lo impida */
	bool CanBeSeized() const;
	/** Dónde tiene el tobillo, en el mundo */
	FVector GetFootLocation() const;
	void Seize(ACSHurgador& Captor);

	/** Desde que la enganchan hasta que vuelve a estar en pie (o reaparece) */
	UFUNCTION(BlueprintPure, Category = "Vesna")
	bool IsSeized() const { return bSeized; }

	/** El botón de atacar mientras la arrastran */
	void Strike();

	const VesnaDrag::FState& GetState() const { return State; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void BeginPlay() override;

private:

	/** Cuánto lleva girada y enganchada, de 0 a 1 */
	static float Smooth(float Time);
	/** Coloca a Vesna para que el tobillo quede en Foot */
	void PlaceByFoot(const FVector& Foot);
	void Rise(float DeltaTime);
	void Finish();
	void Wound(float Damage);
	void GiveUpIfDead();
	void Devoured(float DeltaTime);

	TWeakObjectPtr<ACSHurgador> Hurgador;
	VesnaDrag::FState State;
	bool bSeized = false;
	bool bBlowLanded = false;
	/** Pulsado mientras daba el golpe anterior */
	bool bAnotherBlow = false;
	/** Desde que se la traga; negativo mientras no */
	float Gone = -1.f;
	FVector FootAtStart = FVector::ZeroVector;
	FVector Foot = FVector::ZeroVector;
	float HeightAtStart = 0.f;
	/** Altura del garfio al llegar a la boca */
	float HookAtMouth = 0.f;
	float YawAtStart = 0.f, Yaw = 0.f;
	/** Desde dónde y hasta dónde se aparta arrastrándose antes de levantarse */
	FVector RiseFrom = FVector::ZeroVector, RiseTo = FVector::ZeroVector;
};
