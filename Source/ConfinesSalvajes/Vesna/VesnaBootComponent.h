// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VesnaBootComponent.generated.h"

class SWidget;

class UStaticMeshComponent;

/**
 *  La bota de Vesna. Con un botón se descalza (la bota queda en el suelo y su piel al aire: lleva la etiqueta
 *  "PielDesnuda") y con el mismo vuelve a ponérsela, si la tiene cerca: anda hasta el sitio y la recoge de donde está.
 */
UCLASS(ClassGroup = (Vesna), meta = (BlueprintSpawnableComponent))
class CONFINESSALVAJES_API UVesnaBootComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVesnaBootComponent();

	/** Desde cuánto de lejos se pone a ir a por la bota (cm) */
	static constexpr float PickupRange = 250.f;

	/** El botón: quitársela o ponérsela */
	UFUNCTION(BlueprintCallable, Category = "Vesna")
	void Press();

	/** La bota no está en el pie */
	UFUNCTION(BlueprintPure, Category = "Vesna")
	bool IsBare() const { return bBare; }

	/** Desde que atiende al botón hasta que vuelve a estar en pie */
	UFUNCTION(BlueprintPure, Category = "Vesna")
	bool IsBusy() const { return Phase != EPhase::None; }

	/** Descalza y junto a la bota: el aviso «B» está a la vista */
	bool IsPromptShown() const { return bPrompt; }

	/** El gesto en sí: la pose la marca VesnaBoot::Pose y no las marchas */
	bool IsChanging() const { return Phase == EPhase::Changing; }
	/** Instante del gesto sobre el tiempo de quitársela (ponérsela lo recorre al revés) */
	float GetPoseTime() const;
	float GetClock() const { return IdleClock; }

	/** Dónde está la bota cuando no la lleva puesta, en el mundo */
	FTransform GetBootTransform() const { return BootAt; }

	/** Al reaparecer: calzada otra vez */
	void Reset();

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
		/** Va a ponerse donde se la quitó: rodea por el lado sin bota y se pone detrás, para llegar mirando al mismo lado */
		Around,
		Behind,
		Approaching,
		Changing
	};

	bool CanStart() const;
	/** Hay sitio detrás y a la izquierda para sentarse */
	bool HasRoom(const FVector& Feet, float Yaw) const;
	bool Walk(const FVector& Goal, float Tolerance, float DeltaTime);
	void Begin();
	void Show(bool bLoose);
	/** La bota suelta, creada de antemano y con sus texturas a tope para que no aparezca gris */
	void MakeLooseBoot();
	void Finish();
	/** La enganchan o cae a mitad: la bota se queda donde toque */
	void Interrupt();
	void Say(const TCHAR* Message) const;

	EPhase Phase = EPhase::None;
	bool bBare = false;
	bool bPutOn = false;
	/** La bota está fuera del pie ahora mismo */
	bool bLoose = false;
	bool bPrompt = false;
	TSharedPtr<SWidget> PromptWidget;
	/** Al empezar se dibuja un instante, diminuta, para que el motor la tenga lista antes de usarla (s) */
	float WarmUp = 1.f;
	float Time = 0.f;
	float IdleClock = 0.f;
	/** Dónde estaba al quitársela: los pies y el giro */
	FVector Spot = FVector::ZeroVector;
	float SpotYaw = 0.f;
	/** Por dónde rodea para no llevarse la bota por delante con la muleta */
	FVector Detour = FVector::ZeroVector;
	/** Lo que le faltaba para estar justo ahí: se corrige en los primeros instantes */
	FVector Slip = FVector::ZeroVector;
	float SlipYaw = 0.f;
	FTransform BootAt = FTransform::Identity;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> LooseBoot;
};
