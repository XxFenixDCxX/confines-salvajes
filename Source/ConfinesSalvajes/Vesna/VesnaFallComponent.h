// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VesnaFallComponent.generated.h"

class UCSHealthComponent;
class UStaticMeshComponent;

/**
 *  Cuando Vesna se queda sin vida: cae (VesnaFall), suelta el arma y la muleta, que quedan donde caen,
 *  la pantalla funde a negro y reaparece en el último punto de control con todo y con la vida entera.
 */
UCLASS(ClassGroup = (Vesna), meta = (BlueprintSpawnableComponent))
class CONFINESSALVAJES_API UVesnaFallComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVesnaFallComponent();

	/** Segundos desde el golpe: empieza a fundir, y ya en negro reaparece */
	static constexpr float FadeAt = 2.9f;
	static constexpr float FadeOutTime = 0.8f;
	static constexpr float RespawnAt = 4.f;
	static constexpr float FadeInTime = 0.7f;

	void WatchHealth(UCSHealthComponent* Health);

	/** Desde que se queda sin vida hasta que reaparece */
	UFUNCTION(BlueprintPure, Category = "Vesna")
	bool IsDown() const { return bDown; }

	/** Ya está cayendo: si murió en el aire, primero toca suelo */
	bool IsCollapsing() const { return bDown && Time >= 0.f; }
	float GetTime() const { return Time; }
	/** Hacia dónde la empujó el último golpe, en el espacio de la malla */
	FVector2D GetPush() const { return Push; }
	/** Grados que gira al caer para tener sitio */
	float GetTurn() const { return Turn; }

	/** Dónde reaparece. De entrada, donde empezó */
	UFUNCTION(BlueprintCallable, Category = "Vesna")
	void SetCheckpoint(const FVector& Location, float Yaw);

	FVector GetCheckpoint() const { return Checkpoint; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Vuelve al punto de control, con todo y con la vida entera */
	void Respawn();
	void Fade(float From, float To, float Seconds, bool bHold) const;

protected:

	virtual void BeginPlay() override;

private:

	/** Algo soltado que cae por su peso y queda tumbado */
	struct FLoose
	{
		TWeakObjectPtr<UStaticMeshComponent> Prop;
		/** Centro, giro y velocidad, en el mundo */
		FVector Center = FVector::ZeroVector, Velocity = FVector::ZeroVector;
		FQuat Rotation = FQuat::Identity, Flat = FQuat::Identity;
		/** Centro y medias medidas de la malla, en la pieza */
		FVector Offset = FVector::ZeroVector, Extent = FVector::ZeroVector;
		bool bResting = false;
	};

	/** La muleta suelta: vuelca girando sobre la contera, que no se mueve */
	struct FToppling
	{
		FVector Tip = FVector::ZeroVector;
		FVector Axis = FVector::UpVector, Goal = FVector::ForwardVector;
		FVector Facing = FVector::ForwardVector, FacingGoal = FVector::RightVector;
		float Length = 87.f, Angle = 0.f, Total = 0.f, Speed = 0.f;
		bool bActive = false, bResting = false;
	};

	void HandleDied(const FVector& Direction);
	/** Busca hacia dónde hay sitio para quedar tendida */
	float FindTurn() const;
	void PlaceBody();
	void ReleaseWeapon();
	void ReleaseCrutch();
	void UpdateLoose(float DeltaTime);
	void UpdateCrutch(float DeltaTime);
	bool bDown = false;
	float Time = -1.f;
	FVector2D Push = FVector2D(0.f, -1.f);
	float Turn = 0.f;
	/** El pie sobre el que gira, y cómo estaba el cuerpo al empezar */
	FVector Pivot = FVector::ZeroVector, StartLocation = FVector::ZeroVector;
	float StartYaw = 0.f;
	bool bWeaponReleased = false, bCrutchReleased = false, bFading = false;

	FVector Checkpoint = FVector::ZeroVector;
	float CheckpointYaw = 0.f;

	FLoose Weapon;
	FToppling Crutch;
	TWeakObjectPtr<UCSHealthComponent> Watched;

public:

	/** Para comprobarlas: dónde han quedado la muleta (contera y extremo) y el arma */
	bool GetCrutchRest(FVector& Tip, FVector& Top) const;
	bool GetWeaponRest(FVector& Center) const;
};
