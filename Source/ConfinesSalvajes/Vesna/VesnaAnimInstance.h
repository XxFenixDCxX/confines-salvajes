// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Vesna/VesnaGait.h"
#include "VesnaAnimInstance.generated.h"

class USkeletalMesh;

/**
 *  Animación propia de Vesna, calculada por código: no usa grafo ni secuencias.
 *  En el hilo de juego VesnaGait decide dónde van el pie, la contera y el cuerpo;
 *  al evaluar la pose, el esqueleto (con los nombres de hueso del maniquí) se coloca sobre esos objetivos con IK.
 */
UCLASS(Transient, NotBlueprintable)
class CONFINESSALVAJES_API UVesnaAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:

	/** Objetivos del fotograma actual, en el espacio del componente de la malla */
	const FVesnaTargets& GetTargets() const { return Targets; }

	/** Marco de agarre de una mano (pulgar y nudillos, medidos en la pose de referencia) en el espacio de su hueso */
	static FQuat HandFrame(const USkeletalMesh* Mesh, bool bRight);

	/** Hueso en la pose de referencia, en el espacio del componente */
	static FTransform RefTransform(const USkeletalMesh* Mesh, FName Bone);

	/** Cuánto va del gesto de sacar el arma (0 = muleta en la mano, 1 = en guardia) y de qué arma */
	float GetDraw() const { return State.Draw; }
	/** Ni agachándose ni apoyando la rodilla a medias */
	bool IsSettled() const { return State.Kneel <= 0.f || State.Kneel >= 1.f; }
	EVesnaWeapon GetWeapon() const { return State.Weapon; }
	/** Con la muleta en la mano y en pie: ya puede ir a trepar */
	bool IsReadyToClimb() const { return State.Draw <= 0.f && State.Kneel <= 0.f && State.Crouch <= 0.f; }
	/** Parada del todo, en la postura de reposo */
	bool IsStill() const { return State.Move <= 0.02f && State.Air <= 0.f; }
	/** Del todo apoyada, sin la pierna recogida del salto */
	bool IsGrounded() const { return State.Air <= 0.f; }
	/** Reloj de la respiración (s) */
	float GetClock() const { return State.Time; }

	/** Vuelve al reposo, sin arrastrar nada de antes (al reaparecer) */
	void Restart();

	/** Avanza la zancada y calcula los objetivos (lo llama el proxy antes de evaluar) */
	void UpdateTargets(float DeltaSeconds);

protected:

	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:

	/** Ajusta los objetivos al suelo que hay bajo cada apoyo */
	void OnGround(float DeltaSeconds);

	/** Altura del suelo bajo un punto del componente, relativa a los pies de la cápsula */
	float GroundOffset(const FVector& ComponentPoint) const;

	FVesnaGaitState State;
	FVesnaTargets Targets;
	float FootGround = 0.f;
	float CrutchGround = 0.f;
};
