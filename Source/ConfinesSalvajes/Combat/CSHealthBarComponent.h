// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CSHealthBarComponent.generated.h"

class SWidget;

/**
 *  Barra de vida pequeña, abajo a la izquierda, que solo aparece al recibir daño y se va al rato.
 *  Provisional y sencilla: el HUD se hará más adelante.
 */
UCLASS(ClassGroup = (Confines), meta = (BlueprintSpawnableComponent))
class CONFINESSALVAJES_API UCSHealthBarComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UCSHealthBarComponent();

	/** Opacidad cuando han pasado Since segundos desde el último golpe (negativo: no ha habido ninguno) */
	static float Opacity(float Since);

	/** Fracción de vida que se ve, y la que se acaba de perder, que se va vaciando */
	float GetShown() const { return Shown; }
	float GetLost() const { return Lost; }
	float GetOpacity() const { return Opacity(SinceHit); }

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	void HandleDamaged(float Damage, const FVector& Direction);

	TSharedPtr<SWidget> Widget;
	float SinceHit = -1.f;
	float Shown = 1.f;
	float Lost = 1.f;
};
