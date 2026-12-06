# Captura en pantalla de las animaciones: añade código TEMPORAL a VesnaStanceComponent.cpp.
# Uso desde la raíz del proyecto: "python3 Tools/captura_vesna.py on", compilar, lanzar con
#   UnrealEditor <uproject> /Game/ThirdPerson/Lvl_ThirdPerson -game -RenderOffscreen -ResX=960 -ResY=720 -ForceRes
#     -UseFixedTimeStep -FPS=30 -VesnaShots -unattended
# Los fotogramas quedan en Saved/VShots. Después "python3 Tools/captura_vesna.py off" y volver a compilar.
import sys
c='Source/ConfinesSalvajes/Vesna/VesnaStanceComponent.cpp'
s=open(c).read()
if sys.argv[1]=='off':
    a=s.index('// TEMPCAP'); b=s.index('\n}\n',s.index('static void VesnaCapture'))+3
    s=s[:a]+s[b:]; s=s.replace('\n	VesnaCapture(GetOwner(), this);','').replace('\n	VesnaInside(GetOwner(), this);','')
else:
    assert '// TEMPCAP' not in s, 'la captura ya esta activada: usa off antes'
    s=s.replace('#include "Vesna/VesnaAnimInstance.h"\n','''#include "Vesna/VesnaAnimInstance.h"
// TEMPCAP
#include "Camera/CameraActor.h"
#include "ConfinesSalvajesCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Vesna/VesnaBolt.h"
#include "Vesna/VesnaClimbComponent.h"
#include "Vesna/VesnaBootComponent.h"
#include "Vesna/VesnaBurn.h"
#include "Vesna/VesnaBurnComponent.h"
#include "Hurgador/HurgadorPose.h"
#include "Vesna/VesnaSword.h"
#include "Combat/CSHealthComponent.h"
#include "Combat/CSTrainingDummy.h"
#include "Combat/CSStrikingPost.h"
#include "Hurgador/CSHurgador.h"
#include "Vesna/VesnaDragComponent.h"
#include "Vesna/VesnaFallComponent.h"
#include "Engine/OverlapResult.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
static void VesnaInside(AActor* Owner, UVesnaStanceComponent* Stance)
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("VesnaGolpe"))) return;
	static int32 F = 0; ++F;
	const FVesnaAttackState& S = Stance->GetCombat().GetState();
	TArray<UStaticMeshComponent*> Props; Owner->GetComponents(Props);
	for (UStaticMeshComponent* Prop : Props)
	{
		if (F < 120 || !Prop->GetStaticMesh() || !Prop->GetStaticMesh()->GetName().EndsWith(TEXT("Espada"))) continue;
		TArray<FVector> Blade; VesnaSword::BladePoints(Prop->GetComponentTransform(), Blade);
		FHitResult Hit; FCollisionQueryParams Q(NAME_None, false, Owner);
		if (Owner->GetWorld()->LineTraceSingleByChannel(Hit, Blade[0], Blade.Last(), ECC_Visibility, Q))
			UE_LOG(LogTemp, Warning, TEXT("DENTRO %d %.1f cm ataque %d"), F, FVector::Dist(Hit.ImpactPoint, Blade.Last()), int32(S.Attack));
		if (S.Attack != EVesnaAttack::None && S.Rebound >= 0.f && S.Rebound < 0.04f)
			UE_LOG(LogTemp, Warning, TEXT("REBOTE %d ataque %d t %.3f punta %s"), F, int32(S.Attack), S.Time, *Blade.Last().ToCompactString());
	}
}
static void VesnaCapture(AActor* Owner, UVesnaStanceComponent* Stance)
{
	if (FParse::Param(FCommandLine::Get(), TEXT("VesnaJugar")))
	{
		// Para probar a mano: pone un Hurgador en el sitio de las capturas, sin tocar el nivel ni la camara
		static int32 J = 0; static ACSHurgador* Den = nullptr; ++J;
		if (J == 60 && Owner && Owner->GetWorld()) Den = Owner->GetWorld()->SpawnActor<ACSHurgador>(FVector(-700.f, 200.f, 0.f), FRotator::ZeroRotator);
		if (Den && J % 120 == 0 && GEngine) GEngine->AddOnScreenDebugMessage(77, 2.f, FColor::Orange, FString::Printf(TEXT("Hurgador %d  herido %d"), int32(Den->GetMind().GetState()), Den->IsWounded()));
		return;
	}
	if (!FParse::Param(FCommandLine::Get(), TEXT("VesnaShots"))) return;
	static int32 F = 0; static ACameraActor* Cam = nullptr; static FVector Start; static FRotator Face; ++F;
	ACharacter* C = Cast<ACharacter>(Owner); APlayerController* PC = C ? Cast<APlayerController>(C->GetController()) : nullptr;
	if (!PC) return;
	if (!Cam) { Cam = C->GetWorld()->SpawnActor<ACameraActor>(); Cam->GetCameraComponent()->SetFieldOfView(35.f); Cam->GetCameraComponent()->bConstrainAspectRatio = false; }
	if (F == 55) { Start = C->GetActorLocation(); Face = C->GetActorRotation(); }
	if (FParse::Param(FCommandLine::Get(), TEXT("VesnaBota")))
	{
		// Se quita la bota, anda descalza, vuelve y se la pone. -VesnaVista=N elige la camara
		AConfinesSalvajesCharacter* V = Cast<AConfinesSalvajesCharacter>(C);
		UVesnaBootComponent* Boot = C->FindComponentByClass<UVesnaBootComponent>();
		static FVector Ahead, Right;
		if (F == 55) { PC->SetControlRotation(Face); Ahead = Face.Vector(); Right = FRotationMatrix(Face).GetUnitAxis(EAxis::Y); }
		if (F == 90 || F == 470) Boot->Press();
		if (F >= 380 && F < 415) C->AddMovementInput(Ahead, 1.f);
		if (F >= 425 && F < 450) C->AddMovementInput(-Ahead, 1.f);
		if (F >= 860 && F < 895) C->AddMovementInput(Ahead, 1.f);
		int32 View = 0; FParse::Value(FCommandLine::Get(), TEXT("VesnaVista="), View);
		const FVector Ways[] = { Ahead * 0.75f - Right * 0.66f + FVector(0, 0, 0.38f), Right * 1.f + Ahead * 0.12f + FVector(0, 0, 0.3f),
			-Right * 1.f + Ahead * 0.08f + FVector(0, 0, 0.22f), Ahead * 1.f - Right * 0.05f + FVector(0, 0, 0.32f), -Ahead * 0.45f - Right * 0.7f + FVector(0, 0, 0.75f), Ahead * 0.35f + Right * 0.08f + FVector(0, 0, 1.f) };
		if (F == 56)
		{
			TArray<AActor*> All; UGameplayStatics::GetAllActorsOfClass(C, ACSTrainingDummy::StaticClass(), All);
			TArray<AActor*> Posts; UGameplayStatics::GetAllActorsOfClass(C, ACSStrikingPost::StaticClass(), Posts); All.Append(Posts);
			for (AActor* Each : All) Each->SetActorHiddenInGame(true);
		}
		const FVector Middle = Start - FVector(0, 0, 28.f) + Ahead * 12.f;
		const FVector Eye = Middle + Ways[View].GetSafeNormal() * 600.f;
		if (F == 56)
		{
			UPointLightComponent* Fill = NewObject<UPointLightComponent>(Cam);
			Fill->SetupAttachment(Cam->GetRootComponent());
			Fill->RegisterComponent();
			Fill->SetIntensityUnits(ELightUnits::Candelas);
			Fill->SetIntensity(22.f);
			Fill->SetAttenuationRadius(1200.f);
			Fill->SetCastShadows(false);
		}
		Cam->SetActorLocationAndRotation(Eye, (Middle - Eye).Rotation());
		PC->SetViewTarget(Cam);
		const UVesnaAnimInstance* A = Cast<UVesnaAnimInstance>(C->GetMesh()->GetAnimInstance());
		if (A && Boot->IsChanging() && F % 3 == 0)
		{
			const USkeletalMeshComponent* M = C->GetMesh();
			const FVesnaTargets& T = A->GetTargets();
			const auto Fist = [&](const TCHAR* Bone, bool bRight, const FVector& Offset)
			{
				return M->GetSocketTransform(Bone, RTS_Component).TransformPosition(UVesnaAnimInstance::HandFrame(M->GetSkeletalMeshAsset(), bRight).RotateVector(Offset));
			};
			UE_LOG(LogTemp, Warning, TEXT("MANOS %d t %.2f der %.1f izq %.1f pie %.1f"), F, Boot->GetPoseTime(),
				FVector::Dist(Fist(TEXT("hand_r"), true, Stance->GripOffset), T.ClimbRight.Grip) * T.ClimbRight.Weight,
				FVector::Dist(Fist(TEXT("hand_l"), false, -Stance->GripOffset), T.ClimbLeft.Grip) * T.ClimbLeft.Weight,
				FVector::Dist(M->GetSocketTransform(TEXT("foot_l"), RTS_Component).GetLocation(), T.Ankle));
		}
		if (F % 30 == 0) UE_LOG(LogTemp, Warning, TEXT("BOTA %d descalza %d ocupada %d en %s"), F, Boot->IsBare(), Boot->IsBusy(), *(C->GetActorLocation() - Start).ToCompactString());
		if (F >= 70) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("VShots/f%04d.png"), F), false, false);
		if (F > 910) FPlatformMisc::RequestExit(false);
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("VesnaQuema")))
	{
		// El Hurgador ya herido y escondido; Vesna esta a un costado, pulsa y quema el hato. -VesnaVista=N elige la camara
		static ACSHurgador* H = nullptr;
		const FVector Den(-700.f, 200.f, 0.f);
		UVesnaBurnComponent* Burn = C->FindComponentByClass<UVesnaBurnComponent>();
		if (F == 55)
		{
			H = C->GetWorld()->SpawnActor<ACSHurgador>(Den, FRotator::ZeroRotator);
			C->SetActorLocationAndRotation(Den + FVector(-45.f, -215.f, Start.Z), FRotator(0.f, 90.f, 0.f));
			PC->SetControlRotation(FRotator(0.f, 90.f, 0.f));
			// -VesnaRodeo: empieza delante, entre los surcos, y tiene que rodear hasta un costado
			if (FParse::Param(FCommandLine::Get(), TEXT("VesnaRodeo"))) C->SetActorLocationAndRotation(Den + FVector(205.f, -15.f, Start.Z), FRotator(0.f, 180.f, 0.f));
			FHurgadorMind& Mind = const_cast<FHurgadorMind&>(H->GetMind());
			for (int32 I = 0; I < 900 && !Mind.HasStruck(); ++I) Mind.Tick(1.f / 60.f, true, FVector(180.f, 0.f, 0.f));
			Mind.Seize(); Mind.Hit(FHurgadorMind::HitsToRelease);
			for (int32 I = 0; I < 160; ++I) Mind.Tick(1.f / 60.f, false, FVector::ZeroVector);
			UE_LOG(LogTemp, Warning, TEXT("QUEMA %d herido %d"), F, Mind.IsWounded());
			TArray<AActor*> All; UGameplayStatics::GetAllActorsOfClass(C, ACSTrainingDummy::StaticClass(), All);
			TArray<AActor*> Posts; UGameplayStatics::GetAllActorsOfClass(C, ACSStrikingPost::StaticClass(), Posts); All.Append(Posts);
			for (AActor* Each : All) Each->SetActorHiddenInGame(true);
			UPointLightComponent* Fill = NewObject<UPointLightComponent>(Cam);
			Fill->SetupAttachment(Cam->GetRootComponent());
			Fill->RegisterComponent();
			Fill->SetIntensityUnits(ELightUnits::Candelas);
			Fill->SetIntensity(18.f);
			Fill->SetAttenuationRadius(1200.f);
			Fill->SetCastShadows(false);
		}
		if (F < 56) return;
		if (F == 100) Burn->Press();
		int32 View = 0; FParse::Value(FCommandLine::Get(), TEXT("VesnaVista="), View);
		const FVector Ways[] = { FVector(0.75f, 0.65f, 0.45f), FVector(-1.f, 0.08f, 0.22f), FVector(-0.25f, 1.f, 0.5f), FVector(0.4f, -1.f, 0.55f), FVector(0.03f, -0.12f, 1.f), FVector(1.f, -0.08f, 0.22f), FVector(0.45f, -1.f, 0.5f), FVector(1.f, 0.5f, 0.45f), FVector(-0.5f, 0.9f, 0.55f) };
		static FVector Look = FVector::ZeroVector;
		const FVector Wanted = View >= 6 ? Den + FVector(40.f, 0.f, 45.f) : C->GetActorLocation() + FVector(0.f, 28.f, -48.f);
		Look = F == 56 ? Wanted : FMath::VInterpTo(Look, Wanted, 1.f / 30.f, 4.f);
		const FVector Eye = Look + Ways[View].GetSafeNormal() * (View == 4 ? 620.f : View >= 6 ? 640.f : 520.f);
		Cam->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
		PC->SetViewTarget(Cam);
		const UVesnaAnimInstance* A = Cast<UVesnaAnimInstance>(C->GetMesh()->GetAnimInstance());
		const USkeletalMeshComponent* M = C->GetMesh();
		if (A && Burn->IsBurning() && F % 3 == 0)
		{
			const FVesnaTargets& T = A->GetTargets();
			const auto Fist = [&](const TCHAR* Bone, bool bRight, const FVector& Offset)
			{
				return M->GetSocketTransform(Bone, RTS_Component).TransformPosition(UVesnaAnimInstance::HandFrame(M->GetSkeletalMeshAsset(), bRight).RotateVector(Offset));
			};
			const auto Bone = [&](const TCHAR* Name) { return M->GetSocketLocation(Name) - Den; };
			const auto Out = [&](const TCHAR* Name) { return HurgadorShape::Outside(FVector2D(Bone(Name))); };
			UE_LOG(LogTemp, Warning, TEXT("QUEMA %d t %.2f mano der %.1f izq %.1f pie %.1f | fuera: cabeza %.0f(z %.0f) rodilla %.0f z %.0f manos %.0f(z %.0f) %.0f(z %.0f) | hato %s"), F, Burn->GetPoseTime(),
				FVector::Dist(Fist(TEXT("hand_r"), true, Stance->GripOffset), T.ClimbRight.Grip) * T.ClimbRight.Weight,
				FVector::Dist(Fist(TEXT("hand_l"), false, -Stance->GripOffset), T.ClimbLeft.Grip) * T.ClimbLeft.Weight,
				FVector::Dist(M->GetSocketTransform(TEXT("foot_l"), RTS_Component).GetLocation(), T.Ankle),
				Out(TEXT("head")), Bone(TEXT("head")).Z, Out(TEXT("calf_l")), Bone(TEXT("calf_l")).Z, Out(TEXT("hand_r")), Bone(TEXT("hand_r")).Z, Out(TEXT("hand_l")), Bone(TEXT("hand_l")).Z,
				*(Burn->GetBundleTransform().GetLocation() - Den).ToCompactString());
			if (T.CrutchLay >= 1.f && F % 15 == 0)
			{
				const FTransform W = M->GetComponentTransform();
				UE_LOG(LogTemp, Warning, TEXT("QUEMA %d muleta tumbada fuera %.0f y %.0f"), F, HurgadorShape::Outside(FVector2D(W.TransformPosition(T.LaidTip) - Den)), HurgadorShape::Outside(FVector2D(W.TransformPosition(T.LaidTop) - Den)));
			}
			static bool bLogged = false;
			if (!bLogged && Burn->GetPoseTime() >= VesnaBurn::Reached - 0.05f)
			{
				bLogged = true;
				UE_LOG(LogTemp, Warning, TEXT("QUEMA %d nudo colgado en malla %s, mano va a %s"), F, *M->GetComponentTransform().InverseTransformPosition(Burn->GetBundleTransform().GetLocation()).ToCompactString(), *T.ClimbLeft.Grip.ToCompactString());
			}
		}
		if (A && Burn->IsBurning() && Burn->GetPoseTime() > VesnaBurn::Unhooked && Burn->GetPoseTime() < VesnaBurn::Gripped)
		{
			// Holgura entre el hato y la pierna, el munon y el delantal (negativa: se cortan)
			const FTransform H2 = Burn->GetBundleTransform();
			const auto Gap = [&](const TCHAR* From, const TCHAR* To, float Radius)
			{
				float Best = 1000.f;
				for (int32 I = 0; I <= 20; ++I)
				{
					const FVector P = H2.TransformPosition(FVector(FMath::Lerp(-13.f, 16.f, I / 20.f), 0.f, 0.f));
					Best = FMath::Min(Best, float(FMath::PointDistToSegment(P, M->GetSocketLocation(From), M->GetSocketLocation(To))) - Radius - 5.5f);
				}
				return Best;
			};
			static float Least[3] = { 1000.f, 1000.f, 1000.f };
			const float Each[3] = { Gap(TEXT("thigh_l"), TEXT("calf_l"), 7.f), Gap(TEXT("calf_l"), TEXT("foot_l"), 5.5f), Gap(TEXT("pelvis"), TEXT("spine_03"), 13.f) };
			for (int32 I = 0; I < 3; ++I) if (Each[I] < Least[I]) { Least[I] = Each[I]; UE_LOG(LogTemp, Warning, TEXT("QUEMA %d t %.2f holgura minima %d: %.1f cm"), F, Burn->GetPoseTime(), I, Each[I]); }
		}
		static int32 Was = -1; const int32 Now = (Burn->IsBusy() ? 1 : 0) + (Burn->IsBurning() ? 2 : 0) + (Burn->HasBundle() ? 4 : 0);
		if (Now != Was) { Was = Now; UE_LOG(LogTemp, Warning, TEXT("QUEMA %d ocupada %d gesto %d hato %d Vesna %s fuera %.0f giro %.0f"), F, Burn->IsBusy(), Burn->IsBurning(), Burn->HasBundle(), *(C->GetActorLocation() - Den).ToCompactString(), HurgadorShape::Outside(FVector2D(C->GetActorLocation() - Den)), C->GetActorRotation().Yaw); }
		static EHurgadorState Last = EHurgadorState::Hidden;
		if (H && H->GetMind().GetState() != Last) { Last = H->GetMind().GetState(); UE_LOG(LogTemp, Warning, TEXT("QUEMA %d estado hurgador %d"), F, int32(Last)); }
		if (F >= 90) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("VShots/f%04d.png"), F), FParse::Param(FCommandLine::Get(), TEXT("VesnaUI")), false);
		if (FParse::Param(FCommandLine::Get(), TEXT("VesnaRodeo")) && F % 6 == 0 && Burn->IsBusy() && !Burn->IsBurning()) UE_LOG(LogTemp, Warning, TEXT("QUEMA %d andando %s fuera %.0f"), F, *(C->GetActorLocation() - Den).ToCompactString(), HurgadorShape::Outside(FVector2D(C->GetActorLocation() - Den)));
		if (F > (FParse::Param(FCommandLine::Get(), TEXT("VesnaRodeo")) ? 640 : View >= 6 ? 700 : 520)) FPlatformMisc::RequestExit(false);
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("VesnaSolido")))
	{
		// La boca no se pisa (anda, salta y la rodea) y el Hurgador asomado es solido: tropieza con el brazo,
		// le da con la espada y le clava un virote. -VesnaCenital: desde arriba
		static ACSHurgador* H = nullptr;
		const FVector Den(-700.f, 200.f, 0.f);
		if (F == 55)
		{
			H = C->GetWorld()->SpawnActor<ACSHurgador>(Den, FRotator::ZeroRotator);
			C->SetActorLocationAndRotation(Den + FVector(20.f, -320.f, Start.Z), FRotator(0.f, 90.f, 0.f));
			PC->SetControlRotation(FRotator(0.f, 90.f, 0.f));
			TArray<AActor*> All; UGameplayStatics::GetAllActorsOfClass(C, ACSTrainingDummy::StaticClass(), All);
			TArray<AActor*> Posts; UGameplayStatics::GetAllActorsOfClass(C, ACSStrikingPost::StaticClass(), Posts); All.Append(Posts);
			for (AActor* Each : All) Each->SetActorHiddenInGame(true);
		}
		if (F < 56) return;
		if (F >= 70 && F < 195) C->AddMovementInput(FVector(0.f, 1.f, 0.f), 1.f);
		if (F == 150) C->Jump();
		if (F >= 195 && F < 270) C->AddMovementInput(FVector(1.f, 0.35f, 0.f).GetSafeNormal(), 1.f);
		if (F == 280) { C->SetActorLocationAndRotation(Den + FVector(62.f, 290.f, Start.Z), FRotator(0.f, -90.f, 0.f)); PC->SetControlRotation(FRotator(0.f, -90.f, 0.f)); }
		if (F == 290) C->Tags.Add(ACSHurgador::BareSkinTag);
		if (F >= 420 && F < 500) C->AddMovementInput(FVector(0.f, -1.f, 0.f), 1.f);
		if (F == 510) Stance->DrawWeapon(EVesnaWeapon::Sword);
		if (F == 550 || F == 645) { Stance->PressCrouch(); Stance->ReleaseCrouch(); }
		if (F == 585 || F == 625) Stance->PressAttack();
		if (F == 588 || F == 628) Stance->ReleaseAttack();
		if (F == 665) Stance->DrawWeapon(EVesnaWeapon::Crossbow);
		if (F == 725) { Stance->SetWantsToAim(true); PC->SetControlRotation(FRotator(-27.f, -90.f, 0.f)); }
		if (F == 755) Stance->PressAttack();
		if (F == 758) Stance->ReleaseAttack();
		if (F == 800) { Stance->SetWantsToAim(false); C->Tags.Remove(ACSHurgador::BareSkinTag); }
		USkeletalMeshComponent* B = C->GetMesh();
		const UVesnaAnimInstance* A = Cast<UVesnaAnimInstance>(B->GetAnimInstance());
		const bool bFoot = ACSHurgador::IsOverMouth(*C->GetWorld(), B->GetSocketLocation(TEXT("foot_l")));
		const bool bTip = A && ACSHurgador::IsOverMouth(*C->GetWorld(), B->GetComponentTransform().TransformPosition(A->GetTargets().CrutchTip));
		float Near = 1000.f;
		if (A)
		{
			const FVector Tip = B->GetComponentTransform().TransformPosition(A->GetTargets().CrutchTip) - Den;
			for (int32 I = 0; I < 720; ++I) Near = FMath::Min(Near, float(FVector::Dist2D(Tip, HurgadorShape::Teardrop(2.f * PI * I / 720.f))));
			if (bTip) UE_LOG(LogTemp, Warning, TEXT("SOLIDO %d contera a %.1f del contorno, z %.1f"), F, Near, Tip.Z);
		}
		if (bFoot) UE_LOG(LogTemp, Warning, TEXT("SOLIDO %d sobre la boca: pie %d contera %d"), F, bFoot, bTip);
		if (A && Stance->GetCombat().GetState().Rebound >= 0.f && Stance->GetCombat().GetState().Rebound < 0.04f) UE_LOG(LogTemp, Warning, TEXT("SOLIDO %d la espada rebota"), F);
		if (A && H && F >= 400 && F % 5 == 0)
		{
			// Holgura entre sus piernas, la muleta y las armas y el cuerpo del Hurgador (negativa: lo atraviesa)
			TArray<UCapsuleComponent*> Solid; H->GetComponents(Solid);
			const auto Gap = [&](const FVector& P, const FVector& Q, float Thick)
			{
				float Least = 1000.f;
				for (const UCapsuleComponent* Each : Solid)
				{
					const FVector Axis = Each->GetComponentQuat().GetUpVector() * (Each->GetScaledCapsuleHalfHeight() - Each->GetScaledCapsuleRadius());
					FVector On, Off; FMath::SegmentDistToSegmentSafe(P, Q, Each->GetComponentLocation() - Axis, Each->GetComponentLocation() + Axis, On, Off);
					Least = FMath::Min(Least, float(FVector::Dist(On, Off)) - Each->GetScaledCapsuleRadius() - Thick);
				}
				return Least;
			};
			const auto Bone = [&](const TCHAR* Name) { return B->GetSocketLocation(Name); };
			const FTransform W = B->GetComponentTransform();
			const FVesnaTargets& T = A->GetTargets();
			UE_LOG(LogTemp, Warning, TEXT("SOLIDO %d holgura muslo %.0f espinilla %.0f pie %.0f munon %.0f muleta %.0f"), F,
				Gap(Bone(TEXT("thigh_l")), Bone(TEXT("calf_l")), 7.f), Gap(Bone(TEXT("calf_l")), Bone(TEXT("foot_l")), 6.f),
				Gap(Bone(TEXT("foot_l")), Bone(TEXT("ball_l")), 5.f), Gap(Bone(TEXT("thigh_r")), Bone(TEXT("calf_r")), 7.f),
				Gap(W.TransformPosition(T.CrutchTip), W.TransformPosition(Stance->GetStance() == EVesnaStance::Combat ? T.HeldTop : T.ClimbRight.Grip), 2.f));
		}
		static EHurgadorState Last = EHurgadorState::Hidden;
		if (H && H->GetMind().GetState() != Last) { Last = H->GetMind().GetState(); UE_LOG(LogTemp, Warning, TEXT("SOLIDO %d estado %d"), F, int32(Last)); }
		if (F % 15 == 0) UE_LOG(LogTemp, Warning, TEXT("SOLIDO %d Vesna %s"), F, *(C->GetActorLocation() - Den).ToCompactString());
		TArray<AActor*> Bolts; UGameplayStatics::GetAllActorsOfClass(C, AVesnaBolt::StaticClass(), Bolts);
		for (AActor* Each : Bolts) if (F % 10 == 0) UE_LOG(LogTemp, Warning, TEXT("SOLIDO %d virote %s en %s de %s"), F, *(Each->GetActorLocation() - Den).ToCompactString(), *GetNameSafe(Each->GetRootComponent()->GetAttachParent()), *GetNameSafe(Each->GetAttachParentActor()));
		const bool bTop = FParse::Param(FCommandLine::Get(), TEXT("VesnaCenital"));
		const FVector Look = Den + FVector(20.f, 20.f, 40.f);
		const FVector From = bTop ? FVector(0.15f, -0.02f, 1.f) : FVector(0.95f, -0.22f, 0.55f);
		if (F == 56)
		{
			UPointLightComponent* Fill = NewObject<UPointLightComponent>(Cam);
			Fill->SetupAttachment(Cam->GetRootComponent());
			Fill->RegisterComponent();
			Fill->SetIntensityUnits(ELightUnits::Candelas);
			Fill->SetIntensity(40.f);
			Fill->SetAttenuationRadius(1800.f);
			Fill->SetCastShadows(false);
		}
		const FVector Eye = Look + From.GetSafeNormal() * (bTop ? 1250.f : 1150.f);
		Cam->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
		PC->SetViewTarget(Cam);
		if (F >= 70) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("VShots/f%04d.png"), F), false, false);
		if (F > 900) FPlatformMisc::RequestExit(false);
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("VesnaHurgador")))
	{
		// El Hurgador creado al vuelo: Vesna calzada, luego descalza (la etiqueta), se mueve y se va.
		// Con -VesnaOido va calzada: anda sin ruido, corre, salta, y se aparta cuando le lanza el garfio
		static ACSHurgador* H = nullptr;
		const bool bHear = FParse::Param(FCommandLine::Get(), TEXT("VesnaOido"));
		const FVector Den(-700.f, 200.f, 0.f);
		// -VesnaAgarre: quieta y descalza hasta que la engancha; con -VesnaEspada o -VesnaBallesta va armada; con -VesnaRendida no golpea
		const bool bGrab = FParse::Param(FCommandLine::Get(), TEXT("VesnaAgarre"));
		const bool bSword = FParse::Param(FCommandLine::Get(), TEXT("VesnaEspada"));
		const bool bBow = FParse::Param(FCommandLine::Get(), TEXT("VesnaBallesta"));
		// Con la barra de vida a la vista; -VesnaHerida: llega ya malherida
		const bool bShowBar = bGrab;
		if (F == 55)
		{
			H = C->GetWorld()->SpawnActor<ACSHurgador>(Den, FRotator::ZeroRotator);
			C->SetActorLocationAndRotation(Den + FVector(330.f, 0.f, Start.Z), FRotator(0.f, 180.f, 0.f));
			PC->SetControlRotation(FRotator(0.f, 180.f, 0.f));
		}
		if (F < 56) return;
		AConfinesSalvajesCharacter* V = Cast<AConfinesSalvajesCharacter>(C);
		if (bGrab)
		{
			static int32 SeizedAt = 0;
			UVesnaDragComponent* Drag = C->FindComponentByClass<UVesnaDragComponent>();
			if (F == 56) C->SetActorLocationAndRotation(Den + FVector(200.f, 25.f, Start.Z), FRotator(0.f, 187.f, 0.f));
			if (F == 56) PC->SetControlRotation(FRotator(0.f, 180.f, 0.f));
			if (F == 60 && (bSword || bBow)) Stance->DrawWeapon(bSword ? EVesnaWeapon::Sword : EVesnaWeapon::Crossbow);
			UCSHealthComponent* Life = C->FindComponentByClass<UCSHealthComponent>();
			if (F == 100 && FParse::Param(FCommandLine::Get(), TEXT("VesnaHerida"))) Life->Wound(80.f);
			static float Was = 100.f;
			if (Life->GetHealth() != Was) { Was = Life->GetHealth(); UE_LOG(LogTemp, Warning, TEXT("HURGADOR %d vida %.0f"), F, Was); }
			if (F == 110) C->Tags.Add(ACSHurgador::BareSkinTag);
			if (SeizedAt == 0 && Drag && Drag->IsSeized())
			{
				SeizedAt = F;
				C->Tags.Remove(ACSHurgador::BareSkinTag);
				UE_LOG(LogTemp, Warning, TEXT("HURGADOR %d agarrada"), F);
			}
			if (SeizedAt > 0 && !FParse::Param(FCommandLine::Get(), TEXT("VesnaRendida")))
			{
				const int32 Since = F - SeizedAt;
				if (Since == 36 || Since == 58 || Since == 80) { Stance->PressAttack(); Stance->ReleaseAttack(); }
			}
			static bool bWas = false;
			if (bWas && Drag && !Drag->IsSeized()) UE_LOG(LogTemp, Warning, TEXT("HURGADOR %d libre en %s"), F, *(C->GetActorLocation() - Den).ToCompactString());
			bWas = Drag && Drag->IsSeized();
			if (bWas)
			{
				USkeletalMeshComponent* B = C->GetMesh();
				const FVector Hip = B->GetSocketLocation(TEXT("thigh_l")), Knee = B->GetSocketLocation(TEXT("calf_l")), Ank = B->GetSocketLocation(TEXT("foot_l"));
				const auto ToLeg = [&](const FVector& P) { return FMath::Min(FMath::PointDistToSegment(P, Hip, Knee), FMath::PointDistToSegment(P, Knee, Ank)); };
				const FTransform W = B->GetComponentTransform();
				const FVesnaTargets& T = Cast<UVesnaAnimInstance>(B->GetAnimInstance())->GetTargets();
				const FVector Low = W.TransformPosition(T.CrutchTip);
				const FVector High = W.TransformPosition(bSword || bBow ? T.HeldTop : T.ClimbRight.Grip);
				float Crutch = 1000.f;
				FVector E2, W2;
				H->GetMind().GetPose().Arm[H->GetMind().GetStrikingArm()].Solve(E2, W2);
				float Stick = 1000.f;
				for (int32 I = 0; I <= 40; ++I)
				{
					const FVector P = FMath::Lerp(Low, High, I / 40.f);
					Crutch = FMath::Min(Crutch, ToLeg(P));
					Stick = FMath::Min(Stick, float(FMath::PointDistToSegment(P, H->GetActorTransform().TransformPosition(W2), H->GetActorTransform().TransformPosition(E2))));
				}
				UE_LOG(LogTemp, Warning, TEXT("MULETA %d swing %.2f brazo %.1f punta-z %.1f"), F, Drag->GetState().Swing, Stick, Low.Z);
				float Blade = 1000.f, Hit = 1000.f, Floor = 1000.f;
				TArray<UStaticMeshComponent*> Props; C->GetComponents(Props);
				for (UStaticMeshComponent* Prop : Props)
				{
					if (!bSword || !Prop->GetStaticMesh() || !(Prop->GetStaticMesh()->GetName().Contains(TEXT("Espada")) || Prop->GetStaticMesh()->GetName().Contains(TEXT("Sword")))) continue;
					TArray<FVector> Points; VesnaSword::BladePoints(Prop->GetComponentTransform(), Points);
					for (int32 I = 1; I < Points.Num(); ++I) for (int32 K = 0; K <= 5; ++K)
					{
						const FVector P = FMath::Lerp(Points[I - 1], Points[I], K / 5.f);
						Blade = FMath::Min(Blade, ToLeg(P));
						Floor = FMath::Min(Floor, float(P.Z));
						FVector Elbow, Wrist;
						H->GetMind().GetPose().Arm[H->GetMind().GetStrikingArm()].Solve(Elbow, Wrist);
						Hit = FMath::Min(Hit, float(FMath::PointDistToSegment(P, H->GetActorTransform().TransformPosition(Wrist), H->GetActorTransform().TransformPosition(Elbow))));
					}
				}
				for (UStaticMeshComponent* Prop : Props)
				{
					if (!Prop->GetStaticMesh() || !Prop->GetStaticMesh()->GetName().EndsWith(TEXT("Ballesta"))) continue;
					const FBox Box = Prop->GetStaticMesh()->GetBoundingBox();
					const FTransform X = Prop->GetComponentTransform();
					float Near = 1000.f, Under = 1000.f;
					for (int32 I = 0; I <= 20; ++I) for (const auto& Seg : { TPair<FVector, FVector>(Hip, Knee), TPair<FVector, FVector>(Knee, Ank) })
					{
						const FVector P = FMath::Lerp(Seg.Key, Seg.Value, I / 20.f);
						Near = FMath::Min(Near, float(FVector::Dist(P, X.TransformPosition(Box.GetClosestPointTo(X.InverseTransformPosition(P))))));
					}
					for (int32 I = 0; I < 8; ++I) Under = FMath::Min(Under, float(X.TransformPosition(FVector(I & 1 ? Box.Max.X : Box.Min.X, I & 2 ? Box.Max.Y : Box.Min.Y, I & 4 ? Box.Max.Z : Box.Min.Z)).Z));
					UE_LOG(LogTemp, Warning, TEXT("BALLESTA %d swing %.2f pierna %.1f suelo %.1f caja %s"), F, Drag->GetState().Swing, Near, Under, *Box.GetSize().ToCompactString());
				}
				UE_LOG(LogTemp, Warning, TEXT("MEDIDA %d swing %.2f hoja-pierna %.1f hoja-brazo %.1f hoja-z %.1f muleta-pierna %.1f"), F, Drag->GetState().Swing, Blade, Hit, Floor, Crutch);
			}
			if (bWas && F % 10 == 0)
			{
				const FVector Foot = C->GetMesh()->GetSocketLocation(TEXT("foot_l"));
				UE_LOG(LogTemp, Warning, TEXT("HURGADOR %d pie %s garfio %s golpes %d"), F, *(Foot - Den).ToCompactString(), *(H->GetHookLocation() - Den).ToCompactString(), H->GetMind().GetHits());
			}
		}
		else if (!bHear)
		{
			if (F == 90) C->Tags.Add(ACSHurgador::BareSkinTag);
			if (F >= 330 && F < 370) C->AddMovementInput(FVector(0.f, 1.f, 0.f), 1.f);
			if (F >= 450 && F < 530) C->AddMovementInput(FVector(0.f, -1.f, 0.f), 1.f);
			if (F == 620) C->Tags.Remove(ACSHurgador::BareSkinTag);
		}
		else
		{
			if (F == 56) C->SetActorLocationAndRotation(Den + FVector(190.f, -600.f, Start.Z), FRotator(0.f, 90.f, 0.f));
			if (F == 56) PC->SetControlRotation(FRotator(0.f, 90.f, 0.f));
			// Andando, sin ruido
			if (F >= 70 && F < 140) C->AddMovementInput(FVector(0.f, 1.f, 0.f), 1.f);
			// Corre y se para delante
			if (F == 160) Stance->SetWantsToRun(true);
			if (F >= 160 && F < 190) C->AddMovementInput(FVector(0.f, 1.f, 0.f), 1.f);
			if (F == 190) Stance->SetWantsToRun(false);
			// Se aparta andando mientras asoma
			if (F >= 272 && F < 306) C->AddMovementInput(FVector(1.f, 0.f, 0.f), 1.f);
			// Vuelve en silencio, salta y se vuelve a apartar
			if (F >= 345 && F < 379) C->AddMovementInput(FVector(-1.f, 0.f, 0.f), 1.f);
			if (F == 392) C->Jump();
			if (F >= 425 && F < 475) C->AddMovementInput(FVector(1.f, 0.f, 0.f), 1.f);
			if (H && H->GetMind().HasStruck())
			{
				const FVector Hook = Den + FHurgadorMind::HookCentre(H->GetMind().GetPose().Arm[H->GetMind().GetStrikingArm()]);
				UE_LOG(LogTemp, Warning, TEXT("HURGADOR %d lanza a %s, Vesna a %.0f cm"), F, *(Hook - Den).ToCompactString(), FVector::Dist2D(Hook, C->GetActorLocation()));
			}
			if (F % 15 == 0) UE_LOG(LogTemp, Warning, TEXT("HURGADOR %d Vesna %s"), F, *(C->GetActorLocation() - Den).ToCompactString());
		}
		const bool bClose = FParse::Param(FCommandLine::Get(), TEXT("VesnaCerca"));
		const bool bSide = FParse::Param(FCommandLine::Get(), TEXT("VesnaLado"));
		const bool bTop = FParse::Param(FCommandLine::Get(), TEXT("VesnaCenital"));
		FVector Look = Den + FVector(bClose ? 10.f : 120.f, 0.f, bClose ? 40.f : 30.f);
		FVector From = bSide ? FVector(0.02f, -1.f, 0.12f) : bTop ? FVector(0.12f, -0.05f, 1.f)
			: bClose ? FVector(0.72f, -0.62f, 0.33f) : FVector(0.42f, -0.8f, 0.52f);
		const float Distance = bClose ? 560.f : bTop ? 1150.f : bHear ? 1650.f : 1250.f;
		if (F == 56)
		{
			UPointLightComponent* Fill = NewObject<UPointLightComponent>(Cam);
			Fill->SetupAttachment(Cam->GetRootComponent());
			Fill->RegisterComponent();
			Fill->SetIntensityUnits(ELightUnits::Candelas);
			Fill->SetIntensity(bClose ? 18.f : 40.f);
			Fill->SetAttenuationRadius(1800.f);
			Fill->SetCastShadows(false);
		}
		if (bGrab)
		{
			Look = Den + FVector(bClose ? 140.f : 150.f, 10.f, 35.f);
			From = bSide ? FVector(0.02f, -1.f, 0.14f) : bTop ? FVector(0.12f, -0.05f, 1.f) : bClose ? FVector(0.75f, -0.6f, 0.4f) : FVector(0.45f, -0.82f, 0.5f);
		}
		const FVector Eye = Look + From.GetSafeNormal() * (bGrab ? (bClose ? 520.f : bTop ? 900.f : 950.f) : Distance);
		Cam->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
		PC->SetViewTarget(Cam);
		static EHurgadorState Last = EHurgadorState::Hidden;
		if (H && H->GetMind().GetState() != Last)
		{
			Last = H->GetMind().GetState();
			UE_LOG(LogTemp, Warning, TEXT("HURGADOR %d estado %d"), F, int32(Last));
		}
		if (F >= 70) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("VShots/f%04d.png"), F), bShowBar, false);
		if (F > (bGrab ? 540 : bHear ? 720 : bClose || bSide || bTop ? 440 : 765)) FPlatformMisc::RequestExit(false);
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("VesnaAtaque")))
	{
		if (F == 55) PC->SetControlRotation(Face);
		if (F == 70) Stance->DrawWeapon(EVesnaWeapon::Sword);
		// Espada dos veces: tajo, tajo y reves, estocada
		for (const int32 Base : { 0, 180 })
		{
			if (F == Base + 120 || F == Base + 160 || F == Base + 169) Stance->PressAttack();
			if (F == Base + 123 || F == Base + 163 || F == Base + 172) Stance->ReleaseAttack();
			if (F == Base + 215) Stance->PressAttack();
			if (F == Base + 240) Stance->ReleaseAttack();
		}
		// Ballesta: tres disparos con su recarga, y avanzar apuntando
		if (F == 450) { C->SetActorLocationAndRotation(Start, Face); Stance->DrawWeapon(EVesnaWeapon::Crossbow); }
		if (F == 520) Stance->SetWantsToAim(true);
		if (F == 550 || F == 640 || F == 730) Stance->PressAttack();
		if (F == 553 || F == 643 || F == 733) Stance->ReleaseAttack();
		if (F >= 810 && F < 870)
		{
			C->AddMovementInput(Face.Vector(), 1.f);
			if (F % 30 == 0) C->SetActorLocationAndRotation(Start, Face);
		}
		if (F == 875) Stance->SetWantsToAim(false);
		const FVector Ahead = C->GetActorForwardVector(), Side = C->GetActorRightVector();
		FVector From = Ahead * 0.75f + Side * 0.66f;
		float Distance = 520.f;
		const bool bFront = (F >= 285 && F < 440) || (F >= 710 && F < 805);
		if (bFront) From = Ahead * 0.95f - Side * 0.31f;
		if (F >= 620 && F < 710) { From = Side + Ahead * 0.05f; Distance = 480.f; }
		if (F == 56)
		{
			UPointLightComponent* Fill = NewObject<UPointLightComponent>(Cam);
			Fill->SetupAttachment(Cam->GetRootComponent());
			Fill->RegisterComponent();
			Fill->SetIntensityUnits(ELightUnits::Candelas);
			Fill->SetIntensity(45.f);
			Fill->SetAttenuationRadius(1500.f);
			Fill->SetCastShadows(false);
		}
		const FVector Look = C->GetActorLocation() + FVector(0, 0, 8) + Ahead * 20.f;
		const FVector Eye = Look + From.GetSafeNormal() * Distance + FVector(0, 0, 55);
		Cam->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
		PC->SetViewTarget(Cam);
		if (F >= 100) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("VShots/f%04d.png"), F), false, false);
		// Cuarto disparo, de perfil y de lejos: el virote en vuelo y donde se clava
		if (F == 905) { C->SetActorLocationAndRotation(Start, Face); Stance->SetWantsToAim(true); }
		if (F == 935) Stance->PressAttack();
		if (F == 938) Stance->ReleaseAttack();
		if (F >= 900)
		{
			const FVector Middle = C->GetActorLocation() + Ahead * 420.f + FVector(0, 0, 20);
			const FVector Far = Middle + Side * 1500.f + FVector(0, 0, 120);
			Cam->SetActorLocationAndRotation(Far, (Middle - Far).Rotation());
		}
		if (F == 934 || F == 940 || F == 970)
		{
			TArray<AActor*> All; UGameplayStatics::GetAllActorsOfClass(C, AVesnaBolt::StaticClass(), All);
			for (const AActor* Bolt : All) UE_LOG(LogTemp, Warning, TEXT("VIROTE %d %s de %s"), F, *Bolt->GetActorLocation().ToCompactString(), *C->GetActorLocation().ToCompactString());
		}
		if (F > 975) FPlatformMisc::RequestExit(false);
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("VesnaAgachada")))
	{
		AConfinesSalvajesCharacter* V = Cast<AConfinesSalvajesCharacter>(C);
		const auto Tap = [&](int32 At) { if (F == At) Stance->PressCrouch(); if (F == At + 3) Stance->ReleaseCrouch(); };
		const auto Hold = [&](int32 At) { if (F == At) Stance->PressCrouch(); if (F == At + 25) Stance->ReleaseCrouch(); };
		const auto Walk = [&](int32 From, int32 To) { if (F >= From && F < To) { PC->SetControlRotation(Face); V->DoMove(0.f, 1.f); if ((F - From) % 60 == 59) C->SetActorLocationAndRotation(Start, Face); } };
		if (F == 55) PC->SetControlRotation(Face);
		// Con la muleta: agacharse, avanzar, rodilla a tierra y levantarse
		Tap(70); Walk(105, 195); Hold(215); Tap(300); Tap(340);
		// Con la espada: sacar, agacharse, avanzar, tajo, rodilla a tierra
		if (F == 370) { C->SetActorLocationAndRotation(Start, Face); Stance->DrawWeapon(EVesnaWeapon::Sword); }
		Tap(415); Walk(440, 500);
		if (F == 515) Stance->PressAttack(); if (F == 518) Stance->ReleaseAttack();
		Hold(550);
		if (F == 610) Stance->PressAttack(); if (F == 613) Stance->ReleaseAttack();
		Tap(650);
		// Con la ballesta: rodilla a tierra, apuntar, disparar y recargar; luego agachada
		if (F == 670) Stance->DrawWeapon(EVesnaWeapon::Crossbow);
		Hold(735);
		if (F == 785) Stance->SetWantsToAim(true);
		if (F == 815) Stance->PressAttack(); if (F == 818) Stance->ReleaseAttack();
		if (F == 900) Stance->SetWantsToAim(false);
		Tap(925);
		if (F == 945) Stance->SetWantsToAim(true);
		Walk(975, 1020);
		if (F == 1030) Stance->SetWantsToAim(false);
		if (F == 1045) Stance->SetStance(EVesnaStance::Movement);
		Tap(1090);
		const FVector Ahead = Face.Vector(), Side = FRotationMatrix(Face).GetUnitAxis(EAxis::Y);
		FVector From = Ahead * 0.75f + Side * 0.66f;
		if ((F >= 150 && F < 195) || (F >= 470 && F < 500) || (F >= 855 && F < 900)) From = Side + Ahead * 0.05f;
		if ((F >= 255 && F < 300) || (F >= 575 && F < 650) || (F >= 975 && F < 1030)) From = Ahead * 0.8f - Side * 0.6f;
		if (F == 56)
		{
			UPointLightComponent* Fill = NewObject<UPointLightComponent>(Cam);
			Fill->SetupAttachment(Cam->GetRootComponent());
			Fill->RegisterComponent();
			Fill->SetIntensityUnits(ELightUnits::Candelas);
			Fill->SetIntensity(45.f);
			Fill->SetAttenuationRadius(1500.f);
			Fill->SetCastShadows(false);
		}
		const FVector Feet = C->GetActorLocation() - FVector(0, 0, C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		const FVector Look = Feet + FVector(0, 0, 85) + Ahead * 15.f;
		const FVector Eye = Look + From.GetSafeNormal() * 600.f + FVector(0, 0, 85);
		Cam->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
		PC->SetViewTarget(Cam);
		if (F % 15 == 0)
		{
			UE_LOG(LogTemp, Warning, TEXT("BAJA %d giro %.0f mando %.0f"), F, C->GetActorRotation().Yaw - Face.Yaw, PC->GetControlRotation().Yaw - Face.Yaw);
			const USkeletalMeshComponent* M = C->GetMesh();
			UE_LOG(LogTemp, Warning, TEXT("BAJA %d manos %.1f"), F, FVector::Dist(M->GetSocketLocation(TEXT("hand_l")), M->GetSocketLocation(TEXT("hand_r"))));
			UE_LOG(LogTemp, Warning, TEXT("BAJA %d media %.0f rodilla %.1f tobillo %.1f cadera %.1f cabeza %.1f"), F, C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),
				M->GetSocketLocation(TEXT("calf_l")).Z - Feet.Z, M->GetSocketLocation(TEXT("foot_l")).Z - Feet.Z,
				M->GetSocketLocation(TEXT("pelvis")).Z - Feet.Z, M->GetSocketLocation(TEXT("head")).Z - Feet.Z);
		}
		if (F >= 60) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("VShots/f%04d.png"), F), false, false);
		if (F > 1130) FPlatformMisc::RequestExit(false);
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("VesnaTrepar")))
	{
		// Cuatro bordes: a la cintura, alto, el maximo con la espada en la mano y uno muy bajo.
		// Con -VesnaCerca la camara sigue las manos de cerca
		const bool bClose = FParse::Param(FCommandLine::Get(), TEXT("VesnaCerca"));
		UVesnaClimbComponent* Climb = C->FindComponentByClass<UVesnaClimbComponent>();
		static AStaticMeshActor* Block = nullptr; static float H = 0.f; static float Side = 1.f; static int32 Part = -1;
		const int32 Starts[] = { 60, 400, 760, 1160 }; const float Heights[] = { 90.f, 175.f, 205.f, 50.f };
		const FVector Ahead = Face.Vector(), Right = FRotationMatrix(Face).GetUnitAxis(EAxis::Y);
		const FVector Floor = Start - FVector(0, 0, C->GetSimpleCollisionHalfHeight());
		static FVector Ground;
		if (F == 56) Ground = Start - FVector(0, 0, C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		if (F == 55) PC->SetControlRotation(Face);
		for (int32 I = 0; I < 4; ++I)
		{
			if (F == Starts[I])
			{
				Part = I; H = Heights[I]; Side = I == 1 ? -1.f : 1.f;
				C->SetActorLocationAndRotation(Start, Face);
				if (Block) Block->Destroy();
				Block = C->GetWorld()->SpawnActor<AStaticMeshActor>(Ground + Ahead * (115.f + 110.f) + FVector(0, 0, H * 0.5f), Face);
				Block->SetMobility(EComponentMobility::Movable);
				Block->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
				Block->SetActorScale3D(FVector(2.2f, 1.8f, H / 100.f));
				Block->Tags.Add(UVesnaClimbComponent::LedgeTag);
				if (I == 2) Stance->DrawWeapon(EVesnaWeapon::Sword);
			}
			if (F == Starts[I] + (I == 2 ? 45 : 10))
			{
				const bool bOk = Climb->TryClimb();
				UE_LOG(LogTemp, Warning, TEXT("TREPA %d intento %.0f %d"), F, H, bOk ? 1 : 0);
			}
		}
		if (Part < 0) return;
		if (F == 56 || F == 61)
		{
			static bool bLit = false;
			if (!bLit)
			{
				bLit = true;
				UPointLightComponent* Fill = NewObject<UPointLightComponent>(Cam);
				Fill->SetupAttachment(Cam->GetRootComponent());
				Fill->RegisterComponent();
				Fill->SetIntensityUnits(ELightUnits::Candelas);
				Fill->SetIntensity(bClose ? 8.f : 45.f);
				Fill->SetAttenuationRadius(1500.f);
				Fill->SetCastShadows(false);
			}
		}
		const FVector Wall = Ground + Ahead * 115.f;
		const USkeletalMeshComponent* M = C->GetMesh();
		const FVector From = (-Ahead * 0.35f + Right * 0.94f * Side).GetSafeNormal();
		FVector Look = Wall + FVector(0, 0, H * 0.5f + 82.f) + Ahead * 15.f;
		FVector Eye = Look + From * (690.f + H * 0.7f) + FVector(0, 0, 130.f);
		if (bClose)
		{
			const FVector HandR = M->GetSocketLocation(TEXT("hand_r")), HandL = M->GetSocketLocation(TEXT("hand_l"));
			Look = (HandR + HandL) * 0.5f;
			Eye = Look + (-Ahead * 0.6f + Right * 0.6f * Side + FVector(0, 0, 0.55f)).GetSafeNormal() * (140.f + FVector::Dist(HandR, HandL) * 1.2f);
		}
		Cam->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
		PC->SetViewTarget(Cam);
		if (Climb->IsClimbing() && F % 5 == 0)
		{
			const FVesnaTargets& T = Climb->GetFrame().Targets;
			const FQuat QR = UVesnaAnimInstance::HandFrame(M->GetSkeletalMeshAsset(), true);
			const FQuat QL = UVesnaAnimInstance::HandFrame(M->GetSkeletalMeshAsset(), false);
			const FTransform HR = M->GetSocketTransform(TEXT("hand_r"), RTS_Component), HL = M->GetSocketTransform(TEXT("hand_l"), RTS_Component);
			const FVector FistR = HR.TransformPosition(QR.RotateVector(Stance->GripOffset));
			const FVector FistL = HL.GetLocation() - (HL.GetRotation() * QL).RotateVector(Stance->GripOffset);
			UE_LOG(LogTemp, Warning, TEXT("TREPA %d der %.1f/%.2f izq %.1f/%.2f pie %.1f raiz %s"), F, FVector::Dist(FistR, T.ClimbRight.Grip), T.ClimbRight.Weight,
				FVector::Dist(FistL, T.ClimbLeft.Grip), T.ClimbLeft.Weight, FVector::Dist(M->GetSocketTransform(TEXT("foot_l"), RTS_Component).GetLocation(), T.Ankle),
				*Climb->GetFrame().Root.ToCompactString());
		}
		if (F % 30 == 0) UE_LOG(LogTemp, Warning, TEXT("TREPA %d ocupada %d pies %.1f avance %.1f"), F, Climb->IsBusy() ? 1 : 0,
			C->GetActorLocation().Z - C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Ground.Z, FVector::DotProduct(C->GetActorLocation() - Wall, Ahead));
		if (F >= 60) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("VShots/f%04d.png"), F), false, false);
		if (F > 1460) FPlatformMisc::RequestExit(false);
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("VesnaGolpe")))
	{
		// En Lvl_Pruebas: tajo, estocada, tajo y estocada contra el blanco hasta romperlo; luego el muro y agachada.
		// Con -VesnaCerca la camara sigue el choque de cerca
		const bool bClose = FParse::Param(FCommandLine::Get(), TEXT("VesnaCerca"));
		AConfinesSalvajesCharacter* V = Cast<AConfinesSalvajesCharacter>(C);
		static ACSTrainingDummy* D = nullptr; static float Yaw = 0.f; static float Health = 100.f;
		const auto Place = [&](const FVector& Target, float Heading, float Distance)
		{
			Yaw = Heading; const FRotator R(0.f, Heading, 0.f);
			C->SetActorLocationAndRotation(FVector(Target.X, Target.Y, C->GetActorLocation().Z) - R.Vector() * Distance, R);
			C->GetCharacterMovement()->StopMovementImmediately();
			PC->SetControlRotation(R);
		};
		if (F == 55)
		{
			TArray<AActor*> All; UGameplayStatics::GetAllActorsOfClass(C, ACSTrainingDummy::StaticClass(), All);
			for (AActor* A : All) if (!D || A->GetActorLocation().Size2D() < D->GetActorLocation().Size2D()) D = Cast<ACSTrainingDummy>(A);
		}
		if (!D) return;
		const FVector At = D->GetActorLocation(); const FVector Wall(150.f, 900.f, 0.f);
		if (F == 60) { Place(At, 0.f, 170.f); Stance->DrawWeapon(EVesnaWeapon::Sword); }
		if (F >= 100 && F < 140) V->DoMove(0.f, 1.f);
		const auto Slash = [&](int32 T) { if (F == T) Stance->PressAttack(); if (F == T + 3) Stance->ReleaseAttack(); };
		const auto Thrust = [&](int32 T) { if (F == T) Stance->PressAttack(); if (F == T + 25) Stance->ReleaseAttack(); };
		Slash(165);
		if (F == 220) Place(At, 0.f, 115.f); Thrust(235);
		if (F == 295) Place(At, 0.f, 105.f); Slash(310);
		Thrust(370);
		if (F == 500) Place(Wall, 90.f, 95.f); Slash(515);
		if (F == 575) Place(Wall, 90.f, 110.f); Thrust(590);
		if (F == 650) { Place(At, 0.f, 115.f); Stance->PressCrouch(); } if (F == 653) Stance->ReleaseCrouch();
		Thrust(690); Slash(750);
		const FRotator R(0.f, Yaw, 0.f); const FVector Ahead = R.Vector(), Right = FRotationMatrix(R).GetUnitAxis(EAxis::Y);
		if (F == 56)
		{
			UPointLightComponent* Fill = NewObject<UPointLightComponent>(Cam);
			Fill->SetupAttachment(Cam->GetRootComponent());
			Fill->RegisterComponent();
			Fill->SetIntensityUnits(ELightUnits::Candelas);
			Fill->SetIntensity(bClose ? 10.f : 30.f);
			Fill->SetAttenuationRadius(1500.f);
			Fill->SetCastShadows(false);
		}
		FVector Look = C->GetActorLocation() + Ahead * 65.f + FVector(0, 0, 10);
		FVector Eye = Look + (Right * 0.9f + Ahead * 0.1f).GetSafeNormal() * 620.f + FVector(0, 0, 80);
		if (bClose)
		{
			Look = C->GetActorLocation() + Ahead * 75.f + FVector(0, 0, F >= 650 ? 0.f : 28.f);
			Eye = Look + (Right * 0.75f + Ahead * 0.15f + FVector(0, 0, 0.5f)).GetSafeNormal() * 330.f;
		}
		if (bClose) { Look = C->GetActorLocation() + Ahead * 55.f + FVector(0, 0, F >= 650 ? 5.f : 38.f); Eye = Look + (Eye - (C->GetActorLocation() + Ahead * 75.f + FVector(0, 0, F >= 650 ? 0.f : 28.f))).GetSafeNormal() * 430.f; }
		// -VesnaIzquierda: de perfil por el lado de la muleta
		if (FParse::Param(FCommandLine::Get(), TEXT("VesnaIzquierda")))
		{
			Look = C->GetActorLocation() + Ahead * 45.f + FVector(0, 0, F >= 650 ? -20.f : 0.f);
			Eye = Look + (-Right * 0.9f + Ahead * 0.35f + FVector(0, 0, 0.3f)).GetSafeNormal() * 520.f;
		}
		// -VesnaFrente: desde detras del blanco, algo a la derecha, mirandola a ella
		if (FParse::Param(FCommandLine::Get(), TEXT("VesnaFrente")))
		{
			Look = C->GetActorLocation() + Ahead * 45.f + FVector(0, 0, F >= 650 ? 5.f : 38.f);
			Eye = Look + (Ahead * 0.9f + Right * 0.42f + FVector(0, 0, 0.3f)).GetSafeNormal() * 430.f;
		}
		Cam->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
		PC->SetViewTarget(Cam);
		if (D->GetHealth()->GetHealth() != Health)
		{
			Health = D->GetHealth()->GetHealth();
			UE_LOG(LogTemp, Warning, TEXT("GOLPE %d vida %.0f"), F, Health);
		}
		const FVesnaAttackState& S = Stance->GetCombat().GetState();
		if (F == 150) UE_LOG(LogTemp, Warning, TEXT("ARRIMADA %.1f"), FVector::Dist2D(C->GetActorLocation(), At));
		if (F >= 60) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("VShots/f%04d.png"), F), false, false);
		if (F > 810) FPlatformMisc::RequestExit(false);
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("VesnaCaida")))
	{
		// En Lvl_Pruebas: cae quieta (con el poste), andando, corriendo, con espada, apuntando, agachada,
		// de rodillas con muleta y con ballesta, saltando y pegada a un muro. -VesnaCerca / -VesnaCenital / -VesnaLado
		const bool bClose = FParse::Param(FCommandLine::Get(), TEXT("VesnaCerca"));
		AConfinesSalvajesCharacter* V = Cast<AConfinesSalvajesCharacter>(C);
		static ACSStrikingPost* Post = nullptr; static float Yaw = 0.f; static FVector Spot; static float Floor = 0.f;
		if (F == 55) { TArray<AActor*> All; UGameplayStatics::GetAllActorsOfClass(C, ACSStrikingPost::StaticClass(), All); if (All.Num()) Post = Cast<ACSStrikingPost>(All[0]); }
		if (!Post) return;
		UCSHealthComponent* HP = C->FindComponentByClass<UCSHealthComponent>();
		UVesnaFallComponent* Fall = C->FindComponentByClass<UVesnaFallComponent>();
		const FVector ByPost = Post->GetActorLocation() + FVector(0.f, 95.f, 0.f);
		const FVector Open = Post->GetActorLocation() + FVector(-500.f, 600.f, 0.f);
		const FVector Wall(150.f, 900.f, 0.f);
		const auto Put = [&](const FVector& Where, float Heading)
		{
			Yaw = Heading; Spot = Where; const FRotator R(0.f, Heading, 0.f);
			C->SetActorLocationAndRotation(FVector(Where.X, Where.Y, C->GetActorLocation().Z), R);
			C->GetCharacterMovement()->StopMovementImmediately();
			PC->SetControlRotation(R);
			Fall->SetCheckpoint(FVector(Where.X, Where.Y, C->GetActorLocation().Z), Heading);
			HP->Restore();
		};
		const auto Die = [&](const FVector& Way) { Spot = C->GetActorLocation(); UGameplayStatics::ApplyPointDamage(C, 500.f, Way, FHitResult(), nullptr, nullptr, nullptr); };
		const auto Tap = [&](int32 T) { if (F == T) Stance->PressAttack(); if (F == T + 3) Stance->ReleaseAttack(); };
		const auto Crouch = [&](int32 T) { if (F == T) Stance->PressCrouch(); if (F == T + 3) Stance->ReleaseCrouch(); };
		const auto Kneel = [&](int32 T) { if (F == T) Stance->PressCrouch(); if (F == T + 25) Stance->ReleaseCrouch(); };
		// 1: quieta, la remata el poste
		if (F == 60) { Put(ByPost, 0.f); UGameplayStatics::ApplyPointDamage(C, 90.f, FVector::ForwardVector, FHitResult(), nullptr, nullptr, nullptr); }
		if (F == 100) Post->Provoke();
		// 2: andando, por la espalda
		if (F == 280) Put(Open, 0.f);
		if (F >= 290 && F < 330) V->DoMove(0.f, 1.f);
		if (F == 327) Die(C->GetActorForwardVector());
		// 3: corriendo, de frente
		if (F == 470) { Put(Open - FVector(200.f, 0.f, 0.f), 0.f); Stance->SetWantsToRun(true); }
		if (F >= 472 && F < 515) V->DoMove(0.f, 1.f);
		if (F == 512) { Die(-C->GetActorForwardVector()); Stance->SetWantsToRun(false); }
		// 4: espada en guardia
		if (F == 660) { Put(Open, 0.f); Stance->DrawWeapon(EVesnaWeapon::Sword); }
		if (F == 710) Die(-C->GetActorForwardVector());
		// 5: ballesta apuntando
		if (F == 850) { Put(Open, 0.f); Stance->DrawWeapon(EVesnaWeapon::Crossbow); }
		if (F == 895) Stance->SetWantsToAim(true);
		if (F == 920) Die(-C->GetActorRightVector());
		// 6: agachada
		if (F == 1060) { Put(Open, 0.f); Stance->SetWantsToAim(false); }
		Crouch(1075);
		if (F == 1110) Die(-C->GetActorForwardVector());
		// 7: de rodillas con la muleta tumbada
		if (F == 1250) Put(Open, 0.f);
		Crouch(1265); Kneel(1300);
		if (F == 1360) Die(C->GetActorRightVector());
		// 8: de rodillas con la ballesta
		if (F == 1500) { Put(Open, 0.f); Stance->DrawWeapon(EVesnaWeapon::Crossbow); }
		Crouch(1550); Kneel(1585);
		if (F == 1645) Die(-C->GetActorForwardVector());
		// 9: saltando
		if (F == 1790) Put(Open, 0.f);
		if (F == 1805) V->DoJumpStart(); if (F == 1808) V->DoJumpEnd();
		if (F == 1813) Die(-C->GetActorForwardVector());
		// 10: con el muro a su izquierda, en guardia
		if (F == 2000) { Put(Wall + FVector(0.f, -75.f, 0.f), 180.f); Stance->DrawWeapon(EVesnaWeapon::Sword); }
		if (F == 2050) Die(-C->GetActorForwardVector());
		if (F == 56)
		{
			UPointLightComponent* Fill = NewObject<UPointLightComponent>(Cam);
			Fill->SetupAttachment(Cam->GetRootComponent());
			Fill->RegisterComponent();
			Fill->SetIntensityUnits(ELightUnits::Candelas);
			Fill->SetIntensity(bClose ? 10.f : 30.f);
			Fill->SetAttenuationRadius(1500.f);
			Fill->SetCastShadows(false);
		}
		C->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		if (F == 61) Floor = C->GetActorLocation().Z - C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FRotator R(0.f, Yaw, 0.f); const FVector Ahead = R.Vector(), Left = -FRotationMatrix(R).GetUnitAxis(EAxis::Y);
		FVector Centre = Spot;
		// Andando y corriendo la cámara la sigue
		if ((F >= 290 && F < 327) || (F >= 472 && F < 512)) Centre = C->GetActorLocation();
		if ((F >= 327 && F < 440) || (F >= 512 && F < 625)) Centre += Ahead * 15.f;
		const bool bWall = F >= 2000;
		const FVector Look = FVector(Centre.X, Centre.Y, bClose ? 30.f : 50.f) + Left * (bWall ? -10.f : bClose ? 68.f : 45.f) + Ahead * (bWall ? 45.f : 0.f);
		FVector Dir = Ahead * 0.85f + Left * 0.3f + FVector(0.f, 0.f, 0.5f);
		if (FParse::Param(FCommandLine::Get(), TEXT("VesnaLado"))) Dir = Left * 0.95f + Ahead * 0.25f + FVector(0.f, 0.f, 0.45f);
		// -VesnaBajo: casi a ras de suelo, para ver si algo se hunde
		if (FParse::Param(FCommandLine::Get(), TEXT("VesnaBajo"))) Dir = Ahead * 0.95f + Left * 0.2f + FVector(0.f, 0.f, 0.2f);
		if (bWall) Dir = Ahead * 0.75f + Left * -0.05f + FVector(0.f, 0.f, 0.85f);
		// Con el poste, desde su derecha y más alto, para que no la tape
		if (F < 280) Dir = Ahead * 0.8f - Left * 0.45f + FVector(0.f, 0.f, 0.95f);
		const FVector Eye = FParse::Param(FCommandLine::Get(), TEXT("VesnaCenital")) ? Look + FVector(0.05f, 0.f, 1.f).GetSafeNormal() * 560.f
			: Look + Dir.GetSafeNormal() * (bClose ? 430.f : 600.f);
		FVector Eye2 = Eye, Look2 = Look;
		// -VesnaVuelta: en los casos 2 y 4, la cámara rodea el torso mientras cae y cuando ya está tendida
		if (FParse::Param(FCommandLine::Get(), TEXT("VesnaVuelta")) && Fall->IsDown())
		{
			Look2 = C->GetMesh()->GetSocketLocation(TEXT("spine_03"));
			const float Turned = FMath::DegreesToRadians((F % 8) * 45.f);
			const FVector Way = Ahead * FMath::Cos(Turned) + Left * FMath::Sin(Turned) + FVector(0.f, 0.f, (F % 16) < 8 ? 0.55f : 1.6f);
			Eye2 = Look2 + Way.GetSafeNormal() * 210.f;
		}
		Cam->SetActorLocationAndRotation(Eye2, (Look2 - Eye2).Rotation());
		PC->SetViewTarget(Cam);
		if (Fall->IsDown())
		{
			const USkeletalMeshComponent* M = C->GetMesh();
			float Low = 1000.f; FName LowBone;
			for (int32 I = 1; I < M->GetNumBones(); ++I)
			{
				const FName Bone = M->GetBoneName(I);
				if (Bone.ToString().Contains(TEXT("ik_")) || Bone.ToString().Contains(TEXT("_r")) && (Bone.ToString().StartsWith(TEXT("calf")) || Bone.ToString().StartsWith(TEXT("foot")) || Bone.ToString().StartsWith(TEXT("ball")))) continue;
				const float Z = M->GetBoneLocation(Bone).Z - Floor;
				if (Z < Low) { Low = Z; LowBone = Bone; }
			}
			FVector Tip, Top, W; const bool bC = Fall->GetCrutchRest(Tip, Top); const bool bW = Fall->GetWeaponRest(W);
			if (bC)
			{
				// Lo que sobra entre la muleta y el cuerpo (cm), con cada parte como una cápsula
				float Room = 1000.f; FString Part;
				const struct { const TCHAR* A; const TCHAR* B; float R; } Bits[] = { { TEXT("pelvis"), TEXT("spine_03"), 13.f }, { TEXT("spine_03"), TEXT("neck_01"), 12.f },
					{ TEXT("thigh_l"), TEXT("calf_l"), 8.f }, { TEXT("calf_l"), TEXT("foot_l"), 6.f }, { TEXT("foot_l"), TEXT("ball_leaf_l"), 5.f }, { TEXT("thigh_r"), TEXT("calf_r"), 8.f },
					{ TEXT("upperarm_l"), TEXT("lowerarm_l"), 5.f }, { TEXT("lowerarm_l"), TEXT("hand_l"), 4.f }, { TEXT("hand_l"), TEXT("middle_04_leaf_l"), 3.f },
					{ TEXT("upperarm_r"), TEXT("lowerarm_r"), 5.f }, { TEXT("lowerarm_r"), TEXT("hand_r"), 4.f }, { TEXT("hand_r"), TEXT("middle_04_leaf_r"), 3.f } };
				for (const auto& Bit : Bits)
				{
					FVector On, Off;
					FMath::SegmentDistToSegment(Tip, Top, M->GetBoneLocation(Bit.A), M->GetBoneLocation(Bit.B), On, Off);
					const float Left2 = FVector::Dist(On, Off) - Bit.R - 2.f;
					if (Left2 < Room) { Room = Left2; Part = Bit.A; }
				}
				if (F % 5 == 0) UE_LOG(LogTemp, Warning, TEXT("HUECO %d %.1f %s"), F, Room, *Part);
			}
			// Cuánto sobra entre cada brazo y el cuerpo (cm; negativo = se mete), y cuánto se dobla cada muñeca
			for (const TCHAR* S : { TEXT("r"), TEXT("l") })
			{
				const auto B = [M](const FString& N) { return M->GetBoneLocation(FName(*N)); };
				const FString Sd(S);
				const FVector Sh = B(TEXT("upperarm_") + Sd), El = B(TEXT("lowerarm_") + Sd), Wr = B(TEXT("hand_") + Sd), Fi = B(TEXT("middle_04_leaf_") + Sd);
				const struct { FVector A, E; float R; const TCHAR* N; } Arm[] = { { FMath::Lerp(Sh, El, 0.55f), El, 4.5f, TEXT("brazo") }, { El, Wr, 3.5f, TEXT("antebrazo") }, { Wr, Fi, 2.f, TEXT("mano") } };
				const struct { FVector A, E; float R; const TCHAR* N; } Body[] = { { B(TEXT("pelvis")), B(TEXT("spine_02")), 11.f, TEXT("cadera") }, { B(TEXT("spine_02")), B(TEXT("neck_01")), 10.f, TEXT("pecho") },
					{ B(TEXT("head")), B(TEXT("head")) + (B(TEXT("head")) - B(TEXT("neck_01"))) * 0.9f, 9.f, TEXT("cabeza") }, { B(TEXT("thigh_l")), B(TEXT("calf_l")), 7.f, TEXT("muslo") }, { B(TEXT("thigh_r")), B(TEXT("calf_r")), 7.f, TEXT("munon") },
					{ B(Sd == TEXT("r") ? TEXT("lowerarm_l") : TEXT("lowerarm_r")), B(Sd == TEXT("r") ? TEXT("hand_l") : TEXT("hand_r")), 3.5f, TEXT("otro") } };
				float Room = 1000.f; FString What;
				for (const auto& P : Arm) for (const auto& Q : Body)
				{
					FVector On, Off;
					FMath::SegmentDistToSegment(P.A, P.E, Q.A, Q.E, On, Off);
					const float L2 = FVector::Dist(On, Off) - P.R - Q.R;
					if (L2 < Room) { Room = L2; What = FString(P.N) + TEXT("-") + Q.N; }
				}
				// Y que no se metan en el escenario (el suelo no cuenta: se mide aparte)
				for (const FVector& At : { El, FMath::Lerp(El, Wr, 0.5f), Wr, Fi })
				{
					TArray<FOverlapResult> Found; FCollisionQueryParams Q2(NAME_None, false, C);
					C->GetWorld()->OverlapMultiByChannel(Found, At, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(2.f), Q2);
					for (const FOverlapResult& O : Found)
						if (O.Component.IsValid() && O.Component->Bounds.Origin.Z + O.Component->Bounds.BoxExtent.Z > Floor + 6.f)
							UE_LOG(LogTemp, Warning, TEXT("CHOCA %d %s %s %s"), F, S, *GetNameSafe(O.GetActor()), *At.ToCompactString());
				}
				const float Bent = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct((Wr - El).GetSafeNormal(), (Fi - Wr).GetSafeNormal())));
				const auto Cs = [M](const FString& N) { return M->GetBoneLocation(FName(*N), EBoneSpaces::ComponentSpace).ToCompactString(); };
				if (F % 6 == 0) UE_LOG(LogTemp, Warning, TEXT("SITIO %d %s spine2 %s cuello %s hombro %s codo %s mano %s"), F, S, *Cs(TEXT("spine_02")), *Cs(TEXT("neck_01")), *Cs(TEXT("upperarm_") + Sd), *Cs(TEXT("lowerarm_") + Sd), *Cs(TEXT("hand_") + Sd));
				if (F % 3 == 0) UE_LOG(LogTemp, Warning, TEXT("BRAZO %d %s t %.2f sobra %.1f %s muneca %.0f hombro %.1f codo %.1f mano %.1f punta %.1f"), F, S, Fall->GetTime(), Room, *What, Bent, Sh.Z - Floor, El.Z - Floor, Wr.Z - Floor, Fi.Z - Floor);
			}
			UE_LOG(LogTemp, Warning, TEXT("CAIDA %d t %.2f giro %.0f bajo %.1f %s pelvis %.1f cabeza %.1f pie %s muleta %d %s %s arma %d %s"), F, Fall->GetTime(), Fall->GetTurn(), Low, *LowBone.ToString(),
				M->GetSocketLocation(TEXT("pelvis")).Z - Floor, M->GetSocketLocation(TEXT("head")).Z - Floor, *M->GetSocketLocation(TEXT("foot_l")).ToCompactString(),
				bC, *(Tip - FVector(0.f, 0.f, Floor)).ToCompactString(), *(Top - FVector(0.f, 0.f, Floor)).ToCompactString(), bW, *(W - FVector(0.f, 0.f, Floor)).ToCompactString());
		}
		if (F >= 75) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("VShots/f%04d.png"), F), true, false);
		if (F > (FParse::Param(FCommandLine::Get(), TEXT("VesnaCorta")) ? 440 : 2195)) FPlatformMisc::RequestExit(false);
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("VesnaDano")))
	{
		// En Lvl_Pruebas, ante el poste que golpea: por los cuatro lados, andando, corriendo, con las armas,
		// agachada, de rodillas, apuntando y cortando la recarga. -VesnaCerca acerca la camara
		const bool bClose = FParse::Param(FCommandLine::Get(), TEXT("VesnaCerca"));
		AConfinesSalvajesCharacter* V = Cast<AConfinesSalvajesCharacter>(C);
		static ACSStrikingPost* Post = nullptr; static float Yaw = 0.f; static float Health = 100.f;
		if (F == 55) { TArray<AActor*> All; UGameplayStatics::GetAllActorsOfClass(C, ACSStrikingPost::StaticClass(), All); if (All.Num()) Post = Cast<ACSStrikingPost>(All[0]); }
		if (!Post) return;
		UCSHealthComponent* HP = C->FindComponentByClass<UCSHealthComponent>();
		const FVector Spot = Post->GetActorLocation() + FVector(0.f, 95.f, 0.f);
		const FVector Away = Post->GetActorLocation() + FVector(-500.f, 600.f, 0.f);
		const auto Put = [&](const FVector& Where, float Heading)
		{
			Yaw = Heading; const FRotator R(0.f, Heading, 0.f);
			C->SetActorLocationAndRotation(FVector(Where.X, Where.Y, C->GetActorLocation().Z), R);
			C->GetCharacterMovement()->StopMovementImmediately();
			PC->SetControlRotation(R);
			HP->Restore();
		};
		const auto Tap = [&](int32 T) { if (F == T) Stance->PressAttack(); if (F == T + 3) Stance->ReleaseAttack(); };
		// El golpe llega unos 34 fotogramas despues de provocar al poste
		const auto Blow = [&](int32 T, float Heading) { if (F == T) { Put(Spot, Heading); Post->Provoke(); } if (F == T + 70) Put(Away, Heading); };
		// Quieta con la muleta: de frente, por la espalda, por su izquierda y por su derecha
		if (F == 60) Put(Away, 0.f);
		Blow(80, 0.f); Blow(180, 180.f); Blow(280, 90.f); Blow(380, -90.f);
		// Andando y corriendo contra el brazo
		if (F == 480) { Put(Spot - FVector(125.f, 0.f, 0.f), 0.f); Post->Provoke(); }
		if (F >= 481 && F < 560) V->DoMove(0.f, 1.f);
		if (F == 580) { Put(Spot - FVector(330.f, 0.f, 0.f), 0.f); Stance->SetWantsToRun(true); }
		if (F == 583) Post->Provoke();
		if (F >= 581 && F < 650) V->DoMove(0.f, 1.f);
		if (F == 660) { Stance->SetWantsToRun(false); Put(Away, 0.f); }
		// Con la espada: en guardia, y a mitad de un tajo
		if (F == 670) Stance->DrawWeapon(EVesnaWeapon::Sword);
		Blow(720, 0.f); Blow(820, 180.f); Tap(846);
		// Agachada y de rodillas, con la muleta
		if (F == 920) Stance->SetStance(EVesnaStance::Movement);
		if (F == 960) Stance->PressCrouch(); if (F == 963) Stance->ReleaseCrouch();
		Blow(990, 90.f);
		if (F == 1070) Stance->PressCrouch(); if (F == 1095) Stance->ReleaseCrouch();
		Blow(1120, 0.f);
		if (F == 1200) Stance->PressCrouch(); if (F == 1203) Stance->ReleaseCrouch();
		if (F == 1235) Stance->PressCrouch(); if (F == 1238) Stance->ReleaseCrouch();
		// Con la ballesta: apuntando, cortando la recarga al tensar y con el virote en los dedos, y de rodillas
		if (F == 1250) Stance->DrawWeapon(EVesnaWeapon::Crossbow);
		if (F == 1295) Stance->SetWantsToAim(true);
		Blow(1305, 0.f);
		// En los dos cortes de recarga se queda ante el poste hasta que la ha repetido
		const auto Stay = [&](int32 T) { if (F == T) { Put(Spot, 0.f); Post->Provoke(); } if (F == T + 114) Put(Away, 0.f); };
		Stay(1410); Tap(1418);
		Stay(1600); Tap(1594);
		if (F == 1730) Stance->SetWantsToAim(false);
		if (F == 1745) Stance->PressCrouch(); if (F == 1748) Stance->ReleaseCrouch();
		if (F == 1770) Stance->PressCrouch(); if (F == 1795) Stance->ReleaseCrouch();
		Blow(1820, 180.f);
		const FRotator R(0.f, Yaw, 0.f);
		if (F == 56)
		{
			UPointLightComponent* Fill = NewObject<UPointLightComponent>(Cam);
			Fill->SetupAttachment(Cam->GetRootComponent());
			Fill->RegisterComponent();
			Fill->SetIntensityUnits(ELightUnits::Candelas);
			Fill->SetIntensity(bClose ? 10.f : 30.f);
			Fill->SetAttenuationRadius(1500.f);
			Fill->SetCastShadows(false);
		}
		const bool bLow = (F >= 960 && F < 1235) || F >= 1745;
		const FVector Look = Spot + FVector(0.f, -15.f, bLow ? 65.f : 88.f);
		// -VesnaCenital: desde arriba, para ver donde toca el brazo
		// -VesnaDelante: de frente a ella, para ver las manos y la muleta
		const FVector Side3 = FParse::Param(FCommandLine::Get(), TEXT("VesnaDelante")) ? (R.Vector() * 0.9f + FVector(0.f, 0.45f, 0.28f)) : FVector(0.35f, 0.9f, 0.28f);
		const FVector Eye = FParse::Param(FCommandLine::Get(), TEXT("VesnaCenital")) ? Look + FVector(0.f, 0.05f, 1.f).GetSafeNormal() * 520.f
			: Look + Side3.GetSafeNormal() * (bClose ? 330.f : 610.f);
		Cam->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
		PC->SetViewTarget(Cam);
		if (HP->GetHealth() != Health) { Health = HP->GetHealth(); UE_LOG(LogTemp, Warning, TEXT("DANO %d vida %.0f"), F, Health); }
		if (Stance->IsHurt())
		{
			const USkeletalMeshComponent* M = C->GetMesh();
			const UVesnaAnimInstance* A = Cast<UVesnaAnimInstance>(M->GetAnimInstance());
			const FVector Foot = M->GetSocketLocation(TEXT("foot_l"));
			const FVector Tip = M->GetComponentTransform().TransformPosition(A->GetTargets().CrutchTip);
			const FVector Pit = M->GetSocketTransform(TEXT("upperarm_l"), RTS_Component).GetLocation() + VesnaGait::ArmpitOffset;
			const FVesnaAttackState& S = Stance->GetCombat().GetState();
			UE_LOG(LogTemp, Warning, TEXT("DANO %d t %.2f pie %s contera %s axila %.1f ataque %d tiempo %.2f"), F, Stance->GetHurt().Time,
				*Foot.ToCompactString(), *Tip.ToCompactString(), FVector::Dist(Pit, A->GetTargets().CrutchTip), int32(S.Attack), S.Time);
		}
		if (F >= 70) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("VShots/f%04d.png"), F), true, false);
		if (F > 1900) FPlatformMisc::RequestExit(false);
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("VesnaVirote")))
	{
		// En Lvl_Pruebas: tres virotes hasta romper el blanco, uno a quemarropa, uno al muro, uno por detras
		// y estocada para que caiga sobre el. Con -VesnaCerca, los virotes de cerca
		const bool bClose = FParse::Param(FCommandLine::Get(), TEXT("VesnaCerca"));
		static ACSTrainingDummy* D = nullptr; static float Yaw = 0.f; static float Health = 100.f;
		const auto Place = [&](const FVector& Target, float Heading, float Distance)
		{
			Yaw = Heading; const FRotator R(0.f, Heading, 0.f);
			C->SetActorLocationAndRotation(FVector(Target.X, Target.Y, C->GetActorLocation().Z) - R.Vector() * Distance, R);
			C->GetCharacterMovement()->StopMovementImmediately();
			PC->SetControlRotation(R);
		};
		if (F == 55)
		{
			TArray<AActor*> All; UGameplayStatics::GetAllActorsOfClass(C, ACSTrainingDummy::StaticClass(), All);
			for (AActor* A : All) if (!D || A->GetActorLocation().Size2D() < D->GetActorLocation().Size2D()) D = Cast<ACSTrainingDummy>(A);
		}
		if (!D) return;
		// De cerca ella queda fuera de plano: que se siga animando o la ballesta no esta donde debe
		C->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		const FVector At = D->GetActorLocation(); const FVector Wall(150.f, 900.f, 0.f);
		const auto Shot = [&](int32 T) { if (F == T) Stance->PressAttack(); if (F == T + 3) Stance->ReleaseAttack(); };
		if (F == 60) { Place(At, 0.f, 330.f); Stance->DrawWeapon(EVesnaWeapon::Crossbow); }
		if (F == 100) Stance->SetWantsToAim(true);
		// Cada uno a un punto distinto del saco
		if (F == 105) PC->SetControlRotation(FRotator(-7.f, 0.f, 0.f));
		if (F == 175) PC->SetControlRotation(FRotator(-9.f, 1.8f, 0.f));
		if (F == 250) PC->SetControlRotation(FRotator(-5.f, -1.8f, 0.f));
		Shot(130); Shot(205); Shot(280);
		// A quemarropa, contra el tope
		if (F == 400) { Place(At, 0.f, 90.f); PC->SetControlRotation(FRotator(-10.f, 0.f, 0.f)); }
		Shot(440);
		if (F == 520) Place(Wall, 90.f, 300.f);
		Shot(545);
		// Por detras y estocada por delante: el blanco cae sobre ese virote
		if (F == 525) PC->SetControlRotation(FRotator(-6.f, 90.f, 0.f));
		if (F == 610) { Place(At, 180.f, 300.f); PC->SetControlRotation(FRotator(-8.f, 180.f, 0.f)); }
		Shot(635);
		if (F == 700) { Stance->SetWantsToAim(false); Stance->DrawWeapon(EVesnaWeapon::Sword); Place(At, 0.f, 115.f); }
		if (F == 750) Stance->PressAttack(); if (F == 775) Stance->ReleaseAttack();
		const FRotator R(0.f, Yaw, 0.f); const FVector Ahead = R.Vector(), Right = FRotationMatrix(R).GetUnitAxis(EAxis::Y);
		if (F == 56)
		{
			UPointLightComponent* Fill = NewObject<UPointLightComponent>(Cam);
			Fill->SetupAttachment(Cam->GetRootComponent());
			Fill->RegisterComponent();
			Fill->SetIntensityUnits(ELightUnits::Candelas);
			Fill->SetIntensity(bClose ? 10.f : 30.f);
			Fill->SetAttenuationRadius(1500.f);
			Fill->SetCastShadows(false);
		}
		// De perfil, con Vesna y el blanco (o el muro); algo hacia delante
		float Half = F >= 400 && F < 520 ? 45.f : F >= 700 ? 60.f : 165.f;
		FVector Look = C->GetActorLocation() + Ahead * Half + FVector(0, 0, 15);
		FVector Eye = Look + (Right * 0.9f - Ahead * 0.25f + FVector(0, 0, 0.15f)).GetSafeNormal() * (Half > 100.f ? 800.f : 560.f);
		if (bClose)
		{
			Look = (F >= 520 && F < 610) ? FVector(Wall.X, Wall.Y - 55.f, 120.f) : D->GetHealth()->IsDead() ? At + FVector(95.f, 0.f, 45.f) : At + FVector(0, 0, 115.f);
			// Lo que mira la camara es a donde van los virotes: que cada uno entre en un sitio
			if (!D->GetHealth()->IsDead() && F >= 175 && F < 250) Look += FVector(0.f, 7.f, -17.f);
			if (!D->GetHealth()->IsDead() && F >= 250 && F < 400) Look += FVector(0.f, -5.f, 15.f);
			const FVector Side = (F >= 610 && F < 700) ? -Right : Right;
			const bool bNear = F >= 400 && F < 520;
			Eye = Look + (Side * 0.9f - Ahead * (bNear ? -0.45f : 0.35f) + FVector(0, 0, 0.3f)).GetSafeNormal() * 300.f;
			if (F >= 700) Look = At + FVector(70.f, 0.f, 45.f), Eye = Look + (Right * 0.8f + Ahead * 0.5f + FVector(0, 0, 0.3f)).GetSafeNormal() * 430.f;
		}
		Cam->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
		PC->SetViewTarget(Cam);
		if (D->GetHealth()->GetHealth() != Health)
		{
			Health = D->GetHealth()->GetHealth();
			UE_LOG(LogTemp, Warning, TEXT("VIROTE %d vida %.0f"), F, Health);
		}
		TArray<AActor*> Bolts; UGameplayStatics::GetAllActorsOfClass(C, AVesnaBolt::StaticClass(), Bolts);
		for (AActor* A : Bolts)
		{
			const AVesnaBolt* B = Cast<AVesnaBolt>(A);
			if (F % 15 == 0 || B->GetNock().Z < At.Z + 1.f || B->GetTip().Z < At.Z) UE_LOG(LogTemp, Warning, TEXT("VIROTE %d %s en %s culata %s punta %s"), F, *B->GetName(),
				*GetNameSafe(B->GetRootComponent()->GetAttachParent()), *B->GetNock().ToCompactString(), *B->GetTip().ToCompactString());
		}
		if (F >= 80) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("VShots/f%04d.png"), F), false, false);
		if (F > 875) FPlatformMisc::RequestExit(false);
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("VesnaRecarga")))
	{
		// Pide andar (como el jugador) y saltar a mitad de la recarga; despues de ella, anda
		AConfinesSalvajesCharacter* V = Cast<AConfinesSalvajesCharacter>(C);
		if (F == 55) PC->SetControlRotation(Face);
		if (F == 60) Stance->DrawWeapon(EVesnaWeapon::Crossbow);
		if (F == 100) Stance->SetWantsToAim(true);
		if (F == 125) Stance->PressAttack();
		if (F == 128) Stance->ReleaseAttack();
		if (F >= 135 && F < 230) V->DoMove(0.f, 1.f);
		if (F == 150 || F == 165) V->DoJumpStart();
		if (F == 155 || F == 170) V->DoJumpEnd();
		if (F >= 125 && F < 230 && F % 5 == 0) UE_LOG(LogTemp, Warning, TEXT("RECARGA %d ocupada %d avance %.1f altura %.1f"), F,
			Stance->GetCombat().IsBusy() ? 1 : 0, FVector::Dist2D(C->GetActorLocation(), Start), C->GetActorLocation().Z - Start.Z);
		const FVector Ahead = Face.Vector(), Side = FRotationMatrix(Face).GetUnitAxis(EAxis::Y);
		const FVector Look = Start + Ahead * 60.f + FVector(0, 0, 8);
		const FVector Eye = Look + (Side * 0.9f + Ahead * 0.45f).GetSafeNormal() * 600.f + FVector(0, 0, 55);
		Cam->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
		PC->SetViewTarget(Cam);
		if (F >= 100) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("VShots/f%04d.png"), F), false, false);
		if (F > 229) FPlatformMisc::RequestExit(false);
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("VesnaGesto")))
	{
		// Sacar y guardar: espada, cambio a ballesta, guardar, y otra vez andando
		if (F == 70 || F == 200 || F == 430) Stance->DrawWeapon(EVesnaWeapon::Sword);
		if (F == 135 || F == 340 || F == 510) Stance->SetStance(EVesnaStance::Movement);
		if (F == 260) Stance->DrawWeapon(EVesnaWeapon::Crossbow);
		if (F == 400) C->SetActorLocationAndRotation(Start, Face);
		if (F >= 400 && F < 560)
		{
			C->AddMovementInput(Face.Vector(), 1.f);
			if (F % 20 == 0) C->SetActorLocationAndRotation(Start, Face);
		}
		const FVector Ahead = C->GetActorForwardVector(), Side = C->GetActorRightVector();
		FVector From = Ahead * 0.75f + Side * 0.66f;
		if (F >= 190 && F < 400 && (F < 305 || F >= 335)) From = Side * 0.8f - Ahead * 0.6f;
		// De frente, algo a su izquierda y de cerca, para ver la muleta: quieta sacando y guardando, y avanzando en guardia
		if (F == 575 || F == 700) C->SetActorLocationAndRotation(Start, Face);
		if (F == 590 || F == 700) Stance->DrawWeapon(EVesnaWeapon::Sword);
		if (F == 655) Stance->SetStance(EVesnaStance::Movement);
		if (F >= 700 && F < 790)
		{
			C->AddMovementInput(Face.Vector(), 1.f);
			if (F % 20 == 0) C->SetActorLocationAndRotation(Start, Face);
		}
		if (F == 575)
		{
			// Luz de relleno junto a la cámara: ese lado queda a contraluz
			UPointLightComponent* Fill = NewObject<UPointLightComponent>(Cam);
			Fill->SetupAttachment(Cam->GetRootComponent());
			Fill->RegisterComponent();
			Fill->SetIntensityUnits(ELightUnits::Candelas);
			Fill->SetIntensity(60.f);
			Fill->SetAttenuationRadius(1500.f);
			Fill->SetCastShadows(false);
		}
		if (F >= 575) From = Ahead * 0.95f - Side * 0.31f;
		const FVector Look = C->GetActorLocation() + FVector(0, 0, 8);
		const FVector Eye = Look + From.GetSafeNormal() * (F >= 575 ? 450.f : 600.f) + FVector(0, 0, 55);
		Cam->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
		PC->SetViewTarget(Cam);
		{
			// Medida del brazo derecho respecto al tronco, para revisar la trayectoria
			const USkeletalMeshComponent* M = C->GetMesh();
			const UVesnaAnimInstance* A = Cast<UVesnaAnimInstance>(M->GetAnimInstance());
			const FTransform Spine = M->GetSocketTransform(TEXT("spine_03"), RTS_Component);
			const FTransform Ref = UVesnaAnimInstance::RefTransform(M->GetSkeletalMeshAsset(), TEXT("spine_03"));
			auto P = [&](const TCHAR* B) { return Ref.TransformPosition(Spine.InverseTransformPosition(M->GetSocketTransform(B, RTS_Component).GetLocation())); };
			const FVector S = P(TEXT("upperarm_r")), E = P(TEXT("lowerarm_r")), H = P(TEXT("hand_r"));
			const FQuat Q = UVesnaAnimInstance::HandFrame(M->GetSkeletalMeshAsset(), true);
			const FTransform HandAt = M->GetSocketTransform(TEXT("hand_r"), RTS_Component);
			const FVector Fist = Ref.TransformPosition(Spine.InverseTransformPosition(HandAt.TransformPosition(Q.RotateVector(Stance->GripOffset))));
			const FVector Blade = Ref.TransformVectorNoScale(Spine.InverseTransformVectorNoScale((HandAt.GetRotation() * Q).GetAxisZ()));
			// Largo de la muleta del apoyo a la axila: lo que tiene que alargarse
			if (A) UE_LOG(LogTemp, Warning, TEXT("MULETA %d %.1f"), F, FVector::Dist(
				M->GetSocketTransform(TEXT("upperarm_l"), RTS_Component).GetLocation() + VesnaGait::ArmpitOffset, A->GetTargets().CrutchTip));
			if (A) UE_LOG(LogTemp, Warning, TEXT("BRAZO %d %.3f S %s E %s H %s G %s Z %s"), F, A->GetDraw(),
				*S.ToCompactString(), *E.ToCompactString(), *H.ToCompactString(), *Fist.ToCompactString(), *Blade.ToCompactString());
		}
		if (F >= 60) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("VShots/f%04d.png"), F), false, false);
		if (F > 789) FPlatformMisc::RequestExit(false);
		return;
	}
	if (F == 300 || F == 390 || F == 480 || F == 660 || F == 750 || F == 810) C->SetActorLocationAndRotation(Start, Face);
	if (F == 300) Stance->SetWantsToRun(true);
	if (F == 480) { Stance->SetWantsToRun(false); Stance->SetStance(EVesnaStance::Combat); }
	if (F == 900) Stance->SetStance(EVesnaStance::Movement);
	// Los dos tramos corriendo vuelven al llano cada medio segundo, para ver la carrera sin rampas
	if (F > 300 && F < 480 && F % 15 == 0) C->SetActorLocationAndRotation(Start, Face);
	if ((F >= 300 && F < 480) || (F >= 660 && F < 870)) C->AddMovementInput(Face.Vector(), 1.f);
	const FVector Fw = C->GetActorForwardVector(), Rt = C->GetActorRightVector();
	const FVector Quarter = Fw * 0.8f + Rt * 0.6f, Left = Fw * 0.7f - Rt * 0.7f;
	FVector Dir = Quarter;
	if (F >= 300 && F < 390) Dir = Rt;
	if (F >= 600 && F < 660) Dir = Left;
	if (F >= 660 && F < 750) Dir = -Rt;
	if (F >= 810 && F < 870) Dir = Fw;
	const FVector At = C->GetActorLocation() + FVector(0, 0, -4);
	const FVector Pos = At + Dir.GetSafeNormal() * 580.f + FVector(0, 0, 45);
	Cam->SetActorLocationAndRotation(Pos, (At - Pos).Rotation());
	PC->SetViewTarget(Cam);
	const bool Shot = (F >= 60 && F < 300) || (F >= 330 && F < 390) || (F >= 420 && F < 480) || (F >= 510 && F < 660) || (F >= 690 && F < 750) || (F >= 780 && F < 810) || (F >= 830 && F < 940);
	if (F >= 330 && F < 480)
	{
		// Medida del codo derecho al correr (grados doblado; 0 = brazo recto)
		const USkeletalMeshComponent* M = C->GetMesh();
		auto P = [M](const TCHAR* B) { return M->GetSocketTransform(B, RTS_Component).GetLocation(); };
		const FVector S = P(TEXT("upperarm_r")), E = P(TEXT("lowerarm_r")), H = P(TEXT("hand_r"));
		// FALTA: cuánto se queda el puño sin llegar al mango (cm)
		const UVesnaAnimInstance* A = Cast<UVesnaAnimInstance>(M->GetAnimInstance());
		const FQuat Q = UVesnaAnimInstance::HandFrame(M->GetSkeletalMeshAsset(), true);
		const FVector Fist = M->GetSocketTransform(TEXT("hand_r"), RTS_Component).TransformPosition(Q.RotateVector(Stance->GripOffset));
		if (A) UE_LOG(LogTemp, Warning, TEXT("FALTA %d %.1f"), F, FVector::Dist(Fist, A->GetTargets().CrutchGrip));
		UE_LOG(LogTemp, Warning, TEXT("CODO %d %.1f S %s E %s H %s"), F,
			FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct((E - S).GetSafeNormal(), (H - E).GetSafeNormal()))),
			*S.ToCompactString(), *E.ToCompactString(), *H.ToCompactString());
	}
	if (Shot) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("VShots/f%04d.png"), F), false, false);
	if (F > 944) FPlatformMisc::RequestExit(false);
}
''')
    assert '	PlantCrutch();\n' in s, 'no encuentro donde enganchar la captura'
    # antes de colocar la muleta: si la captura mueve al personaje, la muleta le sigue
    s=s.replace('	PlantCrutch();\n','	VesnaCapture(GetOwner(), this);\n	PlantCrutch();\n',1)
    s=s.replace('	TraceBlade();\n','	TraceBlade();\n	VesnaInside(GetOwner(), this);\n',1)
open(c,'w').write(s)
