// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Hurgador/HurgadorPose.h"
#include "CSHurgador.generated.h"

class UBoxComponent;
class UCapsuleComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 *  La madriguera y su Hurgador. El frente del actor (+X) es la punta de la lágrima, por donde entran los surcos.
 *  Está oculto hasta que nota piel desnuda cerca, y entonces la sigue, o hasta que oye un ruido fuerte, y entonces
 *  va a por el sitio donde ha sonado. Tiembla la tierra, asoma, tantea y lanza el garfio a lo que tenga a su alcance.
 *  Si el garfio cierra sobre el tobillo de Vesna, tira de ella (UVesnaDragComponent).
 *  Sobre la boca no se puede andar, y asomado es sólido: las armas chocan con sus mallas y nadie lo atraviesa.
 */
UCLASS()
class CONFINESSALVAJES_API ACSHurgador : public AActor
{
	GENERATED_BODY()

public:

	ACSHurgador();

	virtual void Tick(float DeltaSeconds) override;
	virtual void PostRegisterAllComponents() override;

	/** Un ruido: si llega hasta aquí, va a por ese sitio */
	void Hear(const FVector& Where, float Radius, AActor* Source);

	/** Cuánto sigue pendiente de un ruido después de oírlo (s): da tiempo a asomar y lanzar */
	UPROPERTY(EditAnywhere, Category = "Hurgador", meta = (ClampMin = 0))
	float NoiseMemory = 5.5f;

	/** Un peón con esta etiqueta va enseñando piel */
	static const FName BareSkinTag;

	/** A qué distancia nota la piel (cm) */
	UPROPERTY(EditAnywhere, Category = "Hurgador", meta = (ClampMin = 0))
	float NoticeRange = 550.f;

	/** Para pruebas: nota a quien se acerque, vaya como vaya */
	UPROPERTY(EditAnywhere, Category = "Hurgador")
	bool bSensesAnyone = false;

	/** A cuánto del hueco del garfio tiene que estar el tobillo para quedar enganchado (cm) */
	UPROPERTY(EditAnywhere, Category = "Hurgador", meta = (ClampMin = 0))
	float CatchRadius = 30.f;

	/** Vida que quita el garfio al engancharla, y cada tirón mientras la arrastra */
	UPROPERTY(EditAnywhere, Category = "Hurgador", meta = (ClampMin = 0))
	float BiteDamage = 15.f;

	UPROPERTY(EditAnywhere, Category = "Hurgador", meta = (ClampMin = 0))
	float TugDamage = 5.f;

	const FHurgadorMind& GetMind() const { return Mind; }
	/** El centro del garfio que sujeta, en el mundo */
	FVector GetHookLocation() const { return GetActorTransform().TransformPosition(Mind.GetHook()); }
	/** Un punto del antebrazo que sujeta, cerca de la muñeca, en el mundo */
	FVector GetForearmLocation() const;
	/** La pieza de ese antebrazo, donde se queda clavado el virote */
	USceneComponent* GetForearmPiece() const;
	/** Golpes en el brazo que sujeta */
	void HitArm(int32 Count) { Mind.Hit(Count); }
	/** Escondido herido: se le puede quemar. Ver FHurgadorMind */
	bool IsWounded() const { return Mind.IsWounded(); }
	void HoldStill(bool bHold) { Mind.HoldStill(bHold); }
	void Ignite() { Mind.Ignite(); }
	/** Ha muerto quemado: queda en el suelo y no vuelve */
	bool IsDead() const { return Mind.IsDead(); }
	/** Están todas las mallas */
	bool HasModel() const;

	/** Cuánto más allá del contorno de la lágrima llega el cierre de la boca: el aro entero y sitio para la contera (cm) */
	static constexpr float MouthMargin = 36.f;
	/** Ese punto del mundo cae sobre la boca de alguna madriguera */
	static bool IsOverMouth(const UWorld& World, const FVector& Point);

private:

	/** El peón más cercano al que nota */
	const APawn* Sensed() const;
	void ApplyPose();
	/** El garfio acaba de llegar: mira si ha cerrado sobre algún tobillo */
	void Catch();
	void ShakeGround();
	/** Llamas, humo, resplandor y lo chamuscado de la muerte */
	void ShowFire(float DeltaSeconds);
	void Scorch(float Amount);
	/** Aparta a quien haya quedado dentro de una parte que se mueve */
	void Shove(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Den;

	/** Brazo, antebrazo, garfio y pinza de cada lado */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> ArmPieces;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> NeckPieces;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> HeadPiece;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> JawPiece;

	/** Terrones sueltos alrededor: saltan cuando tiembla */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Clods;

	TArray<FVector> ClodHomes;

	/** Un tramo sólido del cuerpo, sobre una de las piezas */
	struct FSolid
	{
		const UStaticMeshComponent* Piece = nullptr;
		FVector From = FVector::ZeroVector, To = FVector::ZeroVector;
		float Radius = 0.f;
		/** De qué brazo es; -1 la cabeza y el cuello */
		int32 Arm = -1;
	};
	TArray<FSolid> Solids;

	UPROPERTY()
	TArray<TObjectPtr<UCapsuleComponent>> Bodies;

	/** El cerco invisible alrededor de la boca */
	UPROPERTY()
	TArray<TObjectPtr<UBoxComponent>> MouthWall;
	FHurgadorMind Mind;

	/** Dónde arde cuando muere: una pieza y un punto en ella */
	struct FFlameSeat
	{
		const UStaticMeshComponent* Piece = nullptr;
		FVector Offset = FVector::ZeroVector;
		float Size = 1.f;
	};
	TArray<FFlameSeat> FlameSeats;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Flames;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> MouthFlames;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Smoke;
	UPROPERTY()
	TObjectPtr<UPointLightComponent> Glow;
	/** Lo chamuscado: un color de cada material y el que tenía */
	struct FScorch
	{
		TObjectPtr<UMaterialInstanceDynamic> Material;
		FName Name;
		FLinearColor Base;
	};
	TArray<FScorch> Scorches;
	float Scorched = -1.f;
	float FireClock = 0.f;
	/** El último ruido oído (en el mundo) y cuánto le dura el interés */
	FVector HeardAt = FVector::ZeroVector;
	float HeardFor = 0.f;
	/** Si los ruidos vienen seguidos del mismo, hacia dónde y cómo de deprisa se mueve: se les adelanta */
	FVector HeardDrift = FVector::ZeroVector;
	float HeardAge = 0.f;
	TWeakObjectPtr<AActor> HeardFrom;
	/** Dónde calcula que está ahora lo que oye */
	FVector HeardSpot() const;
	float ShakeClock = 0.f;
};
