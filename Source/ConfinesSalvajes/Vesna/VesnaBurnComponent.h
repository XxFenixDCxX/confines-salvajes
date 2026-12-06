// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VesnaBurnComponent.generated.h"

class ACSHurgador;
class SWidget;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 *  La quema del Hurgador. Vesna lleva un hato de brea colgado de la mochila; con un botón, cerca de una madriguera
 *  cuyo Hurgador se ha escondido herido, se coloca junto a la boca (nunca por los surcos), lo prende y lo mete.
 */
UCLASS(ClassGroup = (Vesna), meta = (BlueprintSpawnableComponent))
class CONFINESSALVAJES_API UVesnaBurnComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVesnaBurnComponent();

	/** Desde cuánto de lejos del borde atiende al botón (cm) */
	static constexpr float StartRange = 150.f;

	/** El botón */
	UFUNCTION(BlueprintCallable, Category = "Vesna")
	void Press();

	UFUNCTION(BlueprintPure, Category = "Vesna")
	bool HasBundle() const { return bHasBundle; }

	/** Desde que atiende al botón hasta que vuelve a andar a su aire */
	UFUNCTION(BlueprintPure, Category = "Vesna")
	bool IsBusy() const { return Phase != EPhase::None; }

	/** El gesto en sí: la pose la marca VesnaBurn::Pose y no las marchas */
	bool IsBurning() const { return Phase == EPhase::Gesture; }
	float GetPoseTime() const { return Time; }

	/** Se puede quemar ahora mismo: el aviso «E» está a la vista */
	bool IsPromptShown() const { return bPrompt; }

	/** Al reaparecer: el hato vuelve a la mochila */
	void Reset();

	/** Dónde está el hato que se ve, en el mundo */
	FTransform GetBundleTransform() const;

	UPROPERTY(EditAnywhere, Category = "Vesna|Quema")
	TSoftObjectPtr<UStaticMesh> BundleMesh;

	UPROPERTY(EditAnywhere, Category = "Vesna|Quema")
	TSoftObjectPtr<UStaticMesh> CordMesh;

	UPROPERTY(EditAnywhere, Category = "Vesna|Quema")
	TSoftObjectPtr<UStaticMesh> EmbersMesh;

	UPROPERTY(EditAnywhere, Category = "Vesna|Quema")
	TSoftObjectPtr<UStaticMesh> FlintMesh;

	UPROPERTY(EditAnywhere, Category = "Vesna|Quema")
	TSoftObjectPtr<UStaticMesh> SteelMesh;

	UPROPERTY(EditAnywhere, Category = "Vesna|Quema")
	TSoftObjectPtr<UStaticMesh> FlameMesh;

	UPROPERTY(EditAnywhere, Category = "Vesna|Quema")
	TSoftObjectPtr<UStaticMesh> ShortFlameMesh;

	UPROPERTY(EditAnywhere, Category = "Vesna|Quema")
	TSoftObjectPtr<UStaticMesh> InnerFlameMesh;

	UPROPERTY(EditAnywhere, Category = "Vesna|Quema")
	TSoftObjectPtr<UStaticMesh> SparkMesh;

	UPROPERTY(EditAnywhere, Category = "Vesna|Quema")
	TSoftObjectPtr<UStaticMesh> SmokeMesh;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:

	enum class EPhase : uint8
	{
		None,
		/** Guarda el arma, se levanta, se para */
		Preparing,
		/** Va hasta su sitio junto a la boca */
		Walking,
		Gesture,
		/** Se aparta del borde */
		Leaving
	};

	bool CanStart() const;
	/** La madriguera más cercana a la que llega, o nada */
	ACSHurgador* Nearest() const;
	/** Dónde ponerse junto a su boca y por dónde ir sin pisarla; falso si no hay sitio */
	bool Plan(const ACSHurgador& Den);
	bool Walk(const FVector& Goal, float Tolerance);
	void Begin();
	void Finish();
	void Abort();
	void ShowBundle();
	void ShowEffects(float DeltaTime);
	void HideEffects();
	void Say(const TCHAR* Message) const;
	UStaticMeshComponent* CreatePiece(const TSoftObjectPtr<UStaticMesh>& Mesh, bool bWorld);

	EPhase Phase = EPhase::None;
	bool bPrompt = false;
	TSharedPtr<SWidget> PromptWidget;
	bool bHasBundle = true;
	float Time = 0.f;
	TWeakObjectPtr<ACSHurgador> Target;
	/** Puntos por los que va, en el mundo; el último es el sitio */
	TArray<FVector> Route;
	int32 Leg = 0;
	/** Donde está de pie junto a la boca (los pies) y mirando hacia ella */
	FVector Spot = FVector::ZeroVector;
	float SpotYaw = 0.f;
	FVector Slip = FVector::ZeroVector;
	float SlipYaw = 0.f;
	/** Dónde estaba colgado al cogerlo, para que no salte */
	FTransform TakenBundle = FTransform::Identity, TakenCord = FTransform::Identity;
	bool bTaken = false;
	float FireClock = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> PackBundle;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> PackCord;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Bundle;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Cord;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Embers;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Flint;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Steel;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Flames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Sparks;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Smoke;
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Glow;
};
