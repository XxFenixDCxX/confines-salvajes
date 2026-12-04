// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VesnaStanceComponent.generated.h"

class UEnhancedInputComponent;
class UInputAction;
class UInputMappingContext;
class UStaticMesh;
class UStaticMeshComponent;

/** Qué lleva Vesna en la mano */
UENUM(BlueprintType)
enum class EVesnaStance : uint8
{
	/** Muleta/bastón: puede correr */
	Movement	UMETA(DisplayName = "Movimiento (muleta)"),
	/** Arma: solo puede andar */
	Combat		UMETA(DisplayName = "Combate (arma)")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVesnaStanceChanged, EVesnaStance, NewStance);

/**
 *  Mecánica central: Vesna no puede correr con un arma en la mano,
 *  pero sí con la muleta que se fabricó ella misma.
 *  Controla el modo actual, la velocidad del personaje y el objeto visible en la mano.
 */
UCLASS(ClassGroup = (Vesna), meta = (BlueprintSpawnableComponent))
class CONFINESSALVAJES_API UVesnaStanceComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVesnaStanceComponent();

	UFUNCTION(BlueprintCallable, Category = "Vesna")
	void SetStance(EVesnaStance NewStance);

	UFUNCTION(BlueprintCallable, Category = "Vesna")
	void ToggleStance();

	/** Indica si el jugador está pidiendo correr (botón mantenido) */
	UFUNCTION(BlueprintCallable, Category = "Vesna")
	void SetWantsToRun(bool bNewWantsToRun);

	UFUNCTION(BlueprintPure, Category = "Vesna")
	EVesnaStance GetStance() const { return Stance; }

	UFUNCTION(BlueprintPure, Category = "Vesna")
	bool CanRun() const { return Stance == EVesnaStance::Movement; }

	UFUNCTION(BlueprintPure, Category = "Vesna")
	bool IsRunning() const { return bWantsToRun && CanRun(); }

	/** Velocidad máxima que corresponde al estado actual */
	UFUNCTION(BlueprintPure, Category = "Vesna")
	float GetTargetSpeed() const;

	/** Crea las acciones de input del modo y las enlaza */
	void BindInput(UEnhancedInputComponent* Input);

	/** Contexto de mapeo creado por BindInput */
	UInputMappingContext* GetMappingContext() const { return MappingContext; }

	UPROPERTY(BlueprintAssignable, Category = "Vesna")
	FOnVesnaStanceChanged OnStanceChanged;

	/** Velocidad andando con la muleta (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Velocidad", meta = (ClampMin = 0))
	float CrutchWalkSpeed = 250.f;

	/** Velocidad corriendo con la muleta (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Velocidad", meta = (ClampMin = 0))
	float CrutchRunSpeed = 500.f;

	/** Velocidad con el arma en la mano (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Velocidad", meta = (ClampMin = 0))
	float CombatWalkSpeed = 200.f;

	/** Hueso o socket de la mano donde se coloca el objeto */
	UPROPERTY(EditAnywhere, Category = "Vesna|Objetos")
	FName HandSocket = TEXT("hand_r");

	/** Malla de la muleta */
	UPROPERTY(EditAnywhere, Category = "Vesna|Objetos")
	TSoftObjectPtr<UStaticMesh> CrutchMesh;

	/** Malla del arma (de momento, un bloque provisional) */
	UPROPERTY(EditAnywhere, Category = "Vesna|Objetos")
	TSoftObjectPtr<UStaticMesh> WeaponMesh;

	/** Ajuste de la muleta respecto a la mano */
	UPROPERTY(EditAnywhere, Category = "Vesna|Objetos")
	FTransform CrutchOffset;

	/** Ajuste del arma respecto a la mano */
	UPROPERTY(EditAnywhere, Category = "Vesna|Objetos")
	FTransform WeaponOffset;

protected:

	virtual void BeginPlay() override;

private:

	void ApplySpeed();
	void UpdateProps();
	UStaticMeshComponent* CreateProp(const TSoftObjectPtr<UStaticMesh>& Mesh, const FTransform& Offset);

	void StartRunning() { SetWantsToRun(true); }
	void StopRunning() { SetWantsToRun(false); }

	UPROPERTY(VisibleAnywhere, Category = "Vesna")
	EVesnaStance Stance = EVesnaStance::Movement;

	bool bWantsToRun = false;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> CrutchProp;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> WeaponProp;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RunAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ToggleStanceAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;
};
