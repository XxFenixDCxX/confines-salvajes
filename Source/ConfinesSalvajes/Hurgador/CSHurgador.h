// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Hurgador/HurgadorPose.h"
#include "CSHurgador.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 *  La madriguera y su Hurgador. El frente del actor (+X) es la punta de la lágrima, por donde entran los surcos.
 *  Está oculto hasta que nota piel desnuda cerca: entonces tiembla la tierra, asoma y tantea.
 *  De momento no agarra ni choca con nada.
 */
UCLASS()
class CONFINESSALVAJES_API ACSHurgador : public AActor
{
	GENERATED_BODY()

public:

	ACSHurgador();

	virtual void Tick(float DeltaSeconds) override;

	/** Un peón con esta etiqueta va enseñando piel */
	static const FName BareSkinTag;

	/** A qué distancia nota la piel (cm) */
	UPROPERTY(EditAnywhere, Category = "Hurgador", meta = (ClampMin = 0))
	float NoticeRange = 550.f;

	/** Para pruebas: nota a quien se acerque, vaya como vaya */
	UPROPERTY(EditAnywhere, Category = "Hurgador")
	bool bSensesAnyone = false;

	const FHurgadorMind& GetMind() const { return Mind; }
	/** Están todas las mallas */
	bool HasModel() const;

private:

	/** El peón más cercano al que nota */
	const APawn* Sensed() const;
	void ApplyPose();
	void ShakeGround();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Den;

	/** Brazo, antebrazo, garfio y pinza de cada lado */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> ArmPieces;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> NeckPieces;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> HeadPiece;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> JawPiece;

	/** Terrones sueltos alrededor: saltan cuando tiembla */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Clods;

	TArray<FVector> ClodHomes;
	FHurgadorMind Mind;
	float ShakeClock = 0.f;
};
