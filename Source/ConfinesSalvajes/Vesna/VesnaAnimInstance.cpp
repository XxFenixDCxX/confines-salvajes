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
#include "Vesna/VesnaBoot.h"
#include "Vesna/VesnaBootComponent.h"
#include "Vesna/VesnaBurn.h"
#include "Vesna/VesnaBurnComponent.h"
#include "Vesna/VesnaClimbComponent.h"
#include "Vesna/VesnaDragComponent.h"
#include "Vesna/VesnaFall.h"
#include "Vesna/VesnaFallComponent.h"
#include "Vesna/VesnaStanceComponent.h"

namespace VesnaPose
{
	using VesnaGait::HandOnBar;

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

	/**
	 *  Abre el puño derecho, que viene cerrado en la malla, copiando en espejo los dedos relajados de la izquierda.
	 *  Los marcos de agarre de las dos manos tienen los ejes opuestos. Llamar antes de tocar los dedos izquierdos
	 */
	void RelaxRightHand(FRig& Rig, const FQuat& HandR, const FQuat& HandL, float Alpha)
	{
		const FCompactPoseBoneIndex Left = Rig.Find(TEXT("hand_l"));
		const FCompactPoseBoneIndex Right = Rig.Find(TEXT("hand_r"));
		if (!Left.IsValid() || !Right.IsValid())
		{
			return;
		}
		const FQuat FrameL = Rig.Global(Left).GetRotation() * HandL;
		const FQuat FrameR = Rig.Global(Right).GetRotation() * HandR;
		for (const TCHAR* Finger : { TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") })
		{
			FQuat Last = FQuat::Identity;
			for (int32 Joint = 1; Joint <= 3; ++Joint)
			{
				const auto Bone = [&Rig, Finger](int32 Index, const TCHAR* Side)
				{
					return Rig.Find(*(Index < 4 ? FString::Printf(TEXT("%s_%02d_%s"), Finger, Index, Side)
						: FString::Printf(TEXT("%s_04_leaf_%s"), Finger, Side)));
				};
				const FCompactPoseBoneIndex From = Bone(Joint, TEXT("r")), To = Bone(Joint + 1, TEXT("r"));
				const FCompactPoseBoneIndex Model = Bone(Joint, TEXT("l")), ModelTo = Bone(Joint + 1, TEXT("l"));
				if (!From.IsValid())
				{
					break;
				}
				if (To.IsValid() && Model.IsValid() && ModelTo.IsValid())
				{
					const FVector Goal = FrameR.RotateVector(-FrameL.UnrotateVector(
						Rig.Global(ModelTo).GetLocation() - Rig.Global(Model).GetLocation()));
					const FQuat Delta = FQuat::FindBetweenVectors(Rig.Global(To).GetLocation() - Rig.Global(From).GetLocation(), Goal);
					Last = FQuat::Slerp(FQuat::Identity, Delta, Alpha);
					Rig.Rotate(From, Last);
				}
				else
				{
					// Sin hueso en la punta, la última falange se abre como la anterior
					Rig.Rotate(From, Last);
				}
			}
		}
	}

	/**
	 *  Lleva un brazo desde donde estaba (Wrist, Pole, Turn) hasta caer como dice Limp, girando brazo y antebrazo
	 *  sin atajar por dentro del tronco. La mano sigue al antebrazo y el giro de muñeca se reparte con él
	 */
	void GoLimp(FRig& Rig, const TCHAR* Side, const FVesnaLimpArm& Limp, const FVector& Wrist, const FVector& Pole,
		const FQuat* Turn, const FQuat& Frame)
	{
		const FString Suffix(Side);
		const bool bRight = Suffix == TEXT("r");
		const FString RootName = TEXT("upperarm_") + Suffix, MidName = TEXT("lowerarm_") + Suffix, EndName = TEXT("hand_") + Suffix;
		const FCompactPoseBoneIndex Root = Rig.Find(*RootName), Mid = Rig.Find(*MidName), End = Rig.Find(*EndName);
		if (!Root.IsValid() || !Mid.IsValid() || !End.IsValid())
		{
			return;
		}

		// De dónde viene
		const FTransform Unbent[] = { Rig.Pose[Root], Rig.Pose[Mid], Rig.Pose[End] };
		Rig.TwoBone(*RootName, *MidName, *EndName, Wrist, -FVector::YAxisVector, Pole);
		if (Turn)
		{
			Rig.SetRotation(End, *Turn);
		}
		const FQuat Before = Rig.Global(End).GetRotation();
		const FVector Shoulder = Rig.Global(Root).GetLocation();
		const double Upper = FVector::Dist(Shoulder, Rig.Global(Mid).GetLocation());
		const double Lower = FVector::Dist(Rig.Global(Mid).GetLocation(), Rig.Global(End).GetLocation());
		const FVector FromUpper = (Rig.Global(Mid).GetLocation() - Shoulder).GetSafeNormal();
		const FVector FromLower = (Rig.Global(End).GetLocation() - Rig.Global(Mid).GetLocation()).GetSafeNormal();

		// Dónde acaba: cada tramo baja lo que haga falta hasta su altura y el resto va en la dirección pedida
		const auto Segment = [](double Length, double Rise, const FVector2D& Way)
		{
			const double Z = FMath::Clamp(Rise / Length, -0.97, 0.97);
			const FVector2D Flat = Way.GetSafeNormal() * FMath::Sqrt(1.0 - Z * Z);
			return FVector(Flat.X, Flat.Y, Z);
		};
		const FVector ToUpper = Segment(Upper, Limp.ElbowHeight - Shoulder.Z, Limp.ElbowWay);
		const FVector ToLower = Segment(Lower, Limp.WristHeight - (Shoulder + ToUpper * Upper).Z, Limp.WristWay);
		const auto Swing = [&Limp](const FVector& From, const FVector& To)
		{
			return FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenVectors(From, To), Limp.Weight).RotateVector(From);
		};
		const FVector Elbow = Shoulder + Swing(FromUpper, ToUpper) * Upper;
		const FVector Goal = Elbow + Swing(FromLower, ToLower) * Lower;
		// Se resuelve otra vez desde el brazo sin doblar: encima del anterior, el giro del hombro se acumularía
		Rig.Pose[Root] = Unbent[0];
		Rig.Pose[Mid] = Unbent[1];
		Rig.Pose[End] = Unbent[2];
		Rig.TwoBone(*RootName, *MidName, *EndName, Goal, -FVector::YAxisVector, Elbow - Shoulder);

		// La mano
		const FVector Forearm = (Rig.Global(End).GetLocation() - Rig.Global(Mid).GetLocation()).GetSafeNormal();
		const FVector Fingers(FVector2D(ToLower.X, ToLower.Y).GetSafeNormal(), -Limp.Dip);
		const FVector Thumb = FMath::Lerp(FVector::ZAxisVector, FVector(Fingers.Y, -Fingers.X, 0.15f), Limp.Flat);
		const FQuat Rest = VesnaGait::HandOnBar(Thumb, Fingers, bRight) * Frame.Inverse();
		const FQuat Final = FQuat::Slerp(Before, Rest, Limp.Weight);
		FQuat Bend, Twist;
		(Final * Rig.Global(End).GetRotation().Inverse()).ToSwingTwist(Forearm, Bend, Twist);
		if (Twist.W < 0.f)
		{
			Twist = Twist * -1.f;
		}
		Rig.Rotate(Mid, FQuat::Slerp(FQuat::Identity, Twist, 0.6f * Limp.Weight));
		Rig.SetRotation(End, Final);
	}

	/** Largo del brazo del maniquí, con el que se calcularon las posiciones de la mano libre (cm) */
	constexpr float ReferenceArm = 53.3f;

	/** Postura de paso del brazo derecho: centro del puño, orientación de la mano y hacia dónde va el codo */
	struct FArmKey
	{
		FVector Grip;
		FQuat Rotation;
		FVector Pole;
	};

	/** Clave dada en la pose de referencia del tronco, llevada a la pose actual */
	FArmKey OnTorso(const FTransform& Torso, const FVector& Grip, const FVector& Thumb, const FVector& Fingers, const FVector& Pole)
	{
		return { Torso.TransformPosition(Grip), Torso.GetRotation() * HandOnBar(Thumb, Fingers, true),
			Torso.TransformVectorNoScale(Pole.GetSafeNormal()) };
	}

	/** Recorre las claves de 0 a 1: el puño por una curva suave que arranca y frena en los extremos */
	FArmKey Along(TConstArrayView<FArmKey> Keys, float Alpha)
	{
		TArray<float, TInlineAllocator<8>> Knots = { 0.f };
		for (int32 Index = 1; Index < Keys.Num(); ++Index)
		{
			Knots.Add(Knots.Last() + FMath::Max(FMath::Sqrt(static_cast<float>(FVector::Dist(Keys[Index - 1].Grip, Keys[Index].Grip))), 0.1f));
		}
		const float At = FMath::Clamp(Alpha, 0.f, 1.f) * Knots.Last();
		int32 From = 0;
		while (From < Keys.Num() - 2 && At > Knots[From + 1])
		{
			++From;
		}
		const auto Tangent = [&Keys, &Knots](int32 Index)
		{
			return Index == 0 || Index == Keys.Num() - 1 ? FVector::ZeroVector
				: (Keys[Index + 1].Grip - Keys[Index - 1].Grip) / (Knots[Index + 1] - Knots[Index - 1]);
		};
		const float Span = Knots[From + 1] - Knots[From];
		const float T = (At - Knots[From]) / Span;
		const FArmKey& A = Keys[From];
		const FArmKey& B = Keys[From + 1];
		return { FMath::CubicInterp(A.Grip, Tangent(From) * Span, B.Grip, Tangent(From + 1) * Span, T),
			FQuat::Slerp(A.Rotation, B.Rotation, T),
			FMath::Lerp(A.Pole.GetSafeNormal(), B.Pole.GetSafeNormal(), T).GetSafeNormal() };
	}

	/**
	 *  Brazo derecho al sacar un arma (al guardarla se recorre al revés). Reach: de la muleta a la empuñadura
	 *  en la espalda. Present: saca el arma a lo largo de su funda y la trae a la guardia.
	 *  Shrug: cuánto sube el hombro para ganar alcance (grados)
	 */
	FArmKey DrawArm(const FVesnaTargets& T, const FArmKey& Crutch, const FArmKey& Guard, const FTransform& SpineRef,
		const FTransform& Spine, float& Shrug)
	{
		const bool bSword = T.Weapon == EVesnaWeapon::Sword;
		const FTransform Torso = SpineRef.Inverse() * Spine;
		const FTransform Back = VesnaGait::Sheath(T.Weapon).GetRelativeTransform(SpineRef) * Spine;
		const FArmKey Grab = { Back.GetLocation(), Back.GetRotation(),
			Torso.TransformVectorNoScale((bSword ? FVector(-0.85f, 0.51f, 0.17f) : FVector(-1.f, 0.f, 0.2f)).GetSafeNormal()) };

		// Lo que desliza el arma antes de girar: la espada por la vaina, la ballesta hacia fuera de la mochila
		const FVector Pull = bSword ? -Back.GetRotation().GetAxisZ() * 28.f : Torso.TransformVectorNoScale(FVector(-13.f, 0.f, 0.f));
		const float PullEnd = bSword ? 0.34f : 0.3f;
		// La vaina está abierta por un canto: sin mover el puño, la espada se inclina y la hoja sale por ese lado
		const float TiltEnd = bSword ? 0.5f : PullEnd;
		const FQuat Tilt(FVector::YAxisVector, FMath::DegreesToRadians(bSword ? -18.f : 0.f));
		const FArmKey Out = { Grab.Grip + Pull, Grab.Rotation,
			Torso.TransformVectorNoScale((bSword ? FVector(-0.7f, 0.72f, 0.f) : FVector(-1.f, 0.f, 0.1f)).GetSafeNormal()) };
		const FArmKey Clear = { Out.Grip, Grab.Rotation * Tilt, Out.Pole };

		Shrug = 0.f;
		if (bSword)
		{
			const float Up = T.Present <= 0.f ? 0.5f * FMath::SmoothStep(0.6f, 1.f, T.Reach)
				: (T.Present < PullEnd ? 0.5f + 0.5f * T.Present / PullEnd
					: 1.f - FMath::SmoothStep(0.f, 0.5f, (T.Present - TiltEnd) / (1.f - TiltEnd)));
			Shrug = 18.f * Up;
		}

		if (T.Present <= 0.f)
		{
			// Espada: sube por delante del hombro, con el codo abierto, y baja sobre la empuñadura.
			// Ballesta: el codo va atrás y la mano rodea el costado por debajo
			const FArmKey Sword[] = { Crutch,
				OnTorso(Torso, FVector(-24.f, 12.f, 104.f), FVector(-0.23f, 0.77f, 0.6f), FVector(0.2f, 0.97f, 0.13f), FVector(-0.49f, -0.87f, -0.02f)),
				OnTorso(Torso, FVector(-36.f, 13.f, 157.f), FVector(0.03f, 1.f, -0.06f), FVector(0.7f, -0.25f, 0.67f), FVector(-0.74f, -0.51f, -0.44f)),
				OnTorso(Torso, FVector(-26.f, -8.f, 177.f), FVector(0.65f, 0.57f, -0.51f), FVector(0.92f, 0.1f, 0.37f), FVector(-0.86f, -0.23f, -0.46f)),
				Grab };
			const FArmKey Crossbow[] = { Crutch,
				OnTorso(Torso, FVector(-30.f, 10.f, 98.f), FVector(0.3f, 1.f, 0.f), FVector(0.f, -0.2f, -1.f), FVector(-0.5f, -1.f, 0.f)),
				OnTorso(Torso, FVector(-37.f, -9.f, 115.f), FVector(0.9f, 0.4f, 0.1f), FVector(0.f, -0.4f, -0.9f), FVector(-0.9f, -0.5f, 0.1f)),
				Grab };
			return Along(bSword ? TConstArrayView<FArmKey>(Sword) : TConstArrayView<FArmKey>(Crossbow), T.Reach);
		}

		if (T.Present < PullEnd)
		{
			const float A = T.Present / PullEnd;
			return { Grab.Grip + Pull * A, Grab.Rotation, FMath::Lerp(Grab.Pole, Out.Pole, A).GetSafeNormal() };
		}
		if (T.Present < TiltEnd)
		{
			return { Out.Grip, FQuat::Slerp(Out.Rotation, Clear.Rotation, (T.Present - PullEnd) / (TiltEnd - PullEnd)), Out.Pole };
		}

		// Fuera ya, la pasa por encima del hombro (la punta queda atrás) y la baja a la guardia
		const FArmKey Sword[] = { Clear,
			OnTorso(Torso, FVector(-39.f, -3.f, 183.f), FVector(0.2f, -0.95f, -0.1f), FVector(-0.23f, -0.15f, 0.96f), FVector(-0.76f, 0.38f, -0.52f)),
			OnTorso(Torso, FVector(-37.f, 19.f, 158.f), FVector(0.1f, -0.1f, 1.f), FVector(-0.08f, 0.99f, 0.11f), FVector(-0.6f, -0.3f, -0.75f)),
			Guard };
		const FArmKey Crossbow[] = { Clear,
			OnTorso(Torso, FVector(-37.f, 8.f, 119.f), FVector(0.7f, 0.1f, 0.7f), FVector(0.f, 0.8f, -0.5f), FVector(-0.9f, -0.4f, -0.2f)),
			Guard };
		return Along(bSword ? TConstArrayView<FArmKey>(Sword) : TConstArrayView<FArmKey>(Crossbow), (T.Present - TiltEnd) / (1.f - TiltEnd));
	}

	/** HandR/HandL: marco de agarre de cada mano en el espacio de su hueso */
	void Apply(FCompactPose& Pose, const FVesnaTargets& T, const FVector& GripOffset, const FQuat& HandR, const FQuat& HandL,
		const FTransform& SpineRef, const FTransform& PelvisRef)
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
		// Cuánto se ha ido la cadera al caer: los brazos parten de donde estaban respecto de ella
		FVector Fallen = FVector::ZeroVector;
		if (T.PelvisPlaced > 0.f)
		{
			Fallen = (T.PelvisGoal - Rig.Global(Pelvis).GetLocation()) * T.PelvisPlaced;
			Rig.Move(Pelvis, Fallen);
		}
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
		const FQuat HeadAim = Yaw(T.HeadYaw) * Roll(T.HeadRoll) * Pitch(T.HeadPitch) * HeadRef;
		Rig.Rotate(TEXT("neck_01"), FQuat::Slerp(FQuat::Identity, HeadAim * Rig.Global(Head).GetRotation().Inverse(), 0.4f));
		Rig.SetRotation(Head, FQuat::Slerp(Rig.Global(Head).GetRotation(), HeadAim, 0.85f));

		Rig.Rotate(TEXT("clavicle_r"), Roll(T.HikeRight));
		Rig.Rotate(TEXT("clavicle_l"), Roll(-T.HikeLeft));

		// Pierna izquierda
		Rig.TwoBone(TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), T.Ankle, FVector::YAxisVector, T.KneePole);
		Rig.SetRotation(Foot, Roll(T.FootRoll) * Pitch(T.FootPitch) * Yaw(-4.f) * FootRef);
		Rig.Rotate(TEXT("ball_l"), Pitch(-T.ToeBend));
		Pose[Foot].SetScale3D(FVector(T.FootScale));

		// Muñón derecho
		Rig.Rotate(TEXT("thigh_r"), Pitch(-T.StumpFlex) * Roll(T.StumpAbduct));

		// Brazo derecho: sobre el mango de la muleta, yendo a la espalda o empuñando el arma
		const bool bSword = T.Weapon == EVesnaWeapon::Sword;
		const FVector Held = FMath::Lerp(T.CrutchGrip, T.Handover, T.Carry);
		const FVector Shaft = (T.CrutchTip - Held).GetSafeNormal();
		// Al bajarla hasta el suelo, la muñeca gira: el pulgar queda arriba y los nudillos abajo
		const float Low = T.Combat > 0.5f ? 0.f : T.CrutchLower;
		const FVector Thumb = FMath::Lerp(FVector::YAxisVector, FVector(0.f, 0.25f, 1.f), Low).GetSafeNormal();
		const FVector Knuckles = FMath::Lerp(Shaft + FVector(0.35f, 0.f, 0.f), FVector(0.35f, 0.3f, -1.f), Low);
		const FArmKey OnCrutch = { Held, HandOnBar(Thumb, Knuckles, true), FVector(-0.28f, -1.f, 0.f) };
		const FArmKey Guard = { T.WeaponGrip, HandOnBar(T.WeaponDir, T.WeaponFingers, true), T.WeaponPole };
		FArmKey Right = OnCrutch;
		if (T.Reach > 0.f && Spine03.IsValid())
		{
			// El arma a la espalda acompaña al tronco
			float Shrug = 0.f;
			Right = DrawArm(T, OnCrutch, Guard, SpineRef, Rig.Global(Spine03), Shrug);
			Rig.Rotate(TEXT("clavicle_r"), Roll(Shrug));
		}
		if (T.AttackWeight > 0.f && Spine03.IsValid())
		{
			// El golpe acompaña al tronco; la recarga, a la cadera, donde va el gancho
			const FTransform Anchor = T.bAttackOnPelvis ? PelvisRef.Inverse() * Rig.Global(Pelvis) : SpineRef.Inverse() * Rig.Global(Spine03);
			const float W = T.AttackWeight;
			Right.Grip = FMath::Lerp(Right.Grip, Anchor.TransformPosition(T.AttackGrip), W);
			Right.Rotation = FQuat::Slerp(Right.Rotation, Anchor.GetRotation() * T.AttackRotation, W);
			Right.Pole = FMath::Lerp(Right.Pole.GetSafeNormal(), Anchor.TransformVectorNoScale(T.AttackPole), W).GetSafeNormal();
		}
		const FVector RightGrip = Right.Grip;
		const FQuat RightRotation = Right.Rotation;
		FVector RightPole = Right.Pole;
		FVector RightWrist = RightGrip - RightRotation.RotateVector(GripOffset);
		if (T.RightOpen > 0.f)
		{
			// Ya sin muleta, el brazo cuelga como el izquierdo
			if (const FCompactPoseBoneIndex Arm = Rig.Find(TEXT("upperarm_r")), Elbow = Rig.Find(TEXT("lowerarm_r"));
				Arm.IsValid() && Elbow.IsValid())
			{
				const FVector Shoulder = Rig.Global(Arm).GetLocation();
				const float Length = FVector::Dist(Shoulder, Rig.Global(Elbow).GetLocation())
					+ FVector::Dist(Rig.Global(Elbow).GetLocation(), Rig.Global(Hand).GetLocation());
				RightWrist = FMath::Lerp(RightWrist, Shoulder + (T.RightRestWrist - Shoulder) * (Length / ReferenceArm), T.RightOpen);
				RightPole = FMath::Lerp(RightPole, FVector(-0.45f, -1.f, 0.f), T.RightOpen);
			}
		}
		FQuat RightTurn = RightRotation;
		float RightOpen = T.RightOpen;
		// Cuánto se deja la muñeca derecha como caiga
		float RightLimp = T.RightOpen;
		if (const FVesnaClimbHand& Climb = T.ClimbRight; Climb.Weight > 0.f)
		{
			const FQuat Goal = HandOnBar(Climb.Thumb, Climb.Fingers, true);
			RightTurn = FQuat::Slerp(RightTurn, Goal, Climb.Weight);
			RightWrist = FMath::Lerp(RightWrist, Climb.Grip - Goal.RotateVector(GripOffset), Climb.Weight);
			RightPole = FMath::Lerp(RightPole.GetSafeNormal(), Climb.Pole.GetSafeNormal(), Climb.Weight);
			RightOpen = FMath::Lerp(RightOpen, Climb.Fingering, Climb.Weight);
			RightLimp *= 1.f - Climb.Weight;
		}
		if (T.LimpRight.Weight > 0.f)
		{
			const FQuat Gripping = RightTurn * HandR.Inverse();
			GoLimp(Rig, TEXT("r"), T.LimpRight, RightWrist + Fallen, RightPole, &Gripping, HandR);
			RightOpen = FMath::Lerp(RightOpen, T.LimpRight.Fingering, T.LimpRight.Weight);
		}
		else
		{
			Rig.TwoBone(TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), RightWrist, -FVector::YAxisVector, RightPole);
			// La mano derecha ya viene cerrada sobre el mango en la malla
			Rig.SetRotation(Hand, FQuat::Slerp(RightTurn * HandR.Inverse(), Rig.Global(Hand).GetRotation(), RightLimp));
		}
		if (RightOpen > 0.f)
		{
			RelaxRightHand(Rig, HandR, HandL, RightOpen);
		}

		// Brazo izquierdo: libre, o abrazando la muleta bajo la axila y agarrando el fuste
		const FCompactPoseBoneIndex LeftHand = Rig.Find(TEXT("hand_l"));
		const FCompactPoseBoneIndex LeftArm = Rig.Find(TEXT("upperarm_l"));
		if (!LeftHand.IsValid() || !LeftArm.IsValid())
		{
			return;
		}
		const FVector Armpit = Rig.Global(LeftArm).GetLocation() + VesnaGait::ArmpitOffset;
		// Con arma, para dejarla la saca de la axila y la baja con la mano
		const float Lowering = T.Transfer >= 1.f ? T.CrutchLower : 0.f;
		const FVector Carried = FMath::Lerp(FMath::Lerp(T.Handover, Armpit, T.Transfer), T.HeldTop, Lowering);
		const FVector Top = FMath::Lerp(Carried, T.LaidTop, T.CrutchLay);
		const FVector Down = (FMath::Lerp(T.CrutchTip, T.LaidTip, T.CrutchLay) - Top).GetSafeNormal();
		const FQuat OnShaft = HandOnBar(-Down, FVector(-0.35f, 1.f, 0.f), false);
		// La toma justo bajo el mango y, al subirla, deja la mano más abajo en el fuste
		const FVector ShaftGrip = Top + Down * FMath::Lerp(FMath::Lerp(11.f, 40.f, T.Transfer), 4.f, Lowering);
		// La mano derecha usa GripOffset; la izquierda, su simétrico.
		// La mano libre se acerca al hombro en proporción al largo del brazo, para conservar el codo
		const FVector Shoulder = Rig.Global(LeftArm).GetLocation();
		const FCompactPoseBoneIndex Elbow = Rig.Find(TEXT("lowerarm_l"));
		const float ArmLength = Elbow.IsValid()
			? FVector::Dist(Shoulder, Rig.Global(Elbow).GetLocation()) + FVector::Dist(Rig.Global(Elbow).GetLocation(), Rig.Global(LeftHand).GetLocation())
			: ReferenceArm;
		const FVector Free = Shoulder + (T.FreeHand - Shoulder) * (ArmLength / ReferenceArm);
		const float C = T.Carry;
		FVector LeftWrist = FMath::Lerp(Free, ShaftGrip + OnShaft.RotateVector(GripOffset), C);
		FVector LeftPole = FMath::Lerp(FVector(0.45f, -1.f, 0.f), FVector(0.55f, -1.f, 0.f), C);
		FQuat LeftRotation = OnShaft;
		// Cuánto gira la muñeca para agarrar y cuánto se cierran los dedos
		float Turn = C;
		float Grasp = 0.8f * C;
		if (T.LeftRest > 0.f)
		{
			if (T.Weapon == EVesnaWeapon::Crossbow)
			{
				// De rodillas, la palma hacia arriba bajo la cureña; apuntando, envuelve la mano que empuña
				const FTransform Bow(RightRotation, RightGrip);
				const float Aiming = T.bAttackOnPelvis ? T.Aim * (1.f - T.AttackWeight) : T.Aim;
				const FVector Support = FMath::Lerp(FVector(-12.5f, 0.f, 4.6f), FVector(-1.f, 2.2f, -2.6f), Aiming);
				const FQuat Under = HandOnBar(RightRotation.RotateVector(-FVector::XAxisVector), FVector(-1.f, 0.25f, 0.2f), false);
				const FQuat Around = HandOnBar(RightRotation.RotateVector(FVector(-0.55f, 0.f, 0.83f)),
					RightRotation.RotateVector(FVector(-0.75f, -0.65f, -0.15f)), false);
				const FQuat Cradle = FQuat::Slerp(Under, Around, Aiming);
				LeftWrist = FMath::Lerp(LeftWrist, Bow.TransformPosition(Support) + Cradle.RotateVector(GripOffset), T.LeftRest);
				LeftRotation = FQuat::Slerp(LeftRotation, Cradle, T.LeftRest);
				LeftPole = FMath::Lerp(LeftPole, FVector(0.6f, -0.4f, -0.8f), T.LeftRest);
				Grasp *= FMath::Lerp(1.f, FMath::Lerp(0.35f, 0.75f, Aiming), T.LeftRest);
			}
			else
			{
				// Con la espada, la mano suelta y relajada sobre el muslo
				LeftWrist = FMath::Lerp(LeftWrist, Shoulder + (T.LeftRestWrist - Shoulder) * (ArmLength / ReferenceArm), T.LeftRest);
				LeftPole = FMath::Lerp(LeftPole, FVector(0.45f, -1.f, 0.f), T.LeftRest);
				Turn *= 1.f - T.LeftRest;
				Grasp *= 1.f - T.LeftRest;
			}
		}
		if (T.LeftOff > 0.f && Spine03.IsValid())
		{
			// Recarga: suelta el fuste, coge un virote de la correa y lo deja sobre la ballesta
			const FTransform Torso = SpineRef.Inverse() * Rig.Global(Spine03);
			const FTransform Bow(RightRotation, RightGrip);
			const FVector Strap = Torso.TransformPosition(VesnaGait::StrapBolt);
			const FVector OnBow = Bow.TransformPosition(VesnaGait::BoltOnBow + VesnaGait::BoltPinch);
			const FQuat AtStrap = Torso.GetRotation() * HandOnBar(FVector(0.2f, 0.1f, 1.f), FVector(-1.f, 0.1f, 0.2f), false);
			const FQuat AtBow = HandOnBar(RightRotation.RotateVector(-FVector::XAxisVector), FVector(-1.f, 0.35f, -0.4f), false);
			FVector Pinch = FMath::Lerp(Strap, OnBow, T.LeftToBow);
			// Pasa por encima y por delante de la ballesta
			Pinch += FVector(0.f, 3.f, 7.f) * FMath::Sin(UE_PI * T.LeftToBow);
			const FQuat Handle = FQuat::Slerp(AtStrap, AtBow, T.LeftToBow);
			LeftRotation = FQuat::Slerp(LeftRotation, Handle, T.LeftOff);
			LeftWrist = FMath::Lerp(LeftWrist, Pinch + Handle.RotateVector(GripOffset), T.LeftOff);
			LeftPole = FMath::Lerp(LeftPole, FVector(0.9f, -0.35f, -0.5f), T.LeftOff);
			Turn = FMath::Lerp(Turn, C, T.LeftOff);
			Grasp = FMath::Lerp(Grasp, 0.8f * C, T.LeftOff);
		}
		if (T.LimpLeft.Weight > 0.f)
		{
			const FQuat Gripping = LeftRotation * HandL.Inverse();
			GoLimp(Rig, TEXT("l"), T.LimpLeft, LeftWrist + Fallen, LeftPole, Turn > 0.5f ? &Gripping : nullptr, HandL);
			Curl(Rig, TEXT("l"), Rig.Global(LeftHand).GetRotation() * HandL, FMath::Lerp(Grasp, T.LimpLeft.Fingering, T.LimpLeft.Weight));
			return;
		}
		if (const FVesnaClimbHand& Climb = T.ClimbLeft; Climb.Weight > 0.f)
		{
			const FQuat Goal = HandOnBar(Climb.Thumb, Climb.Fingers, false);
			LeftWrist = FMath::Lerp(LeftWrist, Climb.Grip + Goal.RotateVector(GripOffset), Climb.Weight);
			LeftPole = FMath::Lerp(LeftPole.GetSafeNormal(), Climb.Pole.GetSafeNormal(), Climb.Weight);
			Rig.TwoBone(TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), LeftWrist, -FVector::YAxisVector, LeftPole);
			const FQuat Natural = Rig.Global(LeftHand).GetRotation();
			Rig.SetRotation(LeftHand, FQuat::Slerp(Natural, Goal * HandL.Inverse(), Climb.Weight));
			Curl(Rig, TEXT("l"), Rig.Global(LeftHand).GetRotation() * HandL, FMath::Lerp(Grasp, Climb.Fingering, Climb.Weight));
			return;
		}
		Rig.TwoBone(TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), LeftWrist, -FVector::YAxisVector, LeftPole);
		if (C > 0.f)
		{
			const FQuat Natural = Rig.Global(LeftHand).GetRotation();
			Rig.SetRotation(LeftHand, FQuat::Slerp(Natural, LeftRotation * HandL.Inverse(), Turn));
			// La izquierda viene relajada: solo se cierra para agarrar
			Curl(Rig, TEXT("l"), Rig.Global(LeftHand).GetRotation() * HandL, Grasp);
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
	FTransform PelvisRef = FTransform::Identity;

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
			PelvisRef = UVesnaAnimInstance::RefTransform(Body->GetSkeletalMeshAsset(), TEXT("pelvis"));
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
		VesnaPose::Apply(Output.Pose, Targets, GripOffset, HandR, HandL, SpineRef, PelvisRef);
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

	const UVesnaClimbComponent* Climb = Character->FindComponentByClass<UVesnaClimbComponent>();
	if (Climb && Climb->IsClimbing())
	{
		// La trepada marca toda la pose; al acabar queda agachada, rodilla en tierra y con la muleta al lado
		State.Time += DeltaSeconds;
		State.Move = State.Run = State.Draw = State.Air = State.Phase = 0.f;
		State.Crouch = State.Kneel = 1.f;
		State.Attack = Stance->GetCombat().GetState();
		FootGround = CrutchGround = 0.f;
		Targets = Climb->GetFrame().Targets;
		return;
	}

	const UVesnaFallComponent* Fall = Character->FindComponentByClass<UVesnaFallComponent>();
	if (Fall && Fall->IsCollapsing())
	{
		// Cae desde la postura en que la pilló el golpe, que se queda encogida
		FVesnaGaitState Struck = State;
		Struck.Hurt.Push = Fall->GetPush();
		Struck.Hurt.Time = FMath::Min(Fall->GetTime(), VesnaGait::HurtOut);
		Struck.Attack = Stance->GetCombat().GetState();
		FVesnaTargets Base = VesnaGait::Evaluate(Struck);
		Base.Ankle.Z += FootGround;
		Base.CrutchTip.Z += CrutchGround;
		Base.CrutchGrip.Z += CrutchGround;
		Base.PelvisOffset.Z += FMath::Min3(FootGround, CrutchGround, 0.f);
		Targets = VesnaFall::Pose(Base, Fall->GetTime());
		Targets.PelvisGoal.Z += FootGround;
		for (FVesnaLimpArm* Arm : { &Targets.LimpLeft, &Targets.LimpRight })
		{
			Arm->ElbowHeight += FootGround;
			Arm->WristHeight += FootGround;
		}
		return;
	}

	const UVesnaDragComponent* Drag = Character->FindComponentByClass<UVesnaDragComponent>();
	if (Drag && Drag->IsSeized())
	{
		// Arrastrada: parte de estar parada con lo que llevara, y a eso vuelve
		State.Move = State.Run = State.Air = State.Crouch = State.Kneel = State.Phase = 0.f;
		State.Hurt.Time = -1.f;
		State.Draw = Drag->GetState().Tool == VesnaDrag::ETool::Crutch ? 0.f : 1.f;
		State.Attack = Stance->GetCombat().GetState();
		State.Attack.Attack = EVesnaAttack::None;
		State.Attack.Aim = 0.f;
		State.Time += DeltaSeconds;
		FootGround = CrutchGround = 0.f;
		Targets = VesnaDrag::Pose(VesnaGait::Evaluate(State), Drag->GetState());
		return;
	}

	const UVesnaBootComponent* Boot = Character->FindComponentByClass<UVesnaBootComponent>();
	if (Boot && Boot->IsChanging())
	{
		// Parte de estar parada con la muleta y a eso vuelve
		State.Move = State.Run = State.Air = State.Crouch = State.Kneel = State.Phase = State.Draw = 0.f;
		State.Hurt.Time = -1.f;
		State.Attack = Stance->GetCombat().GetState();
		State.Attack.Attack = EVesnaAttack::None;
		State.Time += DeltaSeconds;
		FootGround = CrutchGround = 0.f;
		Targets = VesnaBoot::Pose(VesnaGait::Evaluate(State), Boot->GetPoseTime());
		return;
	}

	const UVesnaBurnComponent* Burn = Character->FindComponentByClass<UVesnaBurnComponent>();
	if (Burn && Burn->IsBurning())
	{
		// Parte de estar parada con la muleta y a eso vuelve
		State.Move = State.Run = State.Air = State.Crouch = State.Kneel = State.Phase = State.Draw = 0.f;
		State.Hurt.Time = -1.f;
		State.Attack = Stance->GetCombat().GetState();
		State.Attack.Attack = EVesnaAttack::None;
		State.Time += DeltaSeconds;
		FootGround = CrutchGround = 0.f;
		Targets = VesnaBurn::Pose(State, Burn->GetPoseTime());
		return;
	}

	const FVesnaHurt& Hurt = Stance->GetHurt();
	if (Hurt.Time >= 0.f)
	{
		// Encajando un golpe la marcha se queda donde estaba; al rehacerse acaba en reposo
		State.Hurt = Hurt;
		State.Attack = Stance->GetCombat().GetState();
		State.Air = FMath::FInterpConstantTo(State.Air, Character->GetCharacterMovement()->IsFalling() ? 1.f : 0.f, DeltaSeconds, 5.f);
		Targets = VesnaGait::Evaluate(State);
		OnGround(DeltaSeconds);
		return;
	}
	if (State.Hurt.Time >= 0.f)
	{
		State.Hurt.Time = -1.f;
		State.Move = State.Run = 0.f;
	}

	const float Speed = Character->GetVelocity().Size2D();
	const bool bFalling = Character->GetCharacterMovement()->IsFalling();
	const bool bCombat = Stance->GetStance() == EVesnaStance::Combat;
	const float WalkSpeed = FMath::Max(bCombat ? Stance->CombatWalkSpeed : Stance->CrutchWalkSpeed, 1.f);

	State.WalkStride = Stance->CrutchStride;
	State.RunStride = Stance->CrutchRunStride;
	State.CombatStride = Stance->CombatStride;
	State.CrouchStride = Stance->CrouchStride;
	// Agachada mientras lo pida, o mientras el techo no la deje levantarse
	const bool bLow = Stance->GetPosture() != EVesnaPosture::Standing || Character->bIsCrouched;
	State.Crouch = FMath::FInterpConstantTo(State.Crouch, bLow ? 1.f : 0.f, DeltaSeconds, 1.f / VesnaGait::CrouchTime);
	const bool bKneel = Stance->GetPosture() == EVesnaPosture::Kneeling && State.Crouch >= 1.f;
	State.Kneel = FMath::FInterpConstantTo(State.Kneel, bKneel ? 1.f : 0.f, DeltaSeconds, 1.f / VesnaGait::KneelTime);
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
	float DrawTarget = !bCombat ? 0.f : (State.Weapon != Stance->GetWeapon() ? VesnaGait::DrawSwitch : 1.f);
	State.Attack = Stance->GetCombat().GetState();
	if (Stance->GetCombat().IsBusy())
	{
		// No guarda ni cambia de arma a mitad de un golpe
		DrawTarget = 1.f;
	}
	// Con la muleta en el suelo, primero se levanta
	if (State.Kneel <= 0.f)
	{
		State.Draw = FMath::FInterpConstantTo(State.Draw, DrawTarget, DeltaSeconds, 1.f / VesnaGait::DrawTime);
	}
	State.Air = FMath::FInterpConstantTo(State.Air, bFalling ? 1.f : 0.f, DeltaSeconds, 5.f);
	State.Time += DeltaSeconds;
	if (!bFalling)
	{
		State.Phase = FMath::Frac(State.Phase + DeltaSeconds * Speed / FMath::Max(State.CurrentStride(), 1.f));
	}

	Targets = VesnaGait::Evaluate(State);
	OnGround(DeltaSeconds);
}

void UVesnaAnimInstance::Restart()
{
	State = FVesnaGaitState();
	FootGround = CrutchGround = 0.f;
	Targets = VesnaGait::Evaluate(State);
}

void UVesnaAnimInstance::OnGround(float DeltaSeconds)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwningActor());
	const bool bFalling = Character->GetCharacterMovement()->IsFalling();
	// Terreno irregular: cada apoyo busca su suelo y la cadera baja con el más hundido
	FootGround = FMath::FInterpTo(FootGround, bFalling ? 0.f : GroundOffset(Targets.Ankle), DeltaSeconds, 15.f);
	CrutchGround = FMath::FInterpTo(CrutchGround, bFalling ? 0.f : GroundOffset(Targets.CrutchTip), DeltaSeconds, 15.f);
	Targets.Ankle.Z += FootGround;
	Targets.CrutchTip.Z += CrutchGround;
	Targets.CrutchGrip.Z += CrutchGround;
	Targets.Handover.Z += CrutchGround;
	Targets.LaidTip.Z += FootGround;
	Targets.LaidTop.Z += FootGround;
	Targets.HeldTop.Z += FootGround;
	const float Drop = FMath::Min3(FootGround, CrutchGround, 0.f);
	Targets.PelvisOffset.Z += Drop;
	Targets.FreeHand.Z += Drop;
	Targets.WeaponGrip.Z += Drop;
	Targets.LeftRestWrist.Z += Drop;
	Targets.RightRestWrist.Z += Drop;
}

FAnimInstanceProxy* UVesnaAnimInstance::CreateAnimInstanceProxy()
{
	return new FVesnaAnimProxy(this);
}
