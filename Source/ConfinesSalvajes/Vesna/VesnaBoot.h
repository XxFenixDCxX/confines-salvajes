// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Vesna/VesnaGait.h"

/**
 *  Quitarse la bota, por código: se sienta apoyándose en la muleta, la deja al lado, se acerca el pie, suelta
 *  las hebillas, saca la bota, la deja de pie junto a ella, recoge la muleta y se levanta. Ponérsela es lo mismo
 *  al revés. Todo en el espacio de la malla y sobre el tiempo de quitársela.
 */
namespace VesnaBoot
{
	/** Sentada del todo (s) */
	constexpr float Sat = 1.35f;
	/** La muleta queda tumbada y suelta */
	constexpr float Laid = 2.f;
	/** Las dos manos en las hebillas */
	constexpr float Reached = 2.7f;
	/** Desde aquí la bota ya no va en el pie: tira de ella */
	constexpr float Detach = 4.3f;
	constexpr float Pulled = 5.1f;
	constexpr float Aside = 5.55f;
	/** La bota queda de pie en el suelo */
	constexpr float Down = 6.1f;
	/** Vuelve a tener la muleta en la mano */
	constexpr float Taken = 7.3f;
	constexpr float Total = 8.7f;

	/** Dónde queda la bota (origen en el tobillo) */
	inline const FVector RestAt(34.f, 8.f, 7.5f);

	/** Base: la postura en pie con la muleta en la mano */
	CONFINESSALVAJES_API FVesnaTargets Pose(const FVesnaTargets& Base, float Time);

	/** La bota llevada en el pie de esa postura (malla SM_Vesna_BotaSuelta) */
	CONFINESSALVAJES_API FTransform OnFoot(const FVesnaTargets& Targets);

	/** La bota ya fuera del pie; solo tiene sentido desde Detach */
	CONFINESSALVAJES_API FTransform Boot(const FVesnaTargets& Base, float Time);
}
