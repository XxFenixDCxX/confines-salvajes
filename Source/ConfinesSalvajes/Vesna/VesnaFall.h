// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Vesna/VesnaGait.h"

/**
 *  La caída de Vesna, por código: encaja el golpe, le falla el apoyo, cede la rodilla, cae sobre la cadera
 *  izquierda y queda tendida de lado. Cae a la izquierda para que las armas de la espalda queden encima.
 *  Todo en el espacio de la malla.
 */
namespace VesnaFall
{
	/** Momentos de la caída (s desde el golpe) */
	constexpr float Buckle = 0.22f;
	constexpr float WeaponLoose = 0.18f;
	constexpr float CrutchLoose = 0.28f;
	constexpr float Knee = 0.62f;
	constexpr float HipDown = 0.98f;
	constexpr float Rest = 1.42f;
	/** Entre estos dos instantes gira sobre el pie hacia donde hay sitio */
	constexpr float TurnFrom = 0.2f;
	constexpr float TurnTo = 0.85f;

	/** El sitio que ocupa tendida, para buscar hacia dónde caer: centro y medidas a media caja */
	inline const FVector LyingCenter(68.f, -22.f, 30.f);
	inline const FVector LyingExtent(62.f, 26.f, 20.f);
	/** Y el del brazo de abajo, estirado por delante de la cabeza a ras de suelo */
	inline const FVector ArmCenter(118.f, -1.f, 12.f);
	inline const FVector ArmExtent(26.f, 13.f, 11.f);

	/** Base: la postura que tenía al recibir el golpe, ya encogida */
	CONFINESSALVAJES_API FVesnaTargets Pose(const FVesnaTargets& Base, float Time);
}
