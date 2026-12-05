// Confines Salvajes

#include "Combat/CSHealthBarComponent.h"
#include "Combat/CSHealthComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
	/** Se queda a la vista y después se desvanece (s) */
	constexpr float Stays = 3.f;
	constexpr float Fades = 0.8f;
	const FVector2D BarSize(220.f, 9.f);
	const FVector2D Margin(32.f, 32.f);

	class SCSHealthBar : public SLeafWidget
	{
	public:

		SLATE_BEGIN_ARGS(SCSHealthBar) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, UCSHealthBarComponent* InOwner)
		{
			Owner = InOwner;
			SetVisibility(EVisibility::HitTestInvisible);
			SetCanTick(false);
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return BarSize; }

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
			FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
		{
			const UCSHealthBarComponent* Bar = Owner.Get();
			const float Alpha = Bar ? Bar->GetOpacity() : 0.f;
			if (Alpha <= 0.f)
			{
				return Layer;
			}
			const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
			const FVector2D At(Margin.X, Geometry.GetLocalSize().Y - Margin.Y - BarSize.Y);
			const auto Box = [&](const FVector2D& Where, const FVector2D& Extent, FLinearColor Color)
			{
				Color.A *= Alpha;
				FSlateDrawElement::MakeBox(Out, ++Layer, Geometry.ToPaintGeometry(FVector2f(Extent), FSlateLayoutTransform(FVector2f(Where))),
					White, ESlateDrawEffect::None, Color);
			};
			Box(At - FVector2D(2.f, 2.f), BarSize + FVector2D(4.f, 4.f), FLinearColor(0.f, 0.f, 0.f, 0.6f));
			// Lo recién perdido, claro; lo que queda, rojo óxido como su pañuelo
			Box(At, FVector2D(BarSize.X * Bar->GetLost(), BarSize.Y), FLinearColor(0.85f, 0.7f, 0.5f, 0.9f));
			Box(At, FVector2D(BarSize.X * Bar->GetShown(), BarSize.Y), FLinearColor(0.35f, 0.06f, 0.03f, 1.f));
			return Layer;
		}

	private:

		TWeakObjectPtr<UCSHealthBarComponent> Owner;
	};
}

UCSHealthBarComponent::UCSHealthBarComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

float UCSHealthBarComponent::Opacity(float Since)
{
	return Since < 0.f ? 0.f : 1.f - FMath::Clamp((Since - Stays) / Fades, 0.f, 1.f);
}

void UCSHealthBarComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UCSHealthComponent* Health = GetOwner()->FindComponentByClass<UCSHealthComponent>())
	{
		Health->OnDamaged.AddUObject(this, &UCSHealthBarComponent::HandleDamaged);
	}
}

void UCSHealthBarComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Widget && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
	}
	Widget.Reset();
	Super::EndPlay(Reason);
}

void UCSHealthBarComponent::HandleDamaged(float Damage, const FVector& Direction)
{
	SinceHit = 0.f;
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Widget && Pawn && Pawn->IsLocallyControlled() && GetWorld()->IsGameWorld() && GEngine && GEngine->GameViewport)
	{
		Widget = SNew(SCSHealthBar, this);
		GEngine->GameViewport->AddViewportWidgetContent(Widget.ToSharedRef(), 5);
	}
}

void UCSHealthBarComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const UCSHealthComponent* Health = GetOwner()->FindComponentByClass<UCSHealthComponent>();
	if (!Health)
	{
		return;
	}
	Shown = Health->GetHealth() / FMath::Max(Health->MaxHealth, 1.f);
	if (SinceHit >= 0.f)
	{
		SinceHit += DeltaTime;
	}
	// La parte perdida espera un momento y se vacía
	Lost = Shown >= Lost ? Shown : (SinceHit > 0.5f ? FMath::FInterpConstantTo(Lost, Shown, DeltaTime, 0.6f) : Lost);
}
