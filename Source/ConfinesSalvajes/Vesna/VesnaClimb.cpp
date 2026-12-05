// Confines Salvajes

#include "Vesna/VesnaClimb.h"

namespace VesnaClimb
{
	namespace
	{
		/** Altura de la cadera en la pose de referencia */
		constexpr float HipHeight = 93.2f;

		struct FHand
		{
			/** 0 = lo que haga la postura normal, 1 = lo que marca la trepada */
			float Weight = 1.f;
			/** Centro del puño, pulgar y nudillos en el espacio del borde */
			FVector Grip = FVector::ZeroVector;
			FVector Thumb = FVector(0.f, 1.f, 0.f);
			FVector Fingers = FVector(0.f, 0.f, -1.f);
			/** Hacia dónde va el codo, respecto al cuerpo */
			FVector Pole = FVector(-0.5f, -1.f, 0.f);
			/** Derecha: 0 = puño cerrado, 1 = abierta. Izquierda: cuánto cierra los dedos */
			float Fingering = 0.f;
		};

		struct FKey
		{
			float Time = 0.f;
			FVector Root = FVector::ZeroVector;
			float Yaw = 0.f;
			FVector Pelvis = FVector::ZeroVector;
			float PelvisPitch = 0.f, PelvisRoll = 0.f, PelvisYaw = 0.f;
			float SpinePitch = 0.f, SpineRoll = 0.f, SpineYaw = 0.f;
			float HeadPitch = 0.f, HeadYaw = 0.f;
			float HikeRight = 0.f, HikeLeft = 0.f;
			/** Tobillo en el espacio del borde; la rodilla, hacia KneePole respecto al cuerpo */
			FVector Ankle = FVector::ZeroVector;
			float FootPitch = 0.f, ToeBend = 0.f;
			FVector KneePole = FVector(0.1f, 1.f, 0.f);
			float StumpFlex = 0.f, StumpAbduct = 0.f;
			FHand Right, Left;
			/** Muleta: contera; travesaño una vez suelta; cuánto está suelta; y cuánto se ha atravesado el travesaño */
			FVector Tip = FVector::ZeroVector, Top = FVector::ZeroVector;
			float Lay = 0.f, Turn = 0.f;
			/** Cuánto va la mano derecha pegada al travesaño de la muleta ya tumbada: solo así la mueve */
			float Pin = 0.f;
		};

		template <typename TKey, typename FVisit>
		void Channels(TKey& K, FVisit&& Visit)
		{
			const auto Vector = [&Visit](auto& V) { Visit(V.X); Visit(V.Y); Visit(V.Z); };
			const auto Hand = [&Visit, &Vector](auto& H)
			{
				Visit(H.Weight); Vector(H.Grip); Vector(H.Thumb); Vector(H.Fingers); Vector(H.Pole); Visit(H.Fingering);
			};
			Vector(K.Root); Visit(K.Yaw); Vector(K.Pelvis);
			Visit(K.PelvisPitch); Visit(K.PelvisRoll); Visit(K.PelvisYaw);
			Visit(K.SpinePitch); Visit(K.SpineRoll); Visit(K.SpineYaw);
			Visit(K.HeadPitch); Visit(K.HeadYaw); Visit(K.HikeRight); Visit(K.HikeLeft);
			Vector(K.Ankle); Visit(K.FootPitch); Visit(K.ToeBend); Vector(K.KneePole);
			Visit(K.StumpFlex); Visit(K.StumpAbduct);
			Hand(K.Right); Hand(K.Left);
			Vector(K.Tip); Vector(K.Top); Visit(K.Lay); Visit(K.Turn); Visit(K.Pin);
		}

		/**
		 *  Curva cúbica monótona por cada valor: pasa por las claves sin pararse en ellas ni pasarse, y lo que
		 *  no cambia entre dos claves (una mano agarrada) se queda exactamente quieto
		 */
		FKey Sample(const TArray<FKey>& Keys, float Time)
		{
			int32 From = 0;
			while (From < Keys.Num() - 2 && Time > Keys[From + 1].Time)
			{
				++From;
			}
			TArray<double, TInlineAllocator<96>> Values[4];
			for (int32 Index = 0; Index < 4; ++Index)
			{
				const FKey& Key = Keys[FMath::Clamp(From + Index - 1, 0, Keys.Num() - 1)];
				Channels(Key, [&Values, Index](const auto& Value) { Values[Index].Add(Value); });
			}
			const auto At = [&Keys, From](int32 Index) { return Keys[FMath::Clamp(From + Index - 1, 0, Keys.Num() - 1)].Time; };
			const float Span = At(2) - At(1);
			const float T = FMath::Clamp((Time - At(1)) / Span, 0.f, 1.f);
			const auto Slope = [](double A, double B) { return A * B <= 0.0 ? 0.0 : 2.0 * A * B / (A + B); };

			FKey Out = Keys[From];
			int32 Channel = 0;
			Channels(Out, [&](auto& Value)
			{
				const double Y0 = Values[0][Channel], Y1 = Values[1][Channel], Y2 = Values[2][Channel], Y3 = Values[3][Channel];
				++Channel;
				const double Here = (Y2 - Y1) / Span;
				const double Before = At(1) > At(0) ? (Y1 - Y0) / (At(1) - At(0)) : 0.0;
				const double After = At(3) > At(2) ? (Y3 - Y2) / (At(3) - At(2)) : 0.0;
				const double M1 = Slope(Before, Here) * Span, M2 = Slope(Here, After) * Span;
				const double T2 = T * T, T3 = T2 * T;
				Value = (2 * T3 - 3 * T2 + 1) * Y1 + (T3 - 2 * T2 + T) * M1 + (-2 * T3 + 3 * T2) * Y2 + (T3 - T2) * M2;
			});
			return Out;
		}

		FQuat Turned(float Yaw) { return FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Yaw)); }

		/** Punto dado respecto al cuerpo de una clave, llevado al espacio del borde */
		FVector OnBody(const FKey& K, const FVector& Point) { return K.Root + Turned(K.Yaw).RotateVector(Point); }

		/** Coloca la cadera a una altura del borde, esté donde esté el origen del cuerpo */
		void Hip(FKey& K, float WorldZ) { K.Pelvis.Z = WorldZ - K.Root.Z - HipHeight; }

		/** Mano abierta, palma abajo, sobre una superficie. Pulgar y dedos respecto al cuerpo */
		void Palm(FKey& K, FHand& Hand, bool bRight, const FVector& Grip, const FVector& Pole)
		{
			const FQuat Body = Turned(K.Yaw);
			Hand.Weight = 1.f;
			Hand.Grip = Grip;
			Hand.Thumb = Body.RotateVector(FVector(bRight ? 1.f : -1.f, 0.f, 0.f));
			Hand.Fingers = Body.RotateVector(FVector(0.f, 1.f, 0.f));
			Hand.Pole = Pole;
			Hand.Fingering = bRight ? 1.f : 0.15f;
		}

		/** Mano suelta, colgando junto al cuerpo */
		void Loose(FKey& K, FHand& Hand, bool bRight, const FVector& OnMesh, const FVector& Pole)
		{
			const FQuat Body = Turned(K.Yaw);
			Hand.Weight = 1.f;
			Hand.Grip = OnBody(K, OnMesh);
			Hand.Thumb = Body.RotateVector(FVector(0.f, 1.f, 0.2f));
			Hand.Fingers = Body.RotateVector(FVector(bRight ? 0.2f : -0.2f, 0.2f, -1.f));
			Hand.Pole = Pole;
			Hand.Fingering = bRight ? 0.8f : 0.1f;
		}

		/** La derecha empuña la muleta por el travesaño, atravesado, y la contera va hacia Towards */
		void Hold(FKey& K, const FVector& Grip, const FVector& Towards, float Length, const FVector& Pole)
		{
			const FVector Along = (Towards - Grip).GetSafeNormal();
			K.Right.Weight = 1.f;
			K.Right.Grip = Grip;
			K.Right.Thumb = FVector(1.f, 0.f, 0.f);
			K.Right.Fingers = Along;
			K.Right.Pole = Pole;
			K.Right.Fingering = 0.f;
			K.Tip = Grip + Along * Length;
			K.Top = Grip;
			K.Turn = 1.f;
		}

		/** Dónde queda el puño que agarra el travesaño de la muleta tumbada */
		const FVector OnHandle(0.f, 0.f, 2.f);

		/**
		 *  La muleta tumbada arriba, a su derecha y apuntando hacia dentro, con el travesaño a HandleY del canto.
		 *  Al acabar está en End, donde la recoge rodilla en tierra
		 */
		void Laid(FKey& K, const FKey& End, float HandleY)
		{
			const FVector Back(0.f, HandleY - End.Top.Y, 0.f);
			K.Lay = 1.f;
			K.Turn = 1.f;
			K.Tip = End.Tip + Back;
			K.Top = End.Top + Back;
		}

		/** La derecha agarra el travesaño de la muleta tumbada */
		void Drag(FKey& K, const FVector& Pole)
		{
			Palm(K, K.Right, true, K.Top + OnHandle, Pole);
			K.Right.Fingering = 0.35f;
			K.Pin = 1.f;
		}

		/** La postura de las marchas convertida en clave, con las manos a su aire */
		FKey FromTargets(const FVesnaTargets& T, const FVector& Root)
		{
			FKey K;
			K.Root = Root;
			K.Pelvis = T.PelvisOffset;
			K.PelvisPitch = T.PelvisPitch; K.PelvisRoll = T.PelvisRoll; K.PelvisYaw = T.PelvisYaw;
			K.SpinePitch = T.SpinePitch; K.SpineRoll = T.SpineRoll; K.SpineYaw = T.SpineYaw;
			K.HeadPitch = T.HeadPitch; K.HeadYaw = T.HeadYaw;
			K.HikeRight = T.HikeRight; K.HikeLeft = T.HikeLeft;
			K.Ankle = Root + T.Ankle;
			K.FootPitch = T.FootPitch; K.ToeBend = T.ToeBend;
			K.StumpFlex = T.StumpFlex; K.StumpAbduct = T.StumpAbduct;
			K.Tip = Root + FMath::Lerp(T.CrutchTip, T.LaidTip, T.CrutchLay);
			K.Top = Root + FMath::Lerp(T.CrutchGrip, T.LaidTop, T.CrutchLay);
			K.Lay = T.CrutchLay;
			Loose(K, K.Right, true, FMath::Lerp(T.CrutchGrip, T.RightRestWrist, T.RightOpen), FVector(-0.3f, -1.f, 0.f));
			Loose(K, K.Left, false, T.CrutchLay > 0.f ? FVector(19.f, 17.f, 46.f) : T.FreeHand, FVector(0.45f, -1.f, 0.f));
			K.Right.Weight = 0.f;
			K.Left.Weight = 0.f;
			return K;
		}

		FVesnaTargets IdleTargets(float Time)
		{
			FVesnaGaitState State;
			State.Time = Time;
			return VesnaGait::Evaluate(State);
		}

		FVesnaTargets KneelTargets(float Time)
		{
			FVesnaGaitState State;
			State.Time = Time;
			State.Crouch = 1.f;
			State.Kneel = 1.f;
			return VesnaGait::Evaluate(State);
		}

		/** Claves de la trepada alta: deja la muleta arriba, agarra el borde, se iza, mete el codo y rueda */
		void High(float H, TArray<FKey>& Keys, const FKey& End)
		{
			const auto Add = [&Keys](float Time) -> FKey&
			{
				const FKey Last = Keys.Last();
				FKey& K = Keys.Add_GetRef(Last);
				K.Time = Time;
				return K;
			};
			// Hasta dónde llega la mano al subir la muleta, y cuánto tiene que saltar para agarrarse
			const float Reach = FMath::Min(H - 6.f, 168.f);
			const float Hop = FMath::Max(H - 180.f, 0.f);
			const bool bWall = H > 150.f;

			FKey* K = &Add(0.4f);
			K->Root = FVector(0.f, -40.f, 0.f);
			K->Ankle = FVector(8.f, -40.f, VesnaGait::AnkleHeight);
			Hip(*K, 89.f);
			K->PelvisRoll = -1.f; K->PelvisYaw = 0.f; K->SpineYaw = 0.f; K->SpineRoll = 0.f; K->HeadYaw = 0.f;
			K->HeadPitch = -16.f; K->HikeRight = 0.f;
			Hold(*K, FVector(-31.f, -31.f, 106.f), FVector(-35.f, -13.f, 190.f), 100.f, FVector(-0.7f, -0.7f, -0.2f));
			// La izquierda busca apoyo en la pared o en el borde
			if (bWall)
			{
				K->Left.Weight = 1.f;
				K->Left.Grip = FVector(21.f, -3.5f, 138.f);
				K->Left.Thumb = FVector(-1.f, 0.f, 0.3f);
				K->Left.Fingers = FVector(0.f, 0.f, 1.f);
				K->Left.Pole = FVector(0.8f, -0.3f, -0.6f);
				K->Left.Fingering = 0.05f;
			}
			else
			{
				Palm(*K, K->Left, false, FVector(21.f, 1.f, H + 0.5f), FVector(0.8f, -0.6f, -0.3f));
			}
			const FKey Leaning = *K;

			// Alarga la muleta y la apoya en el canto
			K = &Add(1.f);
			K->SpinePitch = 2.f; K->HeadPitch = -22.f;
			K->Left = Leaning.Left;
			{
				const FVector Grip(-30.f, -26.f, Reach);
				Hold(*K, Grip, FVector(-34.f, Grip.Z < H + 3.f ? -1.f : 30.f, H + 7.f), 122.f, FVector(-0.9f, -0.4f, -0.1f));
				K->HikeRight = 14.f;
			}
			// La pone encima, apuntando hacia dentro; si no llega, con un saltito
			K = &Add(1.45f);
			{
				const float Up = Hop > 0.f ? Hop + 6.f : 0.f;
				K->Root = FVector(0.f, -31.f, Up);
				K->Ankle = FVector(8.f, -32.f, VesnaGait::AnkleHeight + Up);
				K->FootPitch = Hop > 0.f ? 30.f : 0.f;
				Hip(*K, Up + 89.f);
				K->SpinePitch = 8.f; K->HikeRight = 14.f;
				const FVector Grip(-36.f, -8.f, H + 9.f);
				Hold(*K, Grip, FVector(End.Top.X, 80.f, H + 3.f), 92.f, FVector(-1.f, -0.4f, -0.2f));
			}
			// La deja apoyada donde llega la mano: ahí se queda
			K = &Add(1.75f);
			Laid(*K, End, 4.f);
			Palm(*K, K->Right, true, K->Top + OnHandle, FVector(-0.9f, -0.4f, -0.3f));
			K->HikeRight = 10.f;

			const auto Grab = [H](FKey& Key)
			{
				Palm(Key, Key.Right, true, FVector(-21.f, 1.f, H + 0.5f), FVector(-0.9f, -0.5f, -0.2f));
				Palm(Key, Key.Left, false, FVector(21.f, 1.f, H + 0.5f), FVector(0.9f, -0.5f, -0.2f));
			};
			// Flexiona la rodilla para coger impulso, ya con la derecha buscando el borde
			K = &Add(2.2f);
			K->Root = FVector(0.f, -33.f, 0.f);
			K->Ankle = FVector(8.f, -34.f, VesnaGait::AnkleHeight);
			K->FootPitch = 0.f;
			Hip(*K, Hop > 0.f ? 68.f : FMath::Min(80.f, H - 40.f));
			K->PelvisPitch = 6.f; K->SpinePitch = 10.f; K->HeadPitch = -18.f;
			K->StumpFlex = 18.f;
			Grab(*K);
			if (Hop > 0.f)
			{
				K->Right.Grip = FVector(-23.f, -7.f, FMath::Min(H - 22.f, 156.f));
				K->Left.Grip = FVector(23.f, -7.f, FMath::Min(H - 22.f, 156.f));
				// Salta y se cuelga
				K = &Add(2.45f);
				K->Root.Z = Hop + 7.f;
				K->Ankle = FVector(9.f, -28.f, Hop + 15.f);
				K->FootPitch = 30.f; K->ToeBend = 0.f;
				Hip(*K, K->Root.Z + 90.f);
				K->SpinePitch = 3.f; K->HikeRight = 12.f; K->HikeLeft = 12.f;
				Grab(*K);
			}
			K = &Add(2.75f);
			K->Root = FVector(0.f, -31.f, Hop);
			K->Ankle = Hop > 0.f ? FVector(10.f, -17.f, Hop + 22.f) : FVector(9.f, -30.f, VesnaGait::AnkleHeight);
			K->FootPitch = Hop > 0.f ? -8.f : 0.f; K->ToeBend = 0.f;
			Hip(*K, Hop > 0.f ? Hop + 84.f : FMath::Min(76.f, H - 44.f));
			K->KneePole = FVector(0.5f, 1.f, 0.f);
			K->SpinePitch = 8.f; K->HikeRight = 10.f; K->HikeLeft = 10.f;
			Grab(*K);

			// A pulso, empujando con el pie en la pared
			K = &Add(3.55f);
			K->Root = FVector(0.f, -29.f, H - 132.f);
			K->Ankle = FVector(14.f, -15.f, FMath::Max(H - 112.f, 16.f));
			K->FootPitch = -18.f;
			K->KneePole = FVector(1.f, 0.55f, 0.15f);
			Hip(*K, H - 41.f);
			K->PelvisPitch = 4.f; K->SpinePitch = 12.f; K->HeadPitch = -8.f;
			K->HikeRight = 4.f; K->HikeLeft = 4.f;
			K->StumpFlex = 10.f;
			Grab(*K);
			K->Right.Pole = FVector(-1.f, -0.7f, 0.1f);
			K->Left.Pole = FVector(1.f, -0.7f, 0.1f);

			// Brazos casi estirados, la cintura en el canto
			K = &Add(4.3f);
			K->Root = FVector(0.f, -19.f, H - 94.f);
			K->Ankle = FVector(13.f, -17.f, H - 77.f);
			K->FootPitch = 15.f;
			K->KneePole = FVector(0.5f, 1.f, 0.f);
			Hip(*K, H + 1.f);
			K->PelvisPitch = 10.f; K->SpinePitch = 24.f; K->HeadPitch = -18.f;
			K->HikeRight = -6.f; K->HikeLeft = -6.f;
			K->StumpFlex = -4.f;
			Grab(*K);
			K->Right.Pole = FVector(-0.5f, -1.f, 0.f);
			K->Left.Pole = FVector(0.5f, -1.f, 0.f);

			// Mete el codo derecho y echa el cuerpo dentro
			K = &Add(4.95f);
			K->Root = FVector(0.f, -6.f, H - 86.f);
			K->Ankle = FVector(24.f, -22.f, H - 55.f);
			K->FootPitch = 25.f;
			K->KneePole = FVector(0.8f, 0.7f, 0.f);
			Hip(*K, H + 14.f);
			K->PelvisPitch = 40.f; K->PelvisRoll = -6.f; K->SpinePitch = 38.f; K->HeadPitch = -20.f;
			K->HikeRight = 0.f; K->HikeLeft = 0.f;
			K->StumpFlex = 6.f; K->StumpAbduct = 10.f;
			// La derecha coge la muleta, que está ahí mismo, para llevársela hacia dentro
			Drag(*K, FVector(-1.f, -0.35f, -0.35f));
			Palm(*K, K->Left, false, FVector(23.f, 9.f, H + 0.5f), FVector(1.f, -0.6f, 0.2f));

			// Rueda sobre la cadera derecha y sube la pierna por el lado
			K = &Add(5.6f);
			K->Root = FVector(2.f, 13.f, H);
			K->Ankle = FVector(54.f, -2.f, H + 17.f);
			K->FootPitch = 40.f;
			K->KneePole = FVector(0.5f, 0.6f, 0.65f);
			Hip(*K, H + 26.f);
			K->PelvisPitch = 46.f; K->PelvisRoll = -28.f; K->PelvisYaw = -8.f;
			K->SpinePitch = 38.f; K->SpineRoll = 12.f; K->HeadPitch = -22.f;
			K->StumpFlex = 4.f; K->StumpAbduct = 16.f;
			Laid(*K, End, 30.f);
			Drag(*K, FVector(-1.f, -0.4f, -0.2f));
			Palm(*K, K->Left, false, FVector(28.f, 38.f, H + 0.5f), FVector(1.f, -0.6f, 0.3f));

			// Recoge la rodilla debajo
			K = &Add(6.25f);
			K->Root = FVector(1.f, 34.f, H);
			K->Ankle = FVector(20.f, 4.f, H + 14.f);
			K->FootPitch = 55.f; K->ToeBend = 35.f;
			K->KneePole = FVector(0.25f, 1.f, 0.1f);
			Hip(*K, H + 36.f);
			K->PelvisPitch = 38.f; K->PelvisRoll = -8.f; K->PelvisYaw = 0.f;
			K->SpinePitch = 45.f; K->SpineRoll = 3.f; K->HeadPitch = -24.f;
			K->StumpFlex = 18.f; K->StumpAbduct = 7.f;
			Laid(*K, End, End.Top.Y);
			Drag(*K, FVector(-0.9f, -0.6f, 0.f));
			Palm(*K, K->Left, false, FVector(22.f, 70.f, H + 0.5f), FVector(0.9f, -0.6f, 0.f));
		}

		/** Claves hasta la cintura: deja la muleta, se vuelve de espaldas, se sienta en el borde y gira la pierna */
		void Waist(float H, TArray<FKey>& Keys, const FKey& End)
		{
			const auto Add = [&Keys](float Time) -> FKey&
			{
				const FKey Last = Keys.Last();
				FKey& K = Keys.Add_GetRef(Last);
				K.Time = Time;
				return K;
			};
			// Cuanto más bajo el borde, más tiene que agacharse
			const float Low = FMath::Clamp((95.f - H) / 50.f, 0.f, 1.f);

			FKey* K = &Add(0.4f);
			K->Root = FVector(0.f, -40.f, 0.f);
			K->Ankle = FVector(8.f, -40.f, VesnaGait::AnkleHeight);
			Hip(*K, 89.f - 34.f * Low);
			K->PelvisRoll = -1.f; K->PelvisYaw = 0.f; K->SpineYaw = 0.f; K->SpineRoll = 0.f; K->HeadYaw = 0.f;
			K->PelvisPitch = 10.f * Low; K->SpinePitch = 8.f + 26.f * Low; K->HeadPitch = 4.f - 10.f * Low; K->HikeRight = 0.f;
			// La levanta por fuera, apuntando a un lado, para no meterla en la pared
			Hold(*K, FVector(-31.f, -31.f, FMath::Max(H + 22.f, 92.f)), FVector(-120.f, -26.f, FMath::Max(H + 28.f, 96.f)), 87.f, FVector(-0.8f, -0.7f, -0.1f));
			// Si el borde queda a mano, se apoya en él; si no, abre el brazo para equilibrarse
			const bool bTooLow = H < 70.f;
			if (bTooLow)
			{
				Loose(*K, K->Left, false, FVector(40.f, 12.f, 84.f), FVector(0.6f, -1.f, 0.f));
			}
			else
			{
				Palm(*K, K->Left, false, FVector(23.f, 1.f, H + 0.5f), FVector(0.8f, -0.7f, 0.f));
			}

			K = &Add(0.95f);
			Hold(*K, FVector(-38.f, -2.f, H + 11.f), FVector(End.Top.X - 2.f, 90.f, H + 4.f), 88.f, FVector(-1.f, -0.5f, 0.f));
			Hip(*K, 89.f - 40.f * Low);
			K->SpinePitch = 16.f + 26.f * Low; K->PelvisPitch = 8.f + 12.f * Low; K->HeadPitch = -12.f * Low;

			K = &Add(1.35f);
			Laid(*K, End, 12.f);
			Palm(*K, K->Right, true, K->Top + OnHandle, FVector(-0.9f, -0.5f, 0.f));

			// Se vuelve de lado, saltando sobre el pie, sin soltar el borde
			K = &Add(1.8f);
			K->Root = FVector(0.f, -29.f, 0.f);
			K->Yaw = -90.f;
			K->Ankle = OnBody(*K, FVector(7.f, 0.f, VesnaGait::AnkleHeight + 4.f));
			K->FootPitch = 12.f;
			Hip(*K, 86.f - 28.f * Low);
			K->PelvisPitch = 3.f + 6.f * Low; K->SpinePitch = 8.f + 16.f * Low; K->HeadPitch = 3.f; K->StumpFlex = 12.f;
			if (bTooLow)
			{
				Loose(*K, K->Right, true, FVector(-34.f, 6.f, 82.f), FVector(-0.6f, -1.f, 0.f));
			}
			else
			{
				Palm(*K, K->Right, true, FVector(10.f, 3.f, H + 0.5f), FVector(-0.5f, -1.f, 0.f));
			}
			Loose(*K, K->Left, false, FVector(32.f, 8.f, 96.f - 10.f * Low), FVector(0.6f, -1.f, 0.f));

			const auto Behind = [H](FKey& Key)
			{
				// De espaldas, las manos apoyadas en el canto a los lados de la cadera
				Palm(Key, Key.Right, true, FVector(20.f, 3.f, H + 0.5f), FVector(-0.35f, -1.f, 0.f));
				Palm(Key, Key.Left, false, FVector(-20.f, 3.f, H + 0.5f), FVector(0.35f, -1.f, 0.f));
			};
			K = &Add(2.35f);
			K->Root = FVector(0.f, -21.f, 0.f);
			K->Yaw = -180.f;
			K->Ankle = OnBody(*K, FVector(8.f, 7.f, VesnaGait::AnkleHeight));
			K->FootPitch = 0.f;
			Hip(*K, 80.f - 32.f * Low);
			K->PelvisPitch = 6.f - 6.f * Low; K->SpinePitch = 8.f - 8.f * Low; K->HeadPitch = 6.f; K->StumpFlex = 20.f;
			K->HikeRight = -4.f; K->HikeLeft = -4.f;
			Behind(*K);

			// Se impulsa con el pie y los brazos
			K = &Add(2.95f);
			K->Root = FVector(0.f, -6.f, FMath::Max(H - 82.f, 0.f));
			K->Ankle = FVector(-9.f, -25.f, FMath::Max(H - 74.f, 12.f));
			K->FootPitch = 30.f;
			Hip(*K, H + 8.f);
			K->PelvisPitch = -4.f; K->SpinePitch = -2.f; K->HikeRight = -10.f; K->HikeLeft = -10.f;
			K->KneePole = FVector(0.15f, 1.f, 0.3f);
			Behind(*K);

			// Sentada en el borde
			K = &Add(3.45f);
			K->Root = FVector(0.f, 13.f, FMath::Max(H - 82.f, 0.f));
			K->Ankle = FVector(-10.f, -25.f, FMath::Max(H - 34.f, 10.f));
			K->FootPitch = 10.f;
			K->KneePole = FVector(0.15f, 0.5f, 1.f);
			Hip(*K, H + 8.f);
			K->PelvisPitch = -14.f; K->SpinePitch = -6.f; K->HeadPitch = 8.f; K->StumpFlex = 60.f; K->HikeRight = -10.f; K->HikeLeft = -10.f;
			Behind(*K);

			// Gira sobre la cadera, echándose atrás, con la pierna en alto
			K = &Add(4.15f);
			K->Root = FVector(0.f, 24.f, H - 6.f);
			K->Yaw = -90.f;
			K->Ankle = OnBody(*K, FVector(13.f, 66.f, 27.f));
			Hip(*K, H + 9.f);
			K->PelvisPitch = -20.f; K->SpinePitch = -10.f; K->HeadPitch = 14.f; K->StumpFlex = 66.f;
			Palm(*K, K->Right, true, OnBody(*K, FVector(-23.f, -24.f, 6.5f)), FVector(-0.4f, -1.f, 0.f));
			Palm(*K, K->Left, false, OnBody(*K, FVector(23.f, -24.f, 6.5f)), FVector(0.4f, -1.f, 0.f));

			// Ya de cara hacia dentro, con la pierna sobre el borde
			K = &Add(4.8f);
			K->Root = FVector(0.f, 34.f, H);
			K->Yaw = 0.f;
			K->Ankle = OnBody(*K, FVector(14.f, 63.f, 13.f));
			K->FootPitch = -5.f;
			K->KneePole = FVector(0.4f, 0.3f, 1.f);
			Hip(*K, H + 10.f);
			K->PelvisPitch = -18.f; K->SpinePitch = -8.f; K->HeadPitch = 12.f; K->StumpFlex = 55.f;
			// La derecha vuelve a coger la muleta, que tiene junto a la cadera
			K->SpineRoll = -16.f;
			Drag(*K, FVector(-0.5f, -1.f, 0.f));
			Palm(*K, K->Left, false, OnBody(*K, FVector(23.f, -23.f, 1.f)), FVector(0.4f, -1.f, 0.f));

			// Echa el peso adelante y dobla la pierna por fuera hacia atrás
			K = &Add(5.45f);
			K->Root = FVector(0.f, 41.f, H);
			K->Ankle = OnBody(*K, FVector(45.f, 4.f, 16.f));
			K->FootPitch = 35.f;
			K->KneePole = FVector(0.6f, 1.f, 0.3f);
			Hip(*K, H + 33.f);
			K->PelvisPitch = 36.f; K->PelvisRoll = -10.f; K->SpinePitch = 40.f; K->HeadPitch = -22.f; K->StumpFlex = 25.f;
			K->HikeRight = -4.f; K->HikeLeft = -4.f;
			K->SpineRoll = -18.f;
			Laid(*K, End, End.Top.Y);
			Drag(*K, FVector(-0.9f, -0.6f, 0.f));
			Palm(*K, K->Left, false, OnBody(*K, FVector(22.f, 41.f, 1.f)), FVector(0.9f, -0.6f, 0.f));
		}
	}

	float Duration(float Height)
	{
		return Height > WaistHeight ? 6.95f : 6.15f;
	}

	FFrame Evaluate(float Height, float Time, float IdleTime)
	{
		const bool bHigh = Height > WaistHeight;
		const float Total = Duration(Height);
		const FVesnaTargets Idle = IdleTargets(IdleTime);
		const FVesnaTargets Kneel = KneelTargets(IdleTime + Total);

		const FKey Start = FromTargets(Idle, FVector(0.f, -StartDistance, 0.f));
		FKey End = FromTargets(Kneel, FVector(0.f, EndDistance, Height));
		End.Time = Total;

		TArray<FKey> Keys;
		Keys.Reserve(20);
		Keys.Add(Start);
		if (bHigh)
		{
			High(Height, Keys, End);
		}
		else
		{
			Waist(Height, Keys, End);
		}
		Keys.Add(End);

		FKey K = Sample(Keys, Time);
		// Cogida, el puño va exactamente donde va el travesaño
		K.Right.Grip = FMath::Lerp(K.Right.Grip, K.Top + OnHandle, FMath::Clamp(K.Pin, 0.f, 1.f));

		FFrame Out;
		Out.Root = K.Root;
		Out.Yaw = K.Yaw;
		// Las manos sueltas se mezclan con la postura de la que sale o a la que llega
		FVesnaTargets& T = Out.Targets;
		T = Time < 0.5f * Total ? Idle : Kneel;
		const FQuat Back = Turned(K.Yaw).Inverse();
		const auto Local = [&Back, &K](const FVector& Point) { return Back.RotateVector(Point - K.Root); };
		T.PelvisOffset = K.Pelvis;
		T.PelvisPitch = K.PelvisPitch; T.PelvisRoll = K.PelvisRoll; T.PelvisYaw = K.PelvisYaw;
		T.SpinePitch = K.SpinePitch; T.SpineRoll = K.SpineRoll; T.SpineYaw = K.SpineYaw;
		T.HeadPitch = K.HeadPitch; T.HeadYaw = K.HeadYaw;
		T.HikeRight = K.HikeRight; T.HikeLeft = K.HikeLeft;
		T.Ankle = Local(K.Ankle);
		T.FootPitch = K.FootPitch; T.ToeBend = K.ToeBend;
		T.KneePole = K.KneePole;
		T.StumpFlex = K.StumpFlex; T.StumpAbduct = K.StumpAbduct;
		const auto Hand = [&Back, &Local](const FHand& From, FVesnaClimbHand& To)
		{
			To.Weight = From.Weight;
			To.Grip = Local(From.Grip);
			To.Thumb = Back.RotateVector(From.Thumb);
			To.Fingers = Back.RotateVector(From.Fingers);
			To.Pole = From.Pole;
			To.Fingering = From.Fingering;
		};
		Hand(K.Right, T.ClimbRight);
		Hand(K.Left, T.ClimbLeft);
		T.CrutchTip = Local(K.Tip);
		T.LaidTip = Local(K.Tip);
		T.LaidTop = Local(K.Top);
		T.CrutchLay = K.Lay;
		T.CrutchTurn = K.Turn;
		return Out;
	}
}
