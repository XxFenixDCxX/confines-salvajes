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
 *  Está oculto hasta que nota piel desnuda cerca, y entonces la sigue, o hasta que oye un ruido fuerte, y entonces
 *  va a por el sitio donde ha sonado. Tiembla la tierra, asoma, tantea y lanza el garfio a lo que tenga a su alcance.
 *  De momento no agarra ni choca con nada.
 */
UCLASS()
class CONFINESSALVAJES_API ACSHurgador : public AActor
{
	GENERATED_BODY()

public:

	ACSHurgador();

	virtual void Tick(float DeltaSeconds) override;
	virtual void PostRegisterAllComponents() override;

	/** Un ruido: si llega hasta aquí, va a por ese sitio */
	void Hear(const FVector& Where, float Radius, AActor* Source);

	/** Cuánto sigue pendiente de un ruido después de oírlo (s): da tiempo a asomar y lanzar */
	UPROPERTY(EditAnywhere, Category = "Hurgador", meta = (ClampMin = 0))
	float NoiseMemory = 5.5f;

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
	/** El último ruido oído (en el mundo) y cuánto le dura el interés */
	FVector HeardAt = FVector::ZeroVector;
	float HeardFor = 0.f;
	/** Si los ruidos vienen seguidos del mismo, hacia dónde y cómo de deprisa se mueve: se les adelanta */
	FVector HeardDrift = FVector::ZeroVector;
	float HeardAge = 0.f;
	TWeakObjectPtr<AActor> HeardFrom;
	/** Dónde calcula que está ahora lo que oye */
	FVector HeardSpot() const;
	float ShakeClock = 0.f;
};
