// Confines Salvajes

#include "Vesna/VesnaSword.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"

namespace
{
	/** Del origen de la espada (el puño) al arranque de la hoja y a la punta (Tools/adaptar_vesna.py) */
	constexpr float Root = 9.f;
	constexpr float Tip = 65.f;
	constexpr int32 Points = 8;
	/** Medio grosor de lo que choca (cm) */
	constexpr float Thickness = 1.f;
}

void VesnaSword::BladePoints(const FTransform& Sword, TArray<FVector>& Out)
{
	Out.Reset(Points);
	for (int32 Index = 0; Index < Points; ++Index)
	{
		Out.Add(Sword.TransformPosition(FVector(0.f, 0.f, FMath::Lerp(Root, Tip, Index / float(Points - 1)))));
	}
}

namespace
{
	bool Trace(const UWorld& World, const FVector& From, const FVector& To, const AActor* Ignore, FHitResult& Out)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(VesnaSword), false, Ignore);
		return World.SweepSingleByChannel(Out, From, To, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(Thickness), Params);
	}
}

bool VesnaSword::Touches(const UWorld& World, TConstArrayView<FVector> Blade, const AActor* Ignore, FHitResult& Out)
{
	for (int32 Index = 1; Index < Blade.Num(); ++Index)
	{
		if (Trace(World, Blade[Index - 1], Blade[Index], Ignore, Out))
		{
			return true;
		}
	}
	return false;
}

bool VesnaSword::Sweep(const UWorld& World, TConstArrayView<FVector> From, TConstArrayView<FVector> To,
	const AActor* Ignore, FHitResult& Out)
{
	// El camino de cada punto, primero lo que antes toca
	float First = 2.f;
	for (int32 Index = 0; Index < To.Num() && Index < From.Num(); ++Index)
	{
		FHitResult Hit;
		if (Trace(World, From[Index], To[Index], Ignore, Hit) && Hit.Time < First)
		{
			First = Hit.Time;
			Out = Hit;
		}
	}
	return First <= 1.f || Touches(World, To, Ignore, Out);
}
