// Confines Salvajes

#pragma once

#include "CoreMinimal.h"

struct FHitResult;

/** Contra qué choca la hoja de la espada */
namespace VesnaSword
{
	/** Puntos de la hoja, de junto a la guarda a la punta, dado el sitio de la espada (Z hacia la punta) */
	CONFINESSALVAJES_API void BladePoints(const FTransform& Sword, TArray<FVector>& Out);

	/** ¿Está la hoja tocando algo donde está? */
	CONFINESSALVAJES_API bool Touches(const UWorld& World, TConstArrayView<FVector> Blade, const AActor* Ignore, FHitResult& Out);

	/** ¿Toca algo al pasar de From a To, o ya en To? */
	CONFINESSALVAJES_API bool Sweep(const UWorld& World, TConstArrayView<FVector> From, TConstArrayView<FVector> To,
		const AActor* Ignore, FHitResult& Out);
}
