// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Vesna/VesnaGait.h"

/**
 *  Vesna enganchada del tobillo, por código: cae de espaldas, la arrastran, golpea el brazo que la sujeta
 *  y, si la suelta, se levanta apoyándose en la muleta, que no llega a soltar. Todo en el espacio de la malla;
 *  el tobillo no se mueve de su sitio: lo que se desplaza es ella entera.
 */
namespace VesnaDrag
{
	/** Con qué golpea */
	enum class ETool : uint8
	{
		Crutch,
		Sword,
		Crossbow
	};

	/** Lo que tarda en caer (s) */
	constexpr float FallTime = 0.55f;
	/** Un golpe: lo que dura y cuándo da */
	constexpr float SwingTime = 0.55f;
	constexpr float SwingHit = 0.34f;
	/** Apuntar y soltar el virote */
	constexpr float ShotTime = 0.6f;
	constexpr float ShotHit = 0.4f;
	/** Ya suelta, lo que tarda en incorporarse del todo (s) */
	constexpr float RiseTime = 2.3f;

	/** Altura del tobillo mientras la sujetan */
	constexpr float HookedAnkle = 13.f;
	/** Lo que dura la sacudida de dolor y lo que tarda en quedarse sin fuerzas (s) */
	constexpr float PainTime = 0.45f;
	constexpr float LimpTime = 0.6f;

	struct FState
	{
		ETool Tool = ETool::Crutch;
		/** Segundos desde que la engancharon */
		float Time = 0.f;
		/** Segundos del golpe en curso; negativo si no está golpeando */
		float Swing = -1.f;
		/** Segundos desde que la soltaron; negativo mientras la sujetan */
		float Rise = -1.f;
		/** Lo que ha subido el tobillo por encima de HookedAnkle (al pasar el aro) */
		float Lift = 0.f;
		/** Segundos desde la última herida; negativo si no le duele */
		float Pain = -1.f;
		/** Segundos desde que se quedó sin vida; negativo mientras aguanta */
		float Limp = -1.f;
		/** Dónde dar: un punto del antebrazo que la sujeta */
		FVector Mark = FVector(9.f, 42.f, 42.f);
	};

	/** Base: la postura en pie que tenía (y a la que vuelve) */
	CONFINESSALVAJES_API FVesnaTargets Pose(const FVesnaTargets& Base, const FState& State);
}
