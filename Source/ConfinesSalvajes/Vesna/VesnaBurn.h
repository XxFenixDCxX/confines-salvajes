// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Vesna/VesnaGait.h"

/**
 *  El gesto de la quema: Vesna clava la rodilla, descuelga el hato de brea de la mochila, lo deja junto a la boca,
 *  lo prende con pedernal y eslabón, lo empuja por encima del aro y se levanta. Todo en el espacio de la malla.
 */
namespace VesnaBurn
{
	/** Instantes del gesto (s) */
	constexpr float Crouched = 0.35f;
	constexpr float Kneeled = 1.1f;
	/** La izquierda coge el nudo, tira y el hato queda suelto */
	constexpr float Reached = 1.65f;
	constexpr float Unhooked = 1.8f;
	constexpr float Placed = 2.65f;
	/** Pedernal y eslabón en las manos, desde y hasta */
	constexpr float ToolsOut = 3.1f;
	constexpr float Ready = 3.5f;
	constexpr float Strike1 = 3.68f;
	/** Con el segundo golpe prende */
	constexpr float Strike2 = 4.14f;
	constexpr float ToolsAway = 4.8f;
	/** La derecha coge el cabo, empuja y suelta */
	constexpr float Gripped = 5.2f;
	constexpr float Pushed = 5.7f;
	/** El hato desaparece dentro de la boca */
	constexpr float Swallowed = 6.2f;
	constexpr float Rise = 6.2f;
	constexpr float Total = Rise + (Kneeled);

	/** A cuánto del contorno de la boca se queda de pie, y cuánto adelanta al arrodillarse (cm) */
	constexpr float StandOff = 80.f;
	constexpr float Lean = 18.f;
	/** Cuánto lleva adelantado el cuerpo, de 0 a 1 */
	float Forward(float Time);

	/** El hato colgado de la mochila, en el espacio de la malla en reposo: va con spine_03 */
	FTransform HungBundle();
	FTransform HungCord();

	/** State: parada con la muleta en la mano; aquí se decide cuánto se agacha */
	FVesnaTargets Pose(FVesnaGaitState State, float Time);

	/** El hato y su cabo desde que lo descuelga */
	void Bundle(float Time, FTransform& OutBundle, FTransform& OutCord);
	/** Pedernal en la izquierda y eslabón en la derecha */
	void Tools(const FVesnaTargets& Targets, FTransform& OutFlint, FTransform& OutSteel);
	/** Dónde saltan las chispas */
	FVector SparkPoint();
	/** Cuánto ha prendido el hato, de 0 a 1 */
	float Fire(float Time);
	/** Altura del aro de tierra a esa distancia por delante de los pies adelantados */
	float RimAt(float Ahead);
}
