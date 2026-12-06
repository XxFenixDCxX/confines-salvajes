// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Vesna/VesnaCombat.h"
#include "Vesna/VesnaGait.h"
#include "VesnaStanceComponent.generated.h"

class UCSHealthComponent;
class UEnhancedInputComponent;
class UInputAction;
class UInputMappingContext;
class USkeletalMesh;
class USkeletalMeshComponent;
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

/** Cómo de baja está */
UENUM(BlueprintType)
enum class EVesnaPosture : uint8
{
	Standing	UMETA(DisplayName = "En pie"),
	Crouched	UMETA(DisplayName = "Agachada"),
	/** Rodilla a tierra y la muleta tumbada al lado: quieta y estable */
	Kneeling	UMETA(DisplayName = "Rodilla a tierra")
};

/** Aspecto de Vesna según el momento de la historia */
UENUM(BlueprintType)
enum class EVesnaLook : uint8
{
	/** 18 años, en los huertos: delantal, sin mochila ni bestiario */
	Gardens		UMETA(DisplayName = "Huertos (18)"),
	/** 20 años: mochila, bestiario, espada y ballesta a la espalda */
	Merchant	UMETA(DisplayName = "Mercader (20)")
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

	/** Atiende a su vida: al recibir daño se encoge */
	void WatchHealth(UCSHealthComponent* Health);

	/** Encaja un golpe que la empuja hacia Direction (en el mundo; cero si no se sabe: de frente) */
	void Flinch(const FVector& Direction);

	/** Mientras encaja un golpe no anda, no salta, no trepa ni atiende a atacar o agacharse */
	UFUNCTION(BlueprintPure, Category = "Vesna")
	bool IsHurt() const { return Hurt.Time >= 0.f; }

	const FVesnaHurt& GetHurt() const { return Hurt; }

	/** La enganchan del tobillo: ya solo atiende a atacar. bCrutchOnly: sin arma en la mano */
	void Seized(bool bCrutchOnly);
	/** Vuelve a estar en pie y a atender */
	void Freed();
	/** Suelta a bocajarro el virote que tenía puesto */
	void SpendBolt(USceneComponent& On, const FVector& At);

	/** Se queda sin vida: ya no atiende a nada */
	void Collapse();

	/** Suelta el arma que tenga en la mano (nullptr si no tiene) y deja de colocarla */
	UStaticMeshComponent* LetGoOfWeapon();
	/** Suelta la muleta y deja de colocarla: dónde estaban el extremo de arriba y la contera. false si ya estaba en el suelo */
	bool LetGoOfCrutch(FVector& Top, FVector& Tip, FVector& Facing);
	/** Coloca las dos piezas de la muleta entre la contera y el extremo de arriba */
	void SetCrutch(const FVector& Top, const FVector& Tip, const FVector& Facing);

	/** Vuelve a estar como al empezar: en pie, con la muleta, las armas a la espalda y la ballesta cargada */
	void Revive();

	bool IsLocked() const { return bLocked; }

	/** Enseña la pierna desnuda en vez de la bota puesta */
	void SetBarefoot(bool bNewBarefoot) { bBarefoot = bNewBarefoot; UpdateProps(); }

	/** Trepando no atiende a los botones de armas, atacar, agacharse ni correr */
	void SetLocked(bool bNewLocked) { bLocked = bNewLocked; bCrouchHeld = false; }

	/** Elige un arma y la saca (si ya empuñaba la otra, la cambia) */
	void DrawWeapon(EVesnaWeapon NewWeapon);

	/** Arma elegida: la que saca al pasar a modo combate */
	EVesnaWeapon GetWeapon() const { return Weapon; }

	/** Botón de agacharse: un toque agacha o levanta; mantenido estando quieta, apoya la rodilla */
	void PressCrouch();
	void ReleaseCrouch();

	UFUNCTION(BlueprintCallable, Category = "Vesna")
	void SetPosture(EVesnaPosture NewPosture);

	UFUNCTION(BlueprintPure, Category = "Vesna")
	EVesnaPosture GetPosture() const { return Posture; }

	/** Botón de atacar: ver FVesnaCombat */
	void PressAttack();
	void ReleaseAttack() { Combat.ReleaseAttack(); }
	/** Botón de apuntar la ballesta, mantenido */
	void SetWantsToAim(bool bAim) { Combat.SetAimHeld(bAim); }

	const FVesnaCombat& GetCombat() const { return Combat; }

	UFUNCTION(BlueprintCallable, Category = "Vesna")
	void SetLook(EVesnaLook NewLook);

	UFUNCTION(BlueprintPure, Category = "Vesna")
	EVesnaLook GetLook() const { return Look; }

	/** Indica si el jugador está pidiendo correr (botón mantenido) */
	UFUNCTION(BlueprintCallable, Category = "Vesna")
	void SetWantsToRun(bool bNewWantsToRun);

	UFUNCTION(BlueprintPure, Category = "Vesna")
	EVesnaStance GetStance() const { return Stance; }

	UFUNCTION(BlueprintPure, Category = "Vesna")
	bool CanRun() const { return Stance == EVesnaStance::Movement; }

	UFUNCTION(BlueprintPure, Category = "Vesna")
	bool IsRunning() const { return bWantsToRun && CanRun() && !IsHandlingWeapon() && Posture == EVesnaPosture::Standing; }

	/** Todavía tiene el arma o la muleta a medio cambiar */
	bool IsHandlingWeapon() const;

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
	float CrutchWalkSpeed = 110.f;

	/** Velocidad corriendo con la muleta (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Velocidad", meta = (ClampMin = 0))
	float CrutchRunSpeed = 380.f;

	/** Velocidad con el arma en la mano (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Velocidad", meta = (ClampMin = 0))
	float CombatWalkSpeed = 160.f;

	/** Velocidad avanzando mientras apunta (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Velocidad", meta = (ClampMin = 0))
	float AimWalkSpeed = 70.f;

	/** Velocidad de salida del virote (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Objetos", meta = (ClampMin = 0))
	float BoltSpeed = 2200.f;

	/** Daño de cada golpe de espada */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Daño", meta = (ClampMin = 0))
	float SlashDamage = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Daño", meta = (ClampMin = 0))
	float BackhandDamage = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Daño", meta = (ClampMin = 0))
	float ThrustDamage = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Daño", meta = (ClampMin = 0))
	float BoltDamage = 35.f;

	/** Hasta dónde se oye cada cosa que hace (cm). Andando y agachada no hace ruido */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Ruido", meta = (ClampMin = 0))
	float RunNoise = 450.f;

	/** Al caer de un salto o de un desnivel */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Ruido", meta = (ClampMin = 0))
	float LandNoise = 500.f;

	/** La cuerda de la ballesta */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Ruido", meta = (ClampMin = 0))
	float ShotNoise = 300.f;

	/** La espada o el virote contra algo: suena donde pega */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Ruido", meta = (ClampMin = 0))
	float HitNoise = 400.f;

	/** Velocidad avanzando agachada (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Velocidad", meta = (ClampMin = 0))
	float CrouchSpeed = 55.f;

	/** Distancia por ciclo avanzando agachada (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Animación", meta = (ClampMin = 20))
	float CrouchStride = 60.f;

	/** Media altura de la cápsula agachada (cm) */
	UPROPERTY(EditAnywhere, Category = "Vesna|Cuerpo", meta = (ClampMin = 42))
	float CrouchedHalfHeight = 64.f;

	/** Distancia que avanza Vesna en un ciclo de andar con la muleta (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Animación", meta = (ClampMin = 20))
	float CrutchStride = 105.f;

	/** Distancia por ciclo corriendo con la muleta (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Animación", meta = (ClampMin = 20))
	float CrutchRunStride = 210.f;

	/** Distancia por ciclo avanzando con el arma (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vesna|Animación", meta = (ClampMin = 20))
	float CombatStride = 125.f;

	/** Cuerpo y ropa comunes a los dos aspectos (Tools/adaptar_vesna.py) */
	UPROPERTY(EditAnywhere, Category = "Vesna|Cuerpo")
	TSoftObjectPtr<USkeletalMesh> BodyMesh;

	/** Piezas que solo lleva en los huertos; siguen la pose del cuerpo */
	UPROPERTY(EditAnywhere, Category = "Vesna|Cuerpo")
	TArray<TSoftObjectPtr<USkeletalMesh>> GardenParts;

	/** Piezas que lleva de mercader; siguen la pose del cuerpo */
	UPROPERTY(EditAnywhere, Category = "Vesna|Cuerpo")
	TArray<TSoftObjectPtr<USkeletalMesh>> MerchantParts;

	/** La bota puesta y la pierna desnuda, que siguen la pose del cuerpo, y la bota suelta */
	UPROPERTY(EditAnywhere, Category = "Vesna|Cuerpo")
	TSoftObjectPtr<USkeletalMesh> BootMesh;

	UPROPERTY(EditAnywhere, Category = "Vesna|Cuerpo")
	TSoftObjectPtr<USkeletalMesh> BareFootMesh;

	UPROPERTY(EditAnywhere, Category = "Vesna|Cuerpo")
	TSoftObjectPtr<UStaticMesh> LooseBootMesh;

	/** Hueso o socket de la mano donde se coloca el objeto */
	UPROPERTY(EditAnywhere, Category = "Vesna|Objetos")
	FName HandSocket = TEXT("hand_r");

	/** Muleta telescópica: fuste con la contera... */
	UPROPERTY(EditAnywhere, Category = "Vesna|Objetos")
	TSoftObjectPtr<UStaticMesh> CrutchMesh;

	/** ...y travesaño con el vástago que sale de él para llegar a la axila */
	UPROPERTY(EditAnywhere, Category = "Vesna|Objetos")
	TSoftObjectPtr<UStaticMesh> CrutchTopMesh;

	/** Espada y ballesta: la misma malla a la espalda y en la mano */
	UPROPERTY(EditAnywhere, Category = "Vesna|Objetos")
	TSoftObjectPtr<UStaticMesh> SwordMesh;

	UPROPERTY(EditAnywhere, Category = "Vesna|Objetos")
	TSoftObjectPtr<UStaticMesh> CrossbowMesh;

	UPROPERTY(EditAnywhere, Category = "Vesna|Objetos")
	TSoftObjectPtr<UStaticMesh> BoltMesh;

	/** Tramo de cuerda de 1 m, que se estira entre cada punta del arco y la nuez */
	UPROPERTY(EditAnywhere, Category = "Vesna|Objetos")
	TSoftObjectPtr<UStaticMesh> StringMesh;

	/** Punto de agarre en el marco de la mano (X: contra los nudillos, Y: palma, Z: pulgar en la derecha) */
	UPROPERTY(EditAnywhere, Category = "Vesna|Objetos")
	FVector GripOffset = FVector(-4.9f, 3.3f, 1.7f);

protected:

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	void ApplySpeed();
	/** Hacia dónde mira: hacia donde anda, hacia la cámara (apuntando) o hacia ningún lado (encajando un golpe) */
	void ApplyFacing();
	void UpdateHurt(float DeltaTime);
	/** Las zancadas corriendo y los golpes contra el suelo */
	void UpdateNoise(float DeltaTime);
	void HandleDamaged(float Damage, const FVector& Direction) { Flinch(Direction); }
	void CreateParts(const TArray<TSoftObjectPtr<USkeletalMesh>>& Meshes, TArray<TObjectPtr<USkeletalMeshComponent>>& Out);
	void UpdateProps();
	/** Orienta la muleta desde la mano o la axila hasta el punto de apoyo que marca la animación, y la alarga */
	void PlantCrutch();
	/** Pone cada arma en la mano o en la espalda según el gesto */
	void PlaceWeapons();
	/** Cuerda de la ballesta y virote, puesto o en la mano izquierda */
	void PlaceBolt();
	void UpdateCombat(float DeltaTime);
	/**
	 *  Mira si la hoja ha chocado al llegar a la pose de este fotograma. Si es así busca el instante en que toca,
	 *  deja ahí la pose antes de que se dibuje, hace el daño y la hace rebotar
	 */
	void TraceBlade();
	/** Recalcula ya la pose con el golpe en ese instante y da dónde queda la hoja */
	void PoseBlade(float Time, TArray<FVector>& Out);
	void UpdatePosture(float DeltaTime);
	void ShootBolt();
	UStaticMeshComponent* CreateProp(const TSoftObjectPtr<UStaticMesh>& Mesh, const FTransform& Offset);

	void PressBoot();
	void PressBurn();
	void DrawSword() { DrawWeapon(EVesnaWeapon::Sword); }
	void DrawCrossbow() { DrawWeapon(EVesnaWeapon::Crossbow); }
	void StartAiming() { SetWantsToAim(true); }
	void StopAiming() { SetWantsToAim(false); }
	void StartRunning() { SetWantsToRun(true); }
	void StopRunning() { SetWantsToRun(false); }

	UPROPERTY(VisibleAnywhere, Category = "Vesna")
	EVesnaStance Stance = EVesnaStance::Movement;

	UPROPERTY(EditAnywhere, Category = "Vesna|Cuerpo")
	EVesnaLook Look = EVesnaLook::Merchant;

	/** Puntos de la hoja en el fotograma anterior, en el mundo; vacío si no está golpeando */
	TArray<FVector> LastBlade;
	/** ...y de qué golpe y en qué instante */
	EVesnaAttack LastBladeAttack = EVesnaAttack::None;
	float LastBladeTime = 0.f;

	bool bWantsToRun = false;
	bool bLocked = false;
	bool bBarefoot = false;
	/** Cuánto falta para que suene la siguiente zancada, y a qué velocidad venía cayendo */
	float StepNoiseIn = 0.f;
	float FallSpeed = 0.f;

	FVesnaHurt Hurt;
	bool bCrutchLoose = false;
	bool bWeaponLoose = false;
	EVesnaWeapon LooseWeapon = EVesnaWeapon::Sword;
	/** Cómo quedó colocada la muleta la última vez */
	FVector CrutchTop = FVector::ZeroVector, CrutchTipAt = FVector::ZeroVector, CrutchFacing = FVector::ForwardVector;
	TWeakObjectPtr<UCSHealthComponent> Watched;

	EVesnaWeapon Weapon = EVesnaWeapon::Sword;

	FVesnaCombat Combat;

	UPROPERTY(VisibleAnywhere, Category = "Vesna")
	EVesnaPosture Posture = EVesnaPosture::Standing;

	bool bCrouchHeld = false;
	/** El toque que está en curso ya ha hecho algo: soltar no hace nada más */
	bool bCrouchUsed = false;
	float CrouchHeldFor = 0.f;
	/** La cámara baja poco a poco aunque la cápsula cambie de golpe */
	float CameraLift = 0.f;
	float LastHalfHeight = 0.f;

	/** Mientras apunta mira hacia donde mira la cámara */
	bool bFacingCamera = false;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> BoltProp;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> StringProps;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> BootComponents;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> BareFootComponents;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> BootAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> BurnAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> AttackAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> AimAction;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> GardenComponents;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> MerchantComponents;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> CrutchProp;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> CrutchTopProp;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> SwordProp;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> CrossbowProp;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RunAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ToggleStanceAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SwordAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CrossbowAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;
};
