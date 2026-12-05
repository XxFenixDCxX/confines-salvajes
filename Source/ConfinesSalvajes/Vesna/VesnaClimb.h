// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Vesna/VesnaGait.h"

/**
 *  Trepar: posturas de paso calculadas por código, sin secuencias.
 *  Espacio del borde: origen en el suelo, al pie de la pared y frente a ella. +Y hacia dentro de la pared,
 *  +X a la izquierda de quien la mira, +Z arriba. El canto del borde está en Y = 0, Z = altura.
 */
namespace VesnaClimb
{
	/** Alturas de borde que sabe trepar (cm sobre sus pies) */
	constexpr float MinHeight = 45.f;
	/** Hasta aquí (la cintura) se sienta en el borde y gira; por encima se iza a pulso */
	constexpr float WaistHeight = 110.f;
	constexpr float MaxHeight = 205.f;
	/** A qué distancia de la pared se arrima antes de empezar, y a cuál acaba arriba, rodilla en tierra */
	constexpr float StartDistance = 44.f;
	constexpr float EndDistance = 45.f;
	/** Fondo libre que necesita arriba: ella y la muleta tumbada */
	constexpr float Depth = 150.f;

	struct FFrame
	{
		/** Pies del cuerpo (origen de la malla) en el espacio del borde, y su giro: 0 = de cara a la pared */
		FVector Root = FVector::ZeroVector;
		float Yaw = 0.f;
		/** Objetivos en el espacio de la malla, como los de las marchas */
		FVesnaTargets Targets;
	};

	CONFINESSALVAJES_API float Duration(float Height);

	/** IdleTime: reloj de la respiración al empezar, para enlazar con el reposo sin saltos */
	CONFINESSALVAJES_API FFrame Evaluate(float Height, float Time, float IdleTime);
}
