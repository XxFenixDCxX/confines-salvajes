// Confines Salvajes

#pragma once

#include "CoreMinimal.h"

/**
 *  Las marchas de Vesna, que solo tiene la pierna izquierda.
 *  Modo movimiento: muleta en la mano derecha (reposo, andar, correr).
 *  Modo arma: muleta bajo la axila izquierda y arma en la derecha (reposo, andar).
 *  Todo en el espacio de la malla del maniquí: +Y delante, +X izquierda, +Z arriba, suelo en Z = 0.
 */

/** Armas que Vesna lleva a la espalda de mercader */
enum class EVesnaWeapon : uint8
{
	Sword,
	Crossbow
};

/** Movimiento de ataque en curso */
enum class EVesnaAttack : uint8
{
	None,
	/** Espada: tajo diagonal, de encima del hombro derecho a abajo a la izquierda */
	Slash,
	/** Espada: revés, encadenado al tajo */
	Backhand,
	/** Espada: estocada cargando en la muleta */
	Thrust,
	/** Ballesta: disparo */
	Shot,
	/** Ballesta: recarga a una mano con el gancho del cinturón */
	Reload
};

/** Dónde está el virote que se ve */
enum class EVesnaBolt : uint8
{
	None,
	InHand,
	OnBow
};

struct FVesnaAttackState
{
	EVesnaAttack Attack = EVesnaAttack::None;
	/** Segundos desde que empezó */
	float Time = 0.f;
	/** Instante del tajo en el que arrancó el revés */
	float ChainFrom = 0.f;
	/** 0 = en guardia, 1 = ballesta a la altura del ojo */
	float Aim = 0.f;
	/** Grados hacia arriba al apuntar */
	float AimPitch = 0.f;
	/** La ballesta tiene virote y la cuerda tensada */
	bool bLoaded = true;
	/** La cuerda quedó en la nuez pero falta el virote: un golpe cortó la recarga */
	bool bCocked = false;
	/** Segundos desde que un golpe cortó la recarga en el instante Time; negativo si no */
	float Cut = -1.f;
	/** Segundos desde que la hoja chocó con algo en el instante Time; negativo si no ha chocado */
	float Rebound = -1.f;
};

/** Golpe que está encajando */
struct FVesnaHurt
{
	/** Segundos desde que lo recibió; negativo si no está encajando ninguno */
	float Time = -1.f;
	/** Hacia dónde la empuja, en el espacio de la malla (X: su izquierda, Y: delante) */
	FVector2D Push = FVector2D(0.f, -1.f);
};

/** Entrada del cálculo */
struct FVesnaGaitState
{
	/** Fase 0..1 del ciclo. 0 = el pie toca el suelo por delante */
	float Phase = 0.f;
	/** 0 = reposo, 1 = en marcha */
	float Move = 0.f;
	/** 0 = andar, 1 = correr (solo con la muleta en la mano) */
	float Run = 0.f;
	/** Gesto de sacar el arma: 0 = muleta en la mano derecha, 1 = arma en guardia. Ver VesnaGait::DrawPhases */
	float Draw = 0.f;
	/** Arma que está sacando, empuñando o guardando */
	EVesnaWeapon Weapon = EVesnaWeapon::Sword;
	/** 0 = en pie, 1 = agachada */
	float Crouch = 0.f;
	/** 0 = agachada, 1 = rodilla a tierra con la muleta tumbada al lado */
	float Kneel = 0.f;
	/** 0 = en el suelo, 1 = en el aire */
	float Air = 0.f;
	FVesnaAttackState Attack;
	/** Mientras encaja un golpe la marcha de debajo está congelada: el pie y la contera no se mueven solos */
	FVesnaHurt Hurt;
	/** Reloj para la respiración y los cambios de peso (s) */
	float Time = 0.f;

	/** Cuánto ha pasado el cuerpo a la postura de combate */
	float Body() const { return FMath::Clamp(Draw / 0.4f, 0.f, 1.f); }

	/** Distancia que recorre el cuerpo en un ciclo de cada marcha (cm) */
	float WalkStride = 105.f;
	float RunStride = 210.f;
	float CombatStride = 125.f;
	float CrouchStride = 60.f;
	/** Acorta los pasos al arrancar y frenar */
	float StrideScale = 1.f;

	/** Zancada que corresponde a la mezcla actual: la fase avanza con ella */
	float CurrentStride() const
	{
		return StrideScale * FMath::Lerp(FMath::Lerp(FMath::Lerp(WalkStride, RunStride, Run), CombatStride, Body()), CrouchStride, Crouch);
	}
};

/** Una mano trepando: sustituye a lo que haga la postura según Weight */
struct FVesnaClimbHand
{
	float Weight = 0.f;
	/** Centro del puño, pulgar y nudillos, en el espacio de la malla */
	FVector Grip = FVector::ZeroVector;
	FVector Thumb = FVector::YAxisVector, Fingers = -FVector::ZAxisVector;
	FVector Pole = -FVector::YAxisVector;
	/** Derecha: 0 = puño cerrado, 1 = abierta. Izquierda: cuánto cierra los dedos */
	float Fingering = 0.f;
};

/**
 *  Un brazo que ya no sujeta nada: hacia dónde caen el codo y la muñeca desde el hombro real, y a qué altura
 *  del suelo quedan. Así ni se mete en el cuerpo ni depende de dónde haya acabado el tronco
 */
struct FVesnaLimpArm
{
	float Weight = 0.f;
	/** Hacia dónde van, en planta y en el espacio de la malla, el codo desde el hombro y la muñeca desde el codo */
	FVector2D ElbowWay = FVector2D(0.f, 1.f), WristWay = FVector2D(0.f, 1.f);
	float ElbowHeight = 0.f, WristHeight = 0.f;
	/** La mano sigue al antebrazo: 0 = pulgar arriba; 1 = tumbada (la derecha palma abajo, la izquierda palma arriba) */
	float Flat = 0.f;
	/** Cuánto miran hacia abajo los nudillos (negativo: hacia arriba) */
	float Dip = 0.f;
	/** Igual que en FVesnaClimbHand */
	float Fingering = 0.f;
};

/** Salida: lo que la pose tiene que cumplir */
struct FVesnaTargets
{
	FVector PelvisOffset = FVector::ZeroVector;
	/** Grados. Positivo: inclinado hacia delante / hacia su izquierda / hombro izquierdo delante */
	float PelvisPitch = 0.f, PelvisRoll = 0.f, PelvisYaw = 0.f;
	float SpinePitch = 0.f, SpineRoll = 0.f, SpineYaw = 0.f;
	/** Positivo: mira hacia abajo / hacia su izquierda */
	float HeadPitch = 0.f, HeadYaw = 0.f;
	/** Cuánto sube cada hombro al cargar peso en la muleta (grados) */
	float HikeRight = 0.f, HikeLeft = 0.f;

	/** Cayendo: la cadera va a un punto concreto, en la medida de PelvisPlaced */
	FVector PelvisGoal = FVector::ZeroVector;
	float PelvisPlaced = 0.f;
	/** Positivo: ladeado hacia su izquierda */
	float HeadRoll = 0.f, FootRoll = 0.f;

	/** Tobillo izquierdo */
	FVector Ankle = FVector(9.f, 0.f, 8.1f);
	/** Positivo: punta del pie hacia abajo */
	float FootPitch = 0.f;
	/** Doblez de los dedos para que sigan apoyados al levantar el talón */
	float ToeBend = 0.f;

	/** Menor que 1 mientras sale de la bota: así no la atraviesa al deslizarse por la caña */
	float FootScale = 1.f;

	/** Hacia dónde va la rodilla izquierda */
	FVector KneePole = FVector(0.1f, 1.f, 0.f);

	/** Trepando, las manos van adonde marca VesnaClimb */
	FVesnaClimbHand ClimbRight, ClimbLeft;
	FVesnaLimpArm LimpRight, LimpLeft;
	/** Cuánto se atraviesa el travesaño de la muleta, como cuando está tumbada */
	float CrutchTurn = 0.f;

	/** Muñón derecho: positivo hacia delante / hacia fuera (grados) */
	float StumpFlex = 0.f, StumpAbduct = 0.f;

	/** Muleta: punto de apoyo, y punto donde la agarra la mano derecha en modo movimiento */
	FVector CrutchTip = FVector(-30.f, 10.f, 0.f);
	FVector CrutchGrip = FVector(-27.f, 5.f, 87.f);

	/** Muñeca izquierda en modo movimiento (brazo libre) */
	FVector FreeHand = FVector(27.f, 2.f, 88.f);

	/**
	 *  Rodilla a tierra. CrutchLower: cuánto la ha bajado la mano que la sujeta (con arma, la izquierda, y el
	 *  travesaño va de la axila a HeldTop). CrutchLay: cuánto ha caído, ya suelta, hasta quedar tumbada
	 */
	float CrutchLower = 0.f;
	FVector HeldTop = FVector::ZeroVector;
	float CrutchLay = 0.f;
	FVector LaidTip = FVector::ZeroVector, LaidTop = FVector::ZeroVector;
	/** Rodilla a tierra sin arma: cuánto se abre el puño derecho al soltar la muleta */
	float RightOpen = 0.f;
	FVector RightRestWrist = FVector::ZeroVector;
	/** Rodilla a tierra con arma: la izquierda deja la muleta y descansa (o sujeta la ballesta) */
	float LeftRest = 0.f;
	FVector LeftRestWrist = FVector::ZeroVector;

	/** Modo arma: centro del puño derecho y dirección de la hoja */
	FVector WeaponGrip = FVector(-24.f, 26.f, 106.f);
	FVector WeaponDir = FVector(0.1f, 0.55f, 0.83f);
	/** Hacia dónde salen los nudillos y hacia dónde va el codo */
	FVector WeaponFingers = FVector(0.75f, 0.45f, -0.35f);
	FVector WeaponPole = FVector(-0.45f, -1.f, -0.6f);

	/**
	 *  Brazo derecho durante un ataque, en la pose de referencia del tronco (o de la cadera, si bAttackOnPelvis),
	 *  para que acompañe al cuerpo. AttackWeight: 0 = en guardia, 1 = en el ataque
	 */
	float AttackWeight = 0.f;
	FVector AttackGrip = FVector::ZeroVector;
	FQuat AttackRotation = FQuat::Identity;
	FVector AttackPole = FVector(-1.f, 0.f, 0.f);
	bool bAttackOnPelvis = false;

	/** 0 = en guardia, 1 = ballesta apuntada */
	float Aim = 0.f;

	/** Recarga. LeftOff: la izquierda suelta el fuste y coge un virote. LeftToBow: lo lleva a la ballesta */
	float LeftOff = 0.f, LeftToBow = 0.f;
	/** Cuerda de la ballesta: 0 = suelta, 1 = tensada en la nuez */
	float StringDraw = 1.f;
	EVesnaBolt Bolt = EVesnaBolt::OnBow;

	/** 0 = postura con la muleta en la mano, 1 = postura de combate */
	float Combat = 0.f;

	/** Fases del gesto de sacar el arma, de 0 a 1 cada una */
	float Carry = 0.f, Transfer = 0.f, Reach = 0.f, Present = 0.f;
	EVesnaWeapon Weapon = EVesnaWeapon::Sword;
	/** Punto delante del cuerpo donde la muleta cambia de mano */
	FVector Handover = FVector::ZeroVector;
};

/** Momentos del gesto de sacar el arma (se recorre al revés para guardarla) */
struct FVesnaDrawPhases
{
	/** La derecha lleva la muleta delante y la izquierda la toma */
	float Carry;
	/** La izquierda sube la muleta bajo la axila */
	float Transfer;
	/** La derecha va a la espalda */
	float Reach;
	/** La derecha trae el arma hasta la guardia */
	float Present;
	bool bInHand;
};

namespace VesnaGait
{
	/** Altura del tobillo sobre el suelo con el pie plano, en la malla de Vesna (cm) */
	constexpr float AnkleHeight = 7.1f;
	/** Distancia entre el punto de agarre y la contera de la muleta en la mano (cm) */
	constexpr float CrutchLength = 87.f;
	/** Axila izquierda respecto al hueso upperarm_l, en el espacio de la malla */
	inline const FVector ArmpitOffset(-2.5f, 0.5f, -7.f);

	/** Valor de Draw a partir del cual el arma está en la mano y no en la espalda */
	constexpr float DrawGrab = 0.68f;
	/** Valor de Draw con la derecha aún delante: ahí se puede cambiar de arma sin saltos */
	constexpr float DrawSwitch = 0.36f;
	/** Segundos que dura sacar o guardar un arma */
	constexpr float DrawTime = 1.f;

	/** Apuntar la ballesta (s) */
	constexpr float AimTime = 0.3f;
	/** Momento del tajo a partir del cual puede salir el revés */
	constexpr float SlashChain = 0.48f;
	/** Recarga: la cuerda queda tensada, el virote queda puesto y el brazo empieza a volver */
	constexpr float ReloadHooked = 0.4f;
	constexpr float ReloadDrawn = 0.72f;
	constexpr float ReloadBoltTaken = 0.88f;
	constexpr float ReloadBoltSet = 1.25f;
	constexpr float ReloadReturn = 1.3f;
	/** Con la cuerda ya en la nuez, la recarga repetida empieza aquí: solo falta el virote */
	constexpr float ReloadCockedFrom = 0.55f;
	/** Lo que tarda en soltar la recarga al recibir un golpe (s) */
	constexpr float ReloadCutTime = 0.3f;

	/** Golpe recibido (s): lo que tarda en encogerse, desde cuándo se rehace y lo que dura entero */
	constexpr float HurtIn = 0.1f;
	constexpr float HurtOut = 0.22f;
	constexpr float HurtTime = 0.7f;
	/** Al rehacerse, primero recoloca el pie (con el peso en la muleta) y después la contera */
	constexpr float HurtFootFrom = 0.3f;
	constexpr float HurtFootTo = 0.47f;
	constexpr float HurtTipFrom = 0.49f;
	constexpr float HurtTipTo = 0.68f;

	/** Gancho del cinturón donde engancha la cuerda, en la pose de referencia (Tools/adaptar_vesna.py) */
	inline const FVector BeltHook(-8.1f, 20.1f, 105.1f);
	/** Punta de los virotes que lleva en la correa izquierda, por donde coge uno (Tools/adaptar_vesna.py) */
	inline const FVector StrapBolt(10.7f, 19.3f, 133.f);

	/** Ballesta, en su propio marco (-X hacia delante, Z arriba): puntas del arco, cuerda en la nuez y virote puesto */
	constexpr float BowTipX = -17.5f;
	constexpr float BowTipY = 17.f;
	constexpr float BowTipZ = 6.6f;
	inline FVector StringNock(float Draw) { return FVector(FMath::Lerp(BowTipX, -6.f, Draw), 0.f, 8.6f); }
	inline const FVector BoltOnBow(-6.5f, 0.f, 9.1f);
	/** Por dónde sujeta la izquierda el virote, desde su culata */
	inline const FVector BoltPinch(-7.f, 0.f, 0.f);

	/** Rebote al chocar la hoja: lo que dura en volver a la guardia y cuánto desanda primero (s) */
	constexpr float ReboundTime = 0.42f;
	constexpr float ReboundBack = 0.07f;

	CONFINESSALVAJES_API float AttackDuration(EVesnaAttack Attack);
	/** La hoja hace daño entre estos dos instantes del golpe (s). Vacío si el ataque no es de espada */
	CONFINESSALVAJES_API FVector2f BladeWindow(EVesnaAttack Attack);

	/**
	 *  Orientación de una mano que empuña una barra, en un marco propio independiente del esqueleto.
	 *  Thumb: hacia dónde asoma el pulgar; Fingers: hacia dónde salen los nudillos.
	 *  Los ejes de la mano izquierda son los opuestos a los de la derecha
	 */
	CONFINESSALVAJES_API FQuat HandOnBar(const FVector& Thumb, const FVector& Fingers, bool bRight);

	/** Añade a los objetivos en guardia la postura de apuntar, el ataque y la recarga */
	void ApplyAttack(const FVesnaAttackState& State, EVesnaWeapon Weapon, FVesnaTargets& Out);

	CONFINESSALVAJES_API FVesnaDrawPhases DrawPhases(float Draw);

	/**
	 *  Dónde va cada arma a la espalda: punto de agarre y marco de la mano al cogerla, en la pose de referencia
	 *  de la malla. Los modelos de las armas tienen ese marco como propio (Tools/adaptar_vesna.py)
	 */
	CONFINESSALVAJES_API FTransform Sheath(EVesnaWeapon Weapon);
	inline const FVector SwordSheathGrip(-20.f, -23.6f, 159.8f);
	inline const FVector CrossbowSheathGrip(-24.5f, -19.f, 128.f);

	/** Fracción del ciclo que cada apoyo pasa en el suelo, según la marcha */
	constexpr float WalkDuty = 0.6f;
	constexpr float RunFootDuty = 0.3f;
	constexpr float RunCrutchDuty = 0.28f;
	constexpr float CombatDuty = 0.56f;
	constexpr float CrouchDuty = 0.7f;
	/** Segundos que tarda en agacharse y en apoyar la rodilla */
	constexpr float CrouchTime = 0.45f;
	constexpr float KneelTime = 0.9f;
	/** Momento en que la contera toca el suelo */
	constexpr float CrutchStrike = 0.45f;

	/**
	 *  Recorrido de un apoyo. Offset: posición delante/detrás respecto al centro (cm). Swing: -1 en apoyo, 0..1 en el aire.
	 *  Follow: cuánto sigue de largo el apoyo al levantarse y antes de pisar
	 */
	CONFINESSALVAJES_API void Contact(float Phase, float StrikePhase, float Stride, float Duty, float Follow, float& Offset, float& Swing);

	CONFINESSALVAJES_API FVesnaTargets Evaluate(const FVesnaGaitState& State);
}
