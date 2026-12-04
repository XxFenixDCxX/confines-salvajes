// Confines Salvajes

#include "Vesna/VesnaAnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "AnimationRuntime.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Vesna/VesnaStanceComponent.h"

namespace VesnaPose
{
	/** Cinemática sobre la pose de referencia: giros en el espacio del componente e IK de dos huesos */
	struct FRig
	{
		explicit FRig(FCompactPose& InPose) : Pose(InPose), Bones(InPose.GetBoneContainer()) {}

		FCompactPose& Pose;
		const FBoneContainer& Bones;

		FCompactPoseBoneIndex Find(const TCHAR* Name) const
		{
			const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(Name);
			return Mesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
		}

		FTransform Global(FCompactPoseBoneIndex Bone) const
		{
			FTransform Result = Pose[Bone];
			for (FCompactPoseBoneIndex Parent = Pose.GetParentBoneIndex(Bone); Parent.IsValid(); Parent = Pose.GetParentBoneIndex(Parent))
			{
				Result *= Pose[Parent];
			}
			return Result;
		}

		void SetRotation(FCompactPoseBoneIndex Bone, const FQuat& Rotation)
		{
			const FCompactPoseBoneIndex Parent = Pose.GetParentBoneIndex(Bone);
			const FQuat ParentRotation = Parent.IsValid() ? Global(Parent).GetRotation() : FQuat::Identity;
			Pose[Bone].SetRotation((ParentRotation.Inverse() * Rotation).GetNormalized());
		}

		/** Gira el hueso (y lo que cuelga de él) con un giro expresado en el espacio del componente */
		void Rotate(FCompactPoseBoneIndex Bone, const FQuat& Delta)
		{
			if (Bone.IsValid())
			{
				SetRotation(Bone, Delta * Global(Bone).GetRotation());
			}
		}

		void Rotate(const TCHAR* Name, const FQuat& Delta) { Rotate(Find(Name), Delta); }

		void Move(FCompactPoseBoneIndex Bone, const FVector& Delta)
		{
			const FCompactPoseBoneIndex Parent = Pose.GetParentBoneIndex(Bone);
			const FTransform ParentTransform = Parent.IsValid() ? Global(Parent) : FTransform::Identity;
			Pose[Bone].AddToTranslation(ParentTransform.InverseTransformVector(Delta));
		}

		/** Lleva End hasta Target doblando la articulación Mid hacia Pole. RefPole: hacia dónde dobla en la pose de referencia */
		void TwoBone(const TCHAR* RootName, const TCHAR* MidName, const TCHAR* EndName, const FVector& Target, const FVector& RefPole, const FVector& Pole)
		{
			const FCompactPoseBoneIndex Root = Find(RootName);
			const FCompactPoseBoneIndex Mid = Find(MidName);
			const FCompactPoseBoneIndex End = Find(EndName);
			if (!Root.IsValid() || !Mid.IsValid() || !End.IsValid())
			{
				return;
			}

			const FVector RootAt = Global(Root).GetLocation();
			const FVector MidAt = Global(Mid).GetLocation();
			const FVector EndAt = Global(End).GetLocation();
			const double Upper = FVector::Dist(RootAt, MidAt);
			const double Lower = FVector::Dist(MidAt, EndAt);

			const FVector Direction = (Target - RootAt).GetSafeNormal();
			const double Reach = FMath::Clamp(FVector::Dist(RootAt, Target), FMath::Abs(Upper - Lower) + 1.0, (Upper + Lower) * 0.998);
			const double Along = (Upper * Upper - Lower * Lower + Reach * Reach) / (2.0 * Reach);
			const double Out = FMath::Sqrt(FMath::Max(Upper * Upper - Along * Along, 0.0));
			const FVector Side = (Pole - Direction * FVector::DotProduct(Pole, Direction)).GetSafeNormal();
			const FVector NewMid = RootAt + Direction * Along + Side * Out;
			const FVector NewEnd = RootAt + Direction * Reach;

			// Primero se alinean dirección y plano de flexión; después se ajusta cada segmento
			const FVector CurrentDirection = (EndAt - RootAt).GetSafeNormal();
			const FQuat Basis = FRotationMatrix::MakeFromXZ(Direction, Side).ToQuat()
				* FRotationMatrix::MakeFromXZ(CurrentDirection, RefPole).ToQuat().Inverse();
			Rotate(Root, Basis);
			Rotate(Root, FQuat::FindBetweenVectors(Global(Mid).GetLocation() - RootAt, NewMid - RootAt));
			Rotate(Mid, FQuat::FindBetweenVectors(Global(End).GetLocation() - Global(Mid).GetLocation(), NewEnd - Global(Mid).GetLocation()));
		}
	};

	FQuat Pitch(float Degrees) { return FQuat(FVector::XAxisVector, -FMath::DegreesToRadians(Degrees)); }
	FQuat Roll(float Degrees) { return FQuat(FVector::YAxisVector, FMath::DegreesToRadians(Degrees)); }
	FQuat Yaw(float Degrees) { return FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Degrees)); }

	/**
	 *  Orientación de una mano que empuña una barra, en un marco propio independiente del esqueleto.
	 *  Thumb: hacia dónde asoma el pulgar; Fingers: hacia dónde salen los nudillos.
	 *  Los ejes de la mano izquierda son los opuestos a los de la derecha
	 */
	FQuat HandOnBar(const FVector& Thumb, const FVector& Fingers, bool bRight)
	{
		const FVector Bar = Thumb.GetSafeNormal();
		const FVector Knuckles = (Fingers - Bar * FVector::DotProduct(Fingers, Bar)).GetSafeNormal();
		const float Side = bRight ? 1.f : -1.f;
		return FRotationMatrix::MakeFromZX(Bar * Side, -Knuckles * Side).ToQuat();
	}

	/** Cierra los dedos de una mano */
	void Curl(FRig& Rig, const TCHAR* Side, const FQuat& HandRotation, float Alpha)
	{
		const FVector Axis = HandRotation.RotateVector(FVector::ZAxisVector);
		for (const TCHAR* Finger : { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") })
		{
			Rig.Rotate(*FString::Printf(TEXT("%s_01_%s"), Finger, Side), FQuat(Axis, FMath::DegreesToRadians(-45.f * Alpha)));
			Rig.Rotate(*FString::Printf(TEXT("%s_02_%s"), Finger, Side), FQuat(Axis, FMath::DegreesToRadians(-70.f * Alpha)));
			Rig.Rotate(*FString::Printf(TEXT("%s_03_%s"), Finger, Side), FQuat(Axis, FMath::DegreesToRadians(-45.f * Alpha)));
		}
	}

	/** Largo del brazo del maniquí, con el que se calcularon las posiciones de la mano libre (cm) */
	constexpr float ReferenceArm = 53.3f;

	/** HandR/HandL: marco de agarre de cada mano en el espacio de su hueso */
	void Apply(FCompactPose& Pose, const FVesnaTargets& T, const FVector& GripOffset, const FQuat& HandR, const FQuat& HandL,
		const FTransform& SpineRef)
	{
		FRig Rig(Pose);
		const FCompactPoseBoneIndex Spine03 = Rig.Find(TEXT("spine_03"));

		// Orientaciones de referencia que se quieren conservar
		const FCompactPoseBoneIndex Foot = Rig.Find(TEXT("foot_l"));
		const FCompactPoseBoneIndex Head = Rig.Find(TEXT("head"));
		const FCompactPoseBoneIndex Pelvis = Rig.Find(TEXT("pelvis"));
		const FCompactPoseBoneIndex Hand = Rig.Find(TEXT("hand_r"));
		if (!Foot.IsValid() || !Head.IsValid() || !Pelvis.IsValid() || !Hand.IsValid())
		{
			return;
		}
		const FQuat FootRef = Rig.Global(Foot).GetRotation();
		const FQuat HeadRef = Rig.Global(Head).GetRotation();

		Rig.Move(Pelvis, T.PelvisOffset);
		Rig.Rotate(Pelvis, Yaw(T.PelvisYaw) * Roll(T.PelvisRoll) * Pitch(T.PelvisPitch));

		// El giro del tronco se reparte entre las vértebras que tenga el esqueleto
		TArray<FCompactPoseBoneIndex, TInlineAllocator<5>> Vertebrae;
		for (const TCHAR* Name : { TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("spine_04"), TEXT("spine_05") })
		{
			if (const FCompactPoseBoneIndex Bone = Rig.Find(Name); Bone.IsValid())
			{
				Vertebrae.Add(Bone);
			}
		}
		const float Share = 1.f / FMath::Max(Vertebrae.Num(), 1);
		const FQuat Spine = Yaw(T.SpineYaw * Share) * Roll(T.SpineRoll * Share) * Pitch(T.SpinePitch * Share);
		for (const FCompactPoseBoneIndex Bone : Vertebrae)
		{
			Rig.Rotate(Bone, Spine);
		}

		// La cabeza mira al frente aunque el tronco se mueva
		const FQuat HeadAim = Yaw(T.HeadYaw) * Pitch(T.HeadPitch) * HeadRef;
		Rig.Rotate(TEXT("neck_01"), FQuat::Slerp(FQuat::Identity, HeadAim * Rig.Global(Head).GetRotation().Inverse(), 0.4f));
		Rig.SetRotation(Head, FQuat::Slerp(Rig.Global(Head).GetRotation(), HeadAim, 0.85f));

		Rig.Rotate(TEXT("clavicle_r"), Roll(T.HikeRight));
		Rig.Rotate(TEXT("clavicle_l"), Roll(-T.HikeLeft));

		// Pierna izquierda
		Rig.TwoBone(TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), T.Ankle, FVector::YAxisVector, FVector(0.1f, 1.f, 0.f));
		Rig.SetRotation(Foot, Pitch(T.FootPitch) * Yaw(-4.f) * FootRef);
		Rig.Rotate(TEXT("ball_l"), Pitch(-T.ToeBend));

		// Muñón derecho
		Rig.Rotate(TEXT("thigh_r"), Pitch(-T.StumpFlex) * Roll(T.StumpAbduct));

		// Brazo derecho: sobre el mango de la muleta, yendo a la espalda o empuñando el arma
		const bool bSword = T.Weapon == EVesnaWeapon::Sword;
		const FVector Held = FMath::Lerp(T.CrutchGrip, T.Handover, T.Carry);
		const FVector Shaft = (T.CrutchTip - Held).GetSafeNormal();
		const FQuat OnCrutch = HandOnBar(FVector::YAxisVector, Shaft + FVector(0.35f, 0.f, 0.f), true);
		const FQuat OnWeapon = HandOnBar(T.WeaponDir, bSword ? FVector(0.75f, 0.45f, -0.35f) : FVector(0.1f, 1.f, 0.f), true);
		FVector RightGrip = Held;
		FQuat RightRotation = OnCrutch;
		FVector RightPole(-0.28f, -1.f, 0.f);
		if (T.Reach > 0.f && Spine03.IsValid())
		{
			// El arma a la espalda acompaña al tronco
			const FTransform Back = VesnaGait::Sheath(T.Weapon).GetRelativeTransform(SpineRef) * Rig.Global(Spine03);
			const FVector BackPole = bSword ? FVector(-0.8f, 0.5f, 0.45f) : FVector(-1.f, -0.5f, 0.f);
			if (T.Present <= 0.f)
			{
				// Rodea el cuerpo por fuera del hombro
				const FVector Around = bSword ? FVector(-38.f, 12.f, 142.f) : FVector(-36.f, 8.f, 118.f);
				RightGrip = FMath::Lerp(FMath::Lerp(Held, Around, T.Reach), FMath::Lerp(Around, Back.GetLocation(), T.Reach), T.Reach);
				RightRotation = FQuat::Slerp(OnCrutch, Back.GetRotation(), T.Reach);
				RightPole = FMath::Lerp(RightPole, BackPole, T.Reach);
			}
			else
			{
				// Primero desliza el arma fuera (la espada, a lo largo de la vaina) y luego la baja a la guardia
				const float P = T.Present;
				const float Q = 1.f - P;
				const FVector Pull = Back.GetLocation()
					+ (bSword ? -Back.GetRotation().GetAxisZ() * 34.f : FVector(-14.f, 0.f, 0.f));
				const FVector Over = T.WeaponGrip + (bSword ? FVector(-12.f, -4.f, 30.f) : FVector(-14.f, -6.f, 6.f));
				RightGrip = Back.GetLocation() * (Q * Q * Q) + Pull * (3.f * Q * Q * P) + Over * (3.f * Q * P * P) + T.WeaponGrip * (P * P * P);
				const float Turn = FMath::SmoothStep(0.25f, 0.95f, P);
				RightRotation = FQuat::Slerp(Back.GetRotation(), OnWeapon, Turn);
				RightPole = FMath::Lerp(BackPole, FVector(-0.45f, -1.f, -0.6f), Turn);
			}
		}
		Rig.TwoBone(TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), RightGrip - RightRotation.RotateVector(GripOffset),
			-FVector::YAxisVector, RightPole);
		// La mano derecha ya viene cerrada sobre el mango en la malla
		Rig.SetRotation(Hand, RightRotation * HandR.Inverse());

		// Brazo izquierdo: libre, o abrazando la muleta bajo la axila y agarrando el fuste
		const FCompactPoseBoneIndex LeftHand = Rig.Find(TEXT("hand_l"));
		const FCompactPoseBoneIndex LeftArm = Rig.Find(TEXT("upperarm_l"));
		if (!LeftHand.IsValid() || !LeftArm.IsValid())
		{
			return;
		}
		const FVector Armpit = Rig.Global(LeftArm).GetLocation() + VesnaGait::ArmpitOffset;
		const FVector Top = FMath::Lerp(T.Handover, Armpit, T.Transfer);
		const FVector Down = (T.CrutchTip - Top).GetSafeNormal();
		const FQuat OnShaft = HandOnBar(-Down, FVector(-0.35f, 1.f, 0.f), false);
		// La toma justo bajo el mango y, al subirla, deja la mano más abajo en el fuste
		const FVector ShaftGrip = Top + Down * FMath::Lerp(11.f, 40.f, T.Transfer);
		// La mano derecha usa GripOffset; la izquierda, su simétrico.
		// La mano libre se acerca al hombro en proporción al largo del brazo, para conservar el codo
		const FVector Shoulder = Rig.Global(LeftArm).GetLocation();
		const FCompactPoseBoneIndex Elbow = Rig.Find(TEXT("lowerarm_l"));
		const float ArmLength = Elbow.IsValid()
			? FVector::Dist(Shoulder, Rig.Global(Elbow).GetLocation()) + FVector::Dist(Rig.Global(Elbow).GetLocation(), Rig.Global(LeftHand).GetLocation())
			: ReferenceArm;
		const FVector Free = Shoulder + (T.FreeHand - Shoulder) * (ArmLength / ReferenceArm);
		const float C = T.Carry;
		const FVector LeftWrist = FMath::Lerp(Free, ShaftGrip + OnShaft.RotateVector(GripOffset), C);
		Rig.TwoBone(TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), LeftWrist,
			-FVector::YAxisVector, FMath::Lerp(FVector(0.45f, -1.f, 0.f), FVector(0.55f, -1.f, 0.f), C));
		if (C > 0.f)
		{
			const FQuat Natural = Rig.Global(LeftHand).GetRotation();
			Rig.SetRotation(LeftHand, FQuat::Slerp(Natural, OnShaft * HandL.Inverse(), C));
			// La izquierda viene relajada: solo se cierra para agarrar el fuste
			Curl(Rig, TEXT("l"), Rig.Global(LeftHand).GetRotation() * HandL, 0.8f * C);
		}
	}
}

/** Copia los objetivos en el hilo de juego y construye la pose */
struct FVesnaAnimProxy : public FAnimInstanceProxy
{
	using FAnimInstanceProxy::FAnimInstanceProxy;

	FVesnaTargets Targets;
	FVector GripOffset = FVector::ZeroVector;
	FQuat HandR = FQuat::Identity;
	FQuat HandL = FQuat::Identity;
	FTransform SpineRef = FTransform::Identity;

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

		UVesnaAnimInstance* Anim = CastChecked<UVesnaAnimInstance>(InAnimInstance);
		Anim->UpdateTargets(DeltaSeconds);
		Targets = Anim->GetTargets();

		if (const USkeletalMeshComponent* Body = Anim->GetSkelMeshComponent())
		{
			HandR = UVesnaAnimInstance::HandFrame(Body->GetSkeletalMeshAsset(), true);
			HandL = UVesnaAnimInstance::HandFrame(Body->GetSkeletalMeshAsset(), false);
			SpineRef = UVesnaAnimInstance::RefTransform(Body->GetSkeletalMeshAsset(), TEXT("spine_03"));
		}

		const AActor* Owner = Anim->GetOwningActor();
		if (const UVesnaStanceComponent* Stance = Owner ? Owner->FindComponentByClass<UVesnaStanceComponent>() : nullptr)
		{
			GripOffset = Stance->GripOffset;
		}
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		Output.ResetToRefPose();
		VesnaPose::Apply(Output.Pose, Targets, GripOffset, HandR, HandL, SpineRef);
		return true;
	}
};

FQuat UVesnaAnimInstance::HandFrame(const USkeletalMesh* Mesh, bool bRight)
{
	if (!Mesh)
	{
		return FQuat::Identity;
	}

	const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
	const TCHAR* Side = bRight ? TEXT("r") : TEXT("l");
	const int32 Hand = Skeleton.FindBoneIndex(*FString::Printf(TEXT("hand_%s"), Side));
	const int32 Middle = Skeleton.FindBoneIndex(*FString::Printf(TEXT("middle_01_%s"), Side));
	const int32 Index = Skeleton.FindBoneIndex(*FString::Printf(TEXT("index_01_%s"), Side));
	const int32 Pinky = Skeleton.FindBoneIndex(*FString::Printf(TEXT("pinky_01_%s"), Side));
	if (Hand == INDEX_NONE || Middle == INDEX_NONE || Index == INDEX_NONE || Pinky == INDEX_NONE)
	{
		return FQuat::Identity;
	}

	const auto At = [&Skeleton](int32 Bone) { return FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Bone); };
	const FTransform Wrist = At(Hand);
	const FQuat Frame = VesnaPose::HandOnBar(
		At(Index).GetLocation() - At(Pinky).GetLocation(), At(Middle).GetLocation() - Wrist.GetLocation(), bRight);
	return (Wrist.GetRotation().Inverse() * Frame).GetNormalized();
}

FTransform UVesnaAnimInstance::RefTransform(const USkeletalMesh* Mesh, FName Bone)
{
	const int32 Index = Mesh ? Mesh->GetRefSkeleton().FindBoneIndex(Bone) : INDEX_NONE;
	return Index == INDEX_NONE ? FTransform::Identity : FAnimationRuntime::GetComponentSpaceTransformRefPose(Mesh->GetRefSkeleton(), Index);
}

float UVesnaAnimInstance::GroundOffset(const FVector& ComponentPoint) const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwningActor());
	if (!Character || !Character->GetWorld())
	{
		return 0.f;
	}

	const float Floor = Character->GetActorLocation().Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector Point = Character->GetMesh()->GetComponentTransform().TransformPosition(FVector(ComponentPoint.X, ComponentPoint.Y, 0.f));
	Point.Z = Floor;

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VesnaGround), false, Character);
	if (!Character->GetWorld()->LineTraceSingleByChannel(Hit, Point + FVector(0, 0, 40), Point - FVector(0, 0, 40), ECC_Visibility, Params))
	{
		return 0.f;
	}
	return FMath::Clamp(static_cast<float>(Hit.ImpactPoint.Z - Floor), -30.f, 30.f);
}

void UVesnaAnimInstance::UpdateTargets(float DeltaSeconds)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwningActor());
	const UVesnaStanceComponent* Stance = Character ? Character->FindComponentByClass<UVesnaStanceComponent>() : nullptr;
	if (!Stance)
	{
		Targets = VesnaGait::Evaluate(State);
		return;
	}

	const float Speed = Character->GetVelocity().Size2D();
	const bool bFalling = Character->GetCharacterMovement()->IsFalling();
	const bool bCombat = Stance->GetStance() == EVesnaStance::Combat;
	const float WalkSpeed = FMath::Max(bCombat ? Stance->CombatWalkSpeed : Stance->CrutchWalkSpeed, 1.f);

	State.WalkStride = Stance->CrutchStride;
	State.RunStride = Stance->CrutchRunStride;
	State.CombatStride = Stance->CombatStride;
	// Pasos más cortos al arrancar; la fase avanza con la distancia recorrida
	State.StrideScale = FMath::GetMappedRangeValueClamped(FVector2f(0.f, WalkSpeed), FVector2f(0.6f, 1.f), Speed);
	State.Move = FMath::FInterpConstantTo(State.Move, bFalling ? 0.f : FMath::Clamp(Speed / (0.35f * WalkSpeed), 0.f, 1.f), DeltaSeconds, 3.5f);
	const float RunTarget = bCombat ? 0.f : FMath::GetMappedRangeValueClamped(
		FVector2f(Stance->CrutchWalkSpeed * 1.2f, Stance->CrutchRunSpeed * 0.85f), FVector2f(0.f, 1.f), Speed);
	State.Run = FMath::FInterpConstantTo(State.Run, RunTarget, DeltaSeconds, 3.f);
	// Sacar y guardar el arma. Para cambiar de una a otra, vuelve la mano delante, y saca la otra
	const bool bSwitch = State.Weapon != Stance->GetWeapon();
	if (bSwitch && State.Draw <= VesnaGait::DrawSwitch)
	{
		State.Weapon = Stance->GetWeapon();
	}
	const float DrawTarget = !bCombat ? 0.f : (State.Weapon != Stance->GetWeapon() ? VesnaGait::DrawSwitch : 1.f);
	State.Draw = FMath::FInterpConstantTo(State.Draw, DrawTarget, DeltaSeconds, 1.f / VesnaGait::DrawTime);
	State.Air = FMath::FInterpConstantTo(State.Air, bFalling ? 1.f : 0.f, DeltaSeconds, 5.f);
	State.Time += DeltaSeconds;
	if (!bFalling)
	{
		State.Phase = FMath::Frac(State.Phase + DeltaSeconds * Speed / FMath::Max(State.CurrentStride(), 1.f));
	}

	Targets = VesnaGait::Evaluate(State);

	// Terreno irregular: cada apoyo busca su suelo y la cadera baja con el más hundido
	FootGround = FMath::FInterpTo(FootGround, bFalling ? 0.f : GroundOffset(Targets.Ankle), DeltaSeconds, 15.f);
	CrutchGround = FMath::FInterpTo(CrutchGround, bFalling ? 0.f : GroundOffset(Targets.CrutchTip), DeltaSeconds, 15.f);
	Targets.Ankle.Z += FootGround;
	Targets.CrutchTip.Z += CrutchGround;
	Targets.CrutchGrip.Z += CrutchGround;
	Targets.Handover.Z += CrutchGround;
	const float Drop = FMath::Min3(FootGround, CrutchGround, 0.f);
	Targets.PelvisOffset.Z += Drop;
	Targets.FreeHand.Z += Drop;
	Targets.WeaponGrip.Z += Drop;
}

FAnimInstanceProxy* UVesnaAnimInstance::CreateAnimInstanceProxy()
{
	return new FVesnaAnimProxy(this);
}
