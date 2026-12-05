// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CSStrikingPost.generated.h"

class UCapsuleComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 *  Poste de pruebas: un brazo que avisa (se echa atrás y se pone rojo) y barre a la altura del pecho
 *  hacia la derecha del poste. Se frena contra el primer cuerpo que toca, le hace daño y rebota.
 */
UCLASS()
class CONFINESSALVAJES_API ACSStrikingPost : public AActor
{
	GENERATED_BODY()

public:

	ACSStrikingPost();

	virtual void Tick(float DeltaSeconds) override;

	/** Daño de cada brazada */
	UPROPERTY(EditAnywhere, Category = "Poste", meta = (ClampMin = 0))
	float Damage = 20.f;

	/** Empieza a avisar ya, haya o no alguien cerca */
	void Provoke();

	/** Giro del brazo respecto al frente del poste (grados) */
	float GetArmAngle() const { return Angle; }
	bool IsResting() const { return State == EState::Waiting; }
	bool IsWarning() const { return State == EState::Warning; }

	/** Dónde toca el brazo, en el mundo, girado Degrees: del arranque a la punta */
	void ArmSegment(float Degrees, FVector& From, FVector& To) const;

	/** Altura del brazo sobre el pie del poste y su alcance (cm) */
	static constexpr float ArmHeight = 105.f;
	static constexpr float ArmReach = 125.f;
	static constexpr float ArmRadius = 7.f;
	/** Giro del brazo en reposo, echado atrás y al final de la brazada (grados) */
	static constexpr float RestAngle = -55.f;
	static constexpr float BackAngle = -115.f;
	static constexpr float EndAngle = 100.f;
	static constexpr float WarnTime = 0.9f;

protected:

	virtual void BeginPlay() override;

private:

	enum class EState : uint8
	{
		Waiting,
		Warning,
		Swinging,
		/** Se queda donde acabó (o rebotado) y vuelve despacio a su sitio */
		Returning
	};

	void SetState(EState NewState);
	/** El primero al que toca el brazo girado Degrees */
	AActor* Touching(float Degrees) const;
	void ShowWarning(float Amount);

	/** Gira con el brazo */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Pivot;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCapsuleComponent> Blocker;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Pieces;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> ArmMaterials;

	EState State = EState::Waiting;
	float Time = 0.f;
	float Angle = RestAngle;
	/** Desde dónde vuelve y cuánto rebote lleva (grados) */
	float From = RestAngle;
	float Bounce = 0.f;
};
