// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Vesna/VesnaClimb.h"
#include "VesnaClimbComponent.generated.h"

class ACharacter;
class UVesnaStanceComponent;

/** Un borde al que puede subirse, en el mundo */
struct FVesnaLedge
{
	/** Al pie de la pared, frente a ella, a la altura de sus pies */
	FVector Origin = FVector::ZeroVector;
	/** Giro de quien mira la pared de frente */
	float Yaw = 0.f;
	/** Altura del borde sobre sus pies (cm) */
	float Height = 0.f;

	FVector ToWorld(const FVector& Point) const
	{
		const FRotationMatrix Facing(FRotator(0.f, Yaw, 0.f));
		return Origin + Facing.GetUnitAxis(EAxis::X) * Point.Y - Facing.GetUnitAxis(EAxis::Y) * Point.X + FVector(0.f, 0.f, Point.Z);
	}
};

/**
 *  Trepar a los bordes marcados con la etiqueta "Trepable": guarda el arma si la lleva, se arrima, hace la
 *  trepada de VesnaClimb moviendo ella al personaje y, arriba, recoge la muleta y se levanta.
 */
UCLASS(ClassGroup = (Vesna), meta = (BlueprintSpawnableComponent))
class CONFINESSALVAJES_API UVesnaClimbComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVesnaClimbComponent();

	/** Etiqueta que marca un actor como trepable */
	static const FName LedgeTag;

	/** Busca un borde trepable delante y, si lo hay, empieza a subir */
	UFUNCTION(BlueprintCallable, Category = "Vesna")
	bool TryClimb();

	bool FindLedge(FVesnaLedge& Out) const;

	/** Desde que empieza hasta que vuelve a estar en pie arriba: no atiende a nada más */
	UFUNCTION(BlueprintPure, Category = "Vesna")
	bool IsBusy() const { return Phase != EPhase::None; }

	/** La trepada en sí: la pose la marca GetFrame y no las marchas */
	bool IsClimbing() const { return Phase == EPhase::Climbing; }

	const VesnaClimb::FFrame& GetFrame() const { return Frame; }

protected:

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	enum class EPhase : uint8
	{
		None,
		/** Guarda el arma o se levanta */
		Preparing,
		/** Anda hasta el pie de la pared */
		Approaching,
		Climbing,
		/** Arriba: recoge la muleta */
		Picking,
		/** ...y se pone en pie */
		Rising
	};

	void SetPhase(EPhase NewPhase);
	void PlaceBody();
	void Finish();

	EPhase Phase = EPhase::None;
	FVesnaLedge Ledge;
	VesnaClimb::FFrame Frame;
	float Time = 0.f;
	float IdleTime = 0.f;
	/** Lo que le faltaba para estar justo en el sitio al empezar: se corrige en los primeros instantes */
	FVector Slip = FVector::ZeroVector;
	float SlipYaw = 0.f;
};
