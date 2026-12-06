// Confines Salvajes

#pragma once

#include "CoreMinimal.h"

/**
 *  Dónde está cada parte del Hurgador y cuándo cambia, sin actores ni mallas.
 *  Todo en cm y en el espacio de la madriguera: +X hacia la punta de la lágrima, suelo en Z = 0.
 */
namespace HurgadorShape
{
	/** Largo del brazo y del antebrazo; deben coincidir con Tools/modelar_hurgador.py */
	constexpr float Upper = 105.f;
	constexpr float Fore = 105.f;
	/** Aro del garfio: distancia de su centro a la muñeca y radio */
	constexpr float CurlX = 18.f;
	constexpr float Curl = 15.5f;
	constexpr float NeckLength = 34.f;
	constexpr int32 NeckPieces = 4;
	/** Ejes de la pinza y de la mandíbula en su pieza madre */
	inline const FVector PincerAt(3.5f, 0.f, -4.5f);
	inline const FVector JawAt(12.f, 0.f, -4.5f);
	/** La lágrima: largo, ancho y, desde su contorno, hasta dónde llega el aro hacia dentro y hacia fuera */
	constexpr float Length = 220.f;
	constexpr float Width = 140.f;
	constexpr float RimInner = 13.5f;
	constexpr float RimOuter = 20.f;
	constexpr float RimHeight = 13.f;

	/** Punto del contorno de la lágrima (T en radianes; 0 es la punta) */
	FVector Teardrop(float T, float Scale = 1.f);
	/** El contorno apartado Beyond cm hacia fuera */
	FVector2D Around(float T, float Beyond);
	/** A cuánto queda un punto del contorno; negativo si cae dentro */
	float Outside(const FVector2D& Point);
}

struct FHurgadorArm
{
	FVector Shoulder = FVector::ZeroVector;
	FVector Wrist = FVector::ZeroVector;
	/** Hacia dónde sale el codo */
	FVector Pole = FVector::UpVector;
	/** Hacia dónde se alarga el garfio y hacia dónde mira su lomo */
	FVector Aim = FVector::ForwardVector;
	FVector Up = FVector::UpVector;

	/** El codo, y la muñeca recortada a lo que da el brazo */
	void Solve(FVector& Elbow, FVector& Reached) const;
	/** Puntos de la mano y su grosor, ya colocados */
	void HandPoints(TArray<TPair<FVector, float>>& Out) const;
	/** Cuánto baja la mano por debajo de la muñeca */
	float HandDrop() const;
};

struct FHurgadorHead
{
	/** El cuello es una curva de Root a At que tira hacia Bend */
	FVector Root = FVector::ZeroVector;
	FVector Bend = FVector::ZeroVector;
	FVector At = FVector::ZeroVector;
	FVector Look = FVector::ForwardVector;
	FVector Up = FVector::UpVector;
	/** Apertura de la mandíbula (grados) */
	float Gape = 0.f;

	FVector NeckPoint(float T) const;
};

struct FHurgadorPose
{
	/** 0: el de -Y; 1: el de +Y */
	FHurgadorArm Arm[2];
	FHurgadorHead Head;
};

enum class EHurgadorState : uint8
{
	Hidden,
	/** Ha notado piel: tiembla la tierra */
	Tremor,
	Emerging,
	/** Asomado, tanteando */
	Probing,
	/** Brazo en alto: el aviso antes de lanzar el garfio */
	Winding,
	Striking,
	/** Recoge el brazo del lanzamiento */
	Recovering,
	/** Tiene a alguien del tobillo y tira hacia dentro */
	Dragging,
	/** A golpes: suelta y encoge el brazo */
	Releasing,
	Retreating,
	/** Tiene el fuego dentro: calla, revienta fuera ardiendo, se agita y se desploma */
	Burning,
	/** Restos chamuscados; no vuelve */
	Burnt
};

/** Lo que decide el Hurgador: estados, tiempos y la postura de cada instante */
struct CONFINESSALVAJES_API FHurgadorMind
{
	static constexpr float TremorTime = 1.4f;
	static constexpr float EmergeTime = 2.4f;
	static constexpr float RetreatTime = 1.8f;
	/** Cuánto sigue buscando después de perder el rastro (s) */
	static constexpr float Patience = 2.5f;
	/** Cuánto gira la cabeza hacia lo que busca (grados) */
	static constexpr float MaxYaw = 34.f;

	/** El aviso, el lanzamiento y la recogida (s) */
	static constexpr float WindTime = 0.8f;
	static constexpr float StrikeTime = 0.24f;
	static constexpr float RecoverTime = 0.9f;
	/** A mitad del aviso deja de seguir: a partir de ahí se puede esquivar */
	static constexpr float AimLock = 0.45f;
	/** Entre un lanzamiento y el siguiente, tanteando (s) */
	static constexpr float StrikePause = 1.4f;
	/** Alcance: entre qué distancias del centro y a cuántos grados del frente */
	static constexpr float NearReach = 130.f;
	static constexpr float FarReach = 235.f;
	static constexpr float ReachArc = 55.f;
	/** Altura a la que engancha el tobillo */
	static constexpr float AnkleHeight = 13.f;

	/** Lo que tarda en meterla (contando la caída) y, ya en la boca, en tragársela (s) */
	static constexpr float DragFrom = 0.55f;
	static constexpr float DragTime = 4.6f;
	static constexpr float SwallowTime = 0.9f;
	static constexpr float ReleaseTime = 0.7f;
	/** Golpes que aguanta antes de soltar */
	static constexpr int32 HitsToRelease = 3;
	/** Escondido tras soltar a golpes, no atiende a nada (s) */
	static constexpr float DeafTime = 6.f;
	/** Cuánto tarda en volver en sí cuando ha soltado a golpes: se esconde herido (s) */
	static constexpr float WoundedTime = 12.f;
	/** A qué distancia del centro llega a meter el tobillo antes de tragar (cm) */
	static constexpr float MouthReach = 78.f;
	/** Tirones con los que la va metiendo */
	static constexpr int32 Tugs = 4;

	/** El garfio ha llegado justo ahora y había un tobillo dentro: tira de él */
	void Seize();
	/** Se ha escondido herido y todavía no atiende a nada: se le puede quemar */
	bool IsWounded() const { return State == EHurgadorState::Hidden && bWounded && DeafFor > 0.f; }
	/** Mientras le preparan la quema no vuelve en sí */
	void HoldStill(bool bHold) { bHeld = bHold; }
	/** Ya tiene el fuego dentro: no vuelve a atender */
	void Ignite() { bAlight = true; }
	bool IsAlight() const { return bAlight; }

	/** La muerte (s): calla, revienta, se agita, se desploma y el fuego se apaga */
	static constexpr float BurnSilence = 1.f;
	static constexpr float BurnBurst = 1.9f;
	static constexpr float BurnThrash = 4.4f;
	static constexpr float BurnCollapse = 5.8f;
	static constexpr float BurnOut = 6.4f;
	bool IsDead() const { return State == EHurgadorState::Burnt; }
	/** Cuánto arde por fuera, el resplandor en la boca, el humo y lo chamuscado, de 0 a 1 */
	float GetFire() const;
	float GetInnerGlow() const;
	float GetSmoke() const;
	float GetChar() const;
	/** Un golpe en el brazo que sujeta */
	void Hit(int32 Count = 1);
	int32 GetHits() const { return Hits; }
	/** Se la ha tragado en el último Tick */
	bool HasSwallowed() const { return bSwallowed; }
	/** Ha dado un tirón en el último Tick */
	bool HasTugged() const { return bTugged; }
	/** Cuánto lleva cerrada la pinza, de 0 a 1 */
	float GetGrip() const;
	/** El centro del garfio que sujeta (o que acaba de lanzar) */
	FVector GetHook() const { return HookCentre(Pose.Arm[Striker]); }

	static bool CanReach(const FVector& Target);
	/** El brazo estirado con el hueco del garfio rodeando Target */
	static FHurgadorArm StrikeArm(int32 Index, const FVector& Target);
	/** El centro del hueco del garfio */
	static FVector HookCentre(const FHurgadorArm& Arm);

	/** El lanzamiento ha llegado en el último Tick */
	bool HasStruck() const { return bStruck; }
	/** Dónde apunta el lanzamiento en curso (en el suelo) y con qué brazo */
	FVector GetAim() const { return AimAt; }
	int32 GetStrikingArm() const { return Striker; }

	FHurgadorMind();

	/** Target: dónde está la piel que nota, en el espacio de la madriguera; solo cuenta si bSensed */
	void Tick(float DeltaSeconds, bool bSensed, const FVector& Target);

	EHurgadorState GetState() const { return State; }
	float GetStateTime() const { return Time; }
	const FHurgadorPose& GetPose() const { return Pose; }
	/** Cuánto tiembla la tierra, de 0 a 1 */
	float GetShake() const { return Shake; }
	/** La mano está en el aire, cambiando de sitio */
	bool IsHandLifted(int32 Index) const;

	static FHurgadorPose HiddenPose();
	/** Asomado y quieto, mirando al frente */
	static FHurgadorPose RestPose();

private:

	struct FSpot
	{
		float Angle = 0.f;
		float Reach = 0.f;
	};

	void SetState(EHurgadorState NewState);
	FHurgadorPose Emerge(float Elapsed) const;
	FHurgadorPose Probe(float DeltaSeconds);
	/** La postura con el brazo en alto, apuntando */
	FHurgadorPose WoundPose() const;
	FHurgadorPose StruckPose() const;
	/** La postura tirando: Ring es el centro del garfio y Pull cuánto lleva recogido el brazo */
	FHurgadorPose DraggingPose(const FVector& Ring, float Pull, float Elapsed) const;
	void Drag();
	/** Deja de tantear para lanzar el garfio */
	void BeginStrike(const FVector& Target);
	static FHurgadorArm Placed(int32 Index, const FSpot& Spot);
	/** Las dos posturas de la muerte: agitándose en alto (Amp de 0 a 1) y caído sobre el aro */
	static FHurgadorPose ThrashPose(float Elapsed, float Amp);
	static FHurgadorPose DeadPose();
	FHurgadorPose BurnPose(float Elapsed) const;

	EHurgadorState State = EHurgadorState::Hidden;
	FHurgadorPose Pose;
	FHurgadorPose LeftFrom;
	float Time = 0.f;
	float Shake = 0.f;
	float Lost = 0.f;
	float Yaw = 0.f;
	/** Reloj del tanteo y cuánto lleva sin lanzar */
	float ProbeClock = 0.f;
	float SinceStrike = 0.f;
	FVector AimAt = FVector::ZeroVector;
	int32 Striker = 0;
	bool bStruck = false;
	bool bSwallowed = false;
	int32 Hits = 0;
	int32 Pulled = 0;
	bool bTugged = false;
	float Flinch = 0.f;
	float DeafFor = 0.f;
	bool bWounded = false;
	bool bHeld = false;
	bool bAlight = false;
	/** Dónde estaba el garfio al agarrar */
	FVector SeizedAt = FVector::ZeroVector;
	FSpot From[2];
	FSpot To[2];
	int32 Step[2] = { 0, 0 };
};
