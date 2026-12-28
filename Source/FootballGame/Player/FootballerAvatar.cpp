#include "Player/FootballerAvatar.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Components/StaticMeshComponent.h"
#include "Core/FootballLook.h"
#include "Core/JustFootballSettings.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Locker/Wardrobe.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/DribbleFoot.h"
#include "Player/FootballerAnimInstance.h"
#include "Player/Gait.h"

namespace
{
	/** Below this speed the player counts as standing still. */
	constexpr double MovingSpeed = 220.0;

	/** The model was made facing +Y. */
	const FRotator Upright(0.0, -90.0, 0.0);

	/** How high the brim of a hat sits, where hair is cut off underneath it. */
	constexpr double HatLine = 134.0;

	constexpr float SkinRoughness = 0.6f;
	constexpr float ClothRoughness = 0.8f;

	FVector CentreOf(const UStaticMesh* Model)
	{
		return Model ? Model->GetBounds().Origin : FVector::ZeroVector;
	}

	bool IsWornOn(ESides Sides, ESides Side)
	{
		return Sides == ESides::Both || Sides == Side;
	}

	/** Shows or hides one part of a model, by material slot. */
	void Show(USkeletalMeshComponent& Mesh, FName Slot, bool bShow)
	{
		if (const int32 Index = Mesh.GetMaterialIndex(Slot); Index != INDEX_NONE)
		{
			Mesh.ShowMaterialSection(Index, Index, bShow, 0);
		}
	}

	FLinearColor Placed(const FFaceMark& Mark)
	{
		return FLinearColor(Mark.Apart, Mark.Height, Mark.Tilt, Mark.Across);
	}

	FLinearColor Sized(const FFaceMark& Mark)
	{
		// The material has no switch for each part, so one that is not wanted is drawn too small to see.
		return Mark.bShown ? FLinearColor(Mark.Size.X, Mark.Size.Y, Mark.Cell, 1.f) : FLinearColor(0.f, 0.f, Mark.Cell, 0.f);
	}

	/** Moves that only need the first part of the clip when the player is already running on. */
	bool CanRunOutOf(EAvatarAction Action)
	{
		return Action == EAvatarAction::Kick || Action == EAvatarAction::Pass || Action == EAvatarAction::Flick;
	}

	void Ease(double& Value, double Target, double DeltaTime, double Rate)
	{
		Value = FMath::FInterpTo(Value, Target, DeltaTime, Rate);
	}
}

UFootballerAvatar::UFootballerAvatar()
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	SetRelativeRotation(Upright);
}

void UFootballerAvatar::Build(const FAppearance& Look)
{
	SetSkeletalMesh(Wardrobe::LoadPart(TEXT("Body")));
	for (const FName Clip : FootballerClips::Stances())
	{
		Clips.Add(Clip, FootballerClips::Load(Clip));
	}
	for (uint8 Action = static_cast<uint8>(EAvatarAction::Kick); Action <= static_cast<uint8>(EAvatarAction::Despair); ++Action)
	{
		for (const double Foot : {DribbleFoot::Left, DribbleFoot::Right})
		{
			const FName Clip = FootballerClips::ForAction(static_cast<EAvatarAction>(Action), Foot);
			Clips.Add(Clip, FootballerClips::Load(Clip));
		}
	}

	SetAnimInstanceClass(UFootballerAnimInstance::StaticClass());
	Pose = Cast<UFootballerAnimInstance>(GetAnimInstance());

	// So that a frame is posed from this frame's movement, not the last one's.
	AddTickPrerequisiteActor(GetOwner());

	Wear(Look);
}

void UFootballerAvatar::Wear(const FAppearance& Look)
{
	Worn = Look;
	if (Pose)
	{
		Pose->Physique = FootballerStyling::Physique(Look);
	}
	for (const FWardrobeItem& Jaw : Wardrobe::Items(EWardrobe::Jaw))
	{
		SetMorphTarget(Jaw.Id, Jaw.Id == Look.Jaw ? 1.f : 0.f);
	}
	WearClothes(Look);
	WearHair(Look);
	WearItems(Look.HeadItems, EWardrobe::HeadItem);
	WearItems(Look.FaceItems, EWardrobe::FaceItem);
	WearItems(Look.BodyItems, EWardrobe::BodyItem);

	for (const auto& [Place, Kind, Style] : {TTuple<FName, EWardrobe, FName>("Ears", EWardrobe::Ears, Look.Ears), TTuple<FName, EWardrobe, FName>("Nose", EWardrobe::Nose, Look.Nose.Style)})
	{
		UStaticMesh* Model = Wardrobe::LoadPiece(Kind, Style);
		const FTransform Where = Kind == EWardrobe::Nose ? FootballerStyling::PlaceNose(Look.Nose, CentreOf(Model)) : FTransform::Identity;
		if (UStaticMeshComponent* Piece = Hang(Place, Model, "head", Where))
		{
			UMaterialInstanceDynamic* Paint = FootballLook::Coat(*Piece, "Skin", FootballLook::ECoat::Item);
			Paint->SetVectorParameterValue(TEXT("Colour"), Look.Skin);
			Paint->SetScalarParameterValue(TEXT("Roughness"), SkinRoughness);
		}
	}
	DrawFace(Face);
	SpreadCover();
}

void UFootballerAvatar::WearClothes(const FAppearance& Look)
{
	using namespace FootballLook;

	if (USkeletalMeshComponent* Shirt = PutOn("Shirt", Wardrobe::LoadPart(EWardrobe::Shirt, Look.Shirt)))
	{
		UMaterialInstanceDynamic* Paint = Coat(*Shirt, "Shirt", ECoat::Kit);
		const FWardrobeItem* Pattern = Wardrobe::Find(EWardrobe::Pattern, Look.Pattern);
		Paint->SetVectorParameterValue(TEXT("Colour"), Look.ShirtColour);
		Paint->SetVectorParameterValue(TEXT("Second"), Look.ShirtSecond);
		Paint->SetScalarParameterValue(TEXT("Pattern"), Pattern ? Pattern->Index : 0);
		Paint->SetVectorParameterValue(TEXT("Numbers"), FLinearColor(Look.Number, 1.f, Look.bNumberOnFront ? 1.f : 0.f));
		Paint->SetVectorParameterValue(TEXT("NumberColour"), Look.NumberColour);
		Dye(*Shirt, "Trim", Look.ShirtTrim, ClothRoughness);
		Dye(*Shirt, "Skin", Look.Skin, SkinRoughness);
	}
	if (USkeletalMeshComponent* Shorts = PutOn("Shorts", Wardrobe::LoadPart(EWardrobe::Shorts, Look.Shorts)))
	{
		/** The kit material's number for a stripe down the side. */
		constexpr float SideStripe = 20.f;

		UMaterialInstanceDynamic* Paint = Coat(*Shorts, "Shorts", ECoat::Kit);
		Paint->SetVectorParameterValue(TEXT("Colour"), Look.ShortsColour);
		Paint->SetVectorParameterValue(TEXT("Second"), Look.ShortsStripe);
		Paint->SetScalarParameterValue(TEXT("Pattern"), Look.bShortsStripe ? SideStripe : 0.f);
		Dye(*Shorts, "Skin", Look.Skin, SkinRoughness);
	}
	if (USkeletalMeshComponent* Socks = PutOn("Socks", Wardrobe::LoadPart(EWardrobe::Socks, Look.Socks)))
	{
		Dye(*Socks, "SockL", Look.SockLeft, ClothRoughness);
		Dye(*Socks, "SockR", Look.SockRight, ClothRoughness);
		for (const auto& [Slot, Side] : {TTuple<FName, ESides>("CuffL", ESides::Left), TTuple<FName, ESides>("CuffR", ESides::Right)})
		{
			Dye(*Socks, Slot, Look.SockTrim, ClothRoughness);
			Show(*Socks, Slot, IsWornOn(Look.SocksOn, Side));
		}
		Show(*Socks, "SockL", IsWornOn(Look.SocksOn, ESides::Left));
		Show(*Socks, "SockR", IsWornOn(Look.SocksOn, ESides::Right));
	}
	if (USkeletalMeshComponent* Boots = PutOn("Boots", Wardrobe::LoadPart(EWardrobe::Boots, Look.Boots)))
	{
		constexpr float Shiny = 0.35f;

		Dye(*Boots, "BootL", Look.BootLeft, Shiny);
		Dye(*Boots, "BootR", Look.BootRight, Shiny);
		Dye(*Boots, "Trim", Look.BootTrim, SkinRoughness);
		Dye(*Boots, "Sole", Look.Soles, SkinRoughness);
	}
	if (USkeletalMeshComponent* Knees = PutOn("Knees", Wardrobe::LoadPart(EWardrobe::Knees, Look.Knees)))
	{
		Dye(*Knees, "KneeL", Look.KneeColour, ClothRoughness);
		Dye(*Knees, "KneeR", Look.KneeColour, ClothRoughness);
		Show(*Knees, "KneeL", IsWornOn(Look.KneesOn, ESides::Left));
		Show(*Knees, "KneeR", IsWornOn(Look.KneesOn, ESides::Right));
	}
	if (USkeletalMeshComponent* Gloves = PutOn("Gloves", Look.bGloves ? Wardrobe::LoadPart(TEXT("Gloves")) : nullptr))
	{
		Dye(*Gloves, "Glove", Look.GloveColour, ClothRoughness);
		Dye(*Gloves, "Trim", Look.GloveTrim, ClothRoughness);
	}
	if (USkeletalMeshComponent* Armband = PutOn("Armband", Look.bArmband ? Wardrobe::LoadPart(TEXT("Armband")) : nullptr))
	{
		Dye(*Armband, "Band", Look.ArmbandColour, ClothRoughness);
	}
}

void UFootballerAvatar::WearHair(const FAppearance& Look)
{
	// A hat hides whatever would poke through it, and moves the line with it if it is worn higher or lower.
	bool bHidden = false;
	TOptional<double> CutAt;
	for (const FWornItem& Item : Look.HeadItems)
	{
		const FWardrobeItem* Hat = Wardrobe::Find(EWardrobe::HeadItem, Item.Item);
		bHidden |= Hat && Item.bHideHair;
		if (Hat && Hat->bCoversHair)
		{
			const FTransform Where = FootballerStyling::Place(Item.Fit, false, CentreOf(Wardrobe::LoadPiece(EWardrobe::HeadItem, Item.Item)));
			const double Raised = Where.TransformPosition(FVector(0.0, 0.0, HatLine)).Z - HatLine;
			CutAt = FMath::Min(CutAt.Get(Raised), Raised);
		}
	}

	if (UStaticMeshComponent* Hair = Hang("Hair", bHidden ? nullptr : Wardrobe::LoadPiece(EWardrobe::Hair, Look.Hair), "head", FTransform(FQuat::Identity, FVector::ZeroVector, FVector(Look.bFlipHair ? -1.0 : 1.0, 1.0, 1.0))))
	{
		UMaterialInstanceDynamic* Paint = FootballLook::Coat(*Hair, "Hair", FootballLook::ECoat::Hair);
		Paint->SetVectorParameterValue(TEXT("Colour"), Look.HairColour);
		Paint->SetVectorParameterValue(TEXT("Tips"), Look.HairTips);
		Paint->SetVectorParameterValue(TEXT("Fade"), FLinearColor(Look.bHairFades ? 1.f : 0.f, Look.FadeAt, FMath::Max(Look.FadeSoftness, 0.02f)));
		Paint->SetVectorParameterValue(TEXT("Cut"), FLinearColor(CutAt.IsSet() ? 1.f : 0.f, CutAt.Get(0.0), 0.f));
	}
	UStaticMesh* Whiskers = Wardrobe::LoadPiece(EWardrobe::Beard, Look.Beard, Look.Jaw);
	if (UStaticMeshComponent* Beard = Hang("Beard", Whiskers, "head", FTransform::Identity))
	{
		FootballLook::Coat(*Beard, "Hair", FootballLook::ECoat::Item)->SetVectorParameterValue(TEXT("Colour"), Look.BeardColour);
	}
}

void UFootballerAvatar::WearItems(TConstArrayView<FWornItem> Items, EWardrobe Kind)
{
	// Parts of an item that are always the same colour.
	const TTuple<FName, FLinearColor, bool> Fixed[] = {{"White", FLinearColor(0.93f, 0.93f, 0.95f), false}, {"Black", FLinearColor(0.02f, 0.02f, 0.03f), false}, {"Gold", FLinearColor(1.f, 0.62f, 0.05f), true}};

	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		const FWornItem& Item = Items[Index];
		const FWardrobeItem* Known = Wardrobe::Find(Kind, Item.Item);
		UStaticMesh* Model = Wardrobe::LoadPiece(Kind, Item.Item, Worn.Jaw);
		const FName Place(*FString::Printf(TEXT("Item%d_%d"), static_cast<int32>(Kind), Index));
		UStaticMeshComponent* Piece = Hang(Place, Model, Known ? Known->Bone : NAME_None, FootballerStyling::Place(Item.Fit, Item.bFlip, CentreOf(Model)));
		if (!Piece)
		{
			continue;
		}
		const auto Colour = [Piece](FName Slot, const FLinearColor& With, bool bMetal)
		{
			if (UMaterialInstanceDynamic* Paint = FootballLook::Coat(*Piece, Slot, FootballLook::ECoat::Item))
			{
				Paint->SetVectorParameterValue(TEXT("Colour"), With);
				Paint->SetScalarParameterValue(TEXT("Metallic"), bMetal ? 0.55f : 0.f);
				Paint->SetScalarParameterValue(TEXT("Roughness"), bMetal ? 0.3f : 0.65f);
			}
		};
		Colour("A", Item.First, Known->bShiny);
		Colour("B", Item.Second, false);
		for (const auto& [Slot, With, bMetal] : Fixed)
		{
			Colour(Slot, With, bMetal);
		}
	}
}

USkeletalMeshComponent* UFootballerAvatar::PutOn(FName Place, USkeletalMesh* Model)
{
	TObjectPtr<USkeletalMeshComponent>& Part = Clothes.FindOrAdd(Place);
	if (!Part && Model)
	{
		Part = NewObject<USkeletalMeshComponent>(GetOwner());
		Part->SetupAttachment(this);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		// The head is all the leader has to go by, so give the legs room to be somewhere else.
		Part->SetBoundsScale(2.f);
		Part->RegisterComponent();
		Part->SetLeaderPoseComponent(this);
	}
	if (Part && Part->GetSkeletalMeshAsset() != Model)
	{
		Part->EmptyOverrideMaterials();
		Part->SetSkeletalMesh(Model);
		Part->SetLeaderPoseComponent(this, true);
	}
	return Model ? Part.Get() : nullptr;
}

UStaticMeshComponent* UFootballerAvatar::Hang(FName Place, UStaticMesh* Model, FName Bone, const FTransform& Where)
{
	TObjectPtr<UStaticMeshComponent>& Piece = Pieces.FindOrAdd(Place);
	if (!Piece && Model)
	{
		Piece = NewObject<UStaticMeshComponent>(GetOwner());
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetGenerateOverlapEvents(false);
		Piece->SetMobility(EComponentMobility::Movable);
		Piece->SetupAttachment(this, Bone);
		Piece->RegisterComponent();
	}
	if (Piece && Piece->GetStaticMesh() != Model)
	{
		Piece->EmptyOverrideMaterials();
		Piece->SetStaticMesh(Model);
	}
	if (!Model)
	{
		return nullptr;
	}

	// Models are made in place on a footballer standing with their arms out, so this undoes that bone.
	const FReferenceSkeleton& Bones = GetSkeletalMeshAsset()->GetRefSkeleton();
	const FTransform Made = FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, FMath::Max(0, Bones.FindBoneIndex(Bone)));
	FTransform Held = Where * Made.Inverse();

	// The bone's own stretch would be put on along the wrong axes, because the model does not lie the way the bone does.
	// So take it off again, stretch the model up the body instead, and keep its middle over the same spot on the body.
	const FPhysique Physique = FootballerStyling::Physique(Worn);
	const FVector OnBone = UFootballerAnimInstance::StretchOf(Bones, Bone, Physique);
	if (OnBone != FVector::OneVector)
	{
		const FVector Size = Where.GetScale3D() * FVector(Physique.Build, Physique.Build, Physique.Height);
		const FVector Middle = Held.TransformPosition(CentreOf(Model));
		Held.SetLocation(Middle - Held.GetRotation().RotateVector(Size * CentreOf(Model)) / OnBone);
		Held.SetScale3D(Size / OnBone);
	}
	Piece->AttachToComponent(this, FAttachmentTransformRules::KeepRelativeTransform, Bone);
	Piece->SetRelativeTransform(Held);
	return Piece;
}

void UFootballerAvatar::Cover(UMaterialInterface* Material)
{
	if (Covering != Material)
	{
		Covering = Material;
		SpreadCover();
	}
}

void UFootballerAvatar::SpreadCover()
{
	SetOverlayMaterial(Covering);
	for (USkeletalMeshComponent* Part : GetClothes())
	{
		Part->SetOverlayMaterial(Covering);
	}
	for (UStaticMeshComponent* Piece : GetPieces())
	{
		Piece->SetOverlayMaterial(Covering);
	}
}

TArray<USkeletalMeshComponent*> UFootballerAvatar::GetClothes() const
{
	TArray<USkeletalMeshComponent*> On;
	for (const auto& [Place, Part] : Clothes)
	{
		if (Part && Part->GetSkeletalMeshAsset())
		{
			On.Add(Part);
		}
	}
	return On;
}

TArray<UStaticMeshComponent*> UFootballerAvatar::GetPieces() const
{
	TArray<UStaticMeshComponent*> On;
	for (const auto& [Place, Piece] : Pieces)
	{
		if (Piece && Piece->GetStaticMesh())
		{
			On.Add(Piece);
		}
	}
	return On;
}

void UFootballerAvatar::Play(EAvatarAction NewAction, double Foot)
{
	Previous = NewAction == EAvatarAction::None ? FMove() : Current;
	Current = FMove();
	Current.Action = NewAction;
	Current.Clip = Find(FootballerClips::ForAction(NewAction, Foot));
}

void UFootballerAvatar::FinishAt(double Seconds)
{
	constexpr double SlowestRate = 0.25;
	constexpr double FastestRate = 3.0;

	if (Current.Clip && Seconds > Current.Age)
	{
		Current.Rate = FMath::Clamp((Current.Clip->GetPlayLength() - Current.Time) / (Seconds - Current.Age), SlowestRate, FastestRate);
	}
}

void UFootballerAvatar::Animate(double DeltaTime, const FAvatarMotion& Motion)
{
	if (!Pose)
	{
		return;
	}
	Clock += DeltaTime;
	Pose->Layers.Reset();
	AddRunning(DeltaTime, Motion.LocalVelocity);
	AddStances(DeltaTime, Motion);
	AddMoves(DeltaTime);
	TurnHead(DeltaTime, Motion.LocalBall);
	MakeFaces(DeltaTime, Motion);
	Contort(DeltaTime);
}

void UFootballerAvatar::Tumble(bool bForwards)
{
	SinceTumble = 0.0;
	TumbleSign = bForwards ? -1.0 : 1.0;
}

void UFootballerAvatar::Sway(const FVector& Way, double Seconds)
{
	SinceSway = 0.0;
	SwayTime = FMath::Max(0.1, Seconds);
	SwayWay = Way.GetSafeNormal2D();
}

void UFootballerAvatar::Contort(double DeltaTime)
{
	/** Degrees, and how often they tip one way or the other. Far more than real people, as it has to show on a phone. */
	constexpr double SwayAngle = 38.0;
	constexpr double Sways = 3.0;

	constexpr double JiggleSize = 0.3;
	constexpr double JiggleRate = 26.0;
	constexpr double JiggleFade = 4.5;
	constexpr double TumbleTime = 0.62;

	SinceJiggle += DeltaTime;
	SinceTumble += DeltaTime;
	SinceSway += DeltaTime;

	const double Stretch = JiggleSize * FMath::Sin(SinceJiggle * JiggleRate) * FMath::Exp(-SinceJiggle * JiggleFade);
	SetRelativeScale3D(FVector(1.0 - Stretch * 0.5, 1.0 - Stretch * 0.5, 1.0 + Stretch));

	// Round the middle of the body rather than the feet.
	const double Turned = 360.0 * TumbleSign * FMath::SmoothStep(0.0, TumbleTime, SinceTumble);
	const FQuat Spin = FRotator(Turned, 0.0, 0.0).Quaternion();
	const FVector Feet(0.0, 0.0, -UJustFootballSettings::Get().Footballer.BodyHeight * 0.5);

	// Swaying is about the feet, which stay on the ground.
	const double Swayed = FMath::Min(1.0, SinceSway / SwayTime);
	const double Tipped = SwayAngle * FMath::Sin(Swayed * UE_DOUBLE_PI * Sways) * (1.0 - Swayed);
	const FVector Way = GetOwner() ? GetOwner()->GetActorRotation().UnrotateVector(SwayWay) : SwayWay;
	const FQuat Lean(FVector::CrossProduct(FVector::UpVector, Way), FMath::DegreesToRadians(Tipped));
	SetRelativeLocationAndRotation(Feet + Lean.RotateVector(Spin.RotateVector(Feet) - Feet), Lean * Spin * Upright.Quaternion());
}

const UAnimSequence* UFootballerAvatar::Find(FName Clip) const
{
	const TObjectPtr<UAnimSequence>* Found = Clips.Find(Clip);
	return Found ? Found->Get() : nullptr;
}

void UFootballerAvatar::Lay(FName Clip, double Time, double Weight, bool bUpperBodyOnly)
{
	const UAnimSequence* Sequence = Find(Clip);
	if (Sequence && Weight > UE_KINDA_SMALL_NUMBER)
	{
		Pose->Layers.Add({Sequence, Time, FMath::Min(Weight, 1.0), bUpperBodyOnly});
	}
}

void UFootballerAvatar::LayStance(FName Clip, double Weight)
{
	if (const UAnimSequence* Sequence = Find(Clip))
	{
		const double Time = FMath::Fmod(Clock, static_cast<double>(Sequence->GetPlayLength()));
		Lay(Clip, Time, Weight, true);
		Lay(Clip, Time, Weight * Standing);
	}
}

void UFootballerAvatar::AddRunning(double DeltaTime, const FVector& LocalVelocity)
{
	constexpr double TurnRate = 14.0;

	Velocity = FMath::VInterpTo(Velocity, FVector(LocalVelocity.X, LocalVelocity.Y, 0.0), DeltaTime, TurnRate);
	Standing = 1.0 - FMath::SmoothStep(MovingSpeed * 0.3, MovingSpeed, Velocity.Size());

	const FGaitBlend Mix = Gait::Blend(Velocity);
	Stride = FMath::Frac(Stride + Mix.Cadence * DeltaTime);

	const double IdleLength = Find("Idle") ? Find("Idle")->GetPlayLength() : 1.0;
	Lay("Idle", FMath::Fmod(Clock, IdleLength), 1.0);

	// Each layer covers what is beneath it, so a share of the whole becomes a share of what has been laid so far.
	double Laid = Mix.Idle;
	const auto Step = [this, &Laid](FName Clip, double Share)
	{
		Laid += Share;
		if (const UAnimSequence* Sequence = Find(Clip))
		{
			Lay(Clip, Stride * Sequence->GetPlayLength(), Laid > 0.0 ? Share / Laid : 0.0);
		}
	};
	Step("Walk_Fwd", Mix.Walk * Mix.Forward);
	Step("Walk_Bwd", Mix.Walk * Mix.Back);
	Step("Walk_Left", Mix.Walk * Mix.Left);
	Step("Walk_Right", Mix.Walk * Mix.Right);
	Step("Jog_Fwd", Mix.Jog * Mix.Forward);
	Step("Sprint", Mix.Sprint * Mix.Forward);
	Step("Jog_Bwd", (Mix.Jog + Mix.Sprint) * Mix.Back);
	Step("Jog_Left", (Mix.Jog + Mix.Sprint) * Mix.Left);
	Step("Jog_Right", (Mix.Jog + Mix.Sprint) * Mix.Right);
}

void UFootballerAvatar::AddStances(double DeltaTime, const FAvatarMotion& Motion)
{
	constexpr double BodyRate = 14.0;
	constexpr double SwingRate = 18.0;

	/** Rising this fast is all "rise", falling this fast is all "fall". */
	constexpr double RisingSpeed = 250.0;

	Ease(Crouch, Motion.bCrouched ? 1.0 : 0.0, DeltaTime, BodyRate);
	Ease(InAir, Motion.bAirborne ? 1.0 : 0.0, DeltaTime, SwingRate);
	Ease(Coil, Motion.JumpCharge.IsSet() ? 0.35 + 0.65 * *Motion.JumpCharge : 0.0, DeltaTime, SwingRate);
	Ease(WindUp, Motion.StrikeCharge.IsSet() ? 0.4 + 0.6 * *Motion.StrikeCharge : 0.0, DeltaTime, SwingRate);
	if (Motion.StrikeCharge.IsSet())
	{
		StrikeFoot = WindUp < 0.1 ? Motion.Foot : StrikeFoot;
		bOverhead = Motion.bAirborne && Motion.bBackToAim;
	}
	SinceLanding = bWasAirborne && !Motion.bAirborne ? 0.0 : SinceLanding + DeltaTime;
	bWasAirborne = Motion.bAirborne;

	LayStance("Guard", Crouch);
	if (const UAnimSequence* Landing = Find("Land"); Landing && SinceLanding < Landing->GetPlayLength())
	{
		const double Fade = 1.0 - FMath::SmoothStep(0.5, 1.0, SinceLanding / Landing->GetPlayLength());
		Lay("Land", SinceLanding, Fade * FMath::Lerp(0.35, 1.0, Standing));
	}
	LayStance("JumpCharge", Coil);

	const double Rising = FMath::SmoothStep(-RisingSpeed, RisingSpeed, Motion.LocalVelocity.Z);
	Lay("Fall", FMath::Fmod(Clock, 0.5), InAir);
	Lay("Rise", FMath::Fmod(Clock, 1.0), InAir * Rising);

	const bool bLeft = StrikeFoot == DribbleFoot::Left;
	if (bOverhead)
	{
		Lay(bLeft ? "Overhead_L" : "Overhead_R", FMath::Fmod(Clock, 1.0), WindUp);
	}
	else
	{
		LayStance(bLeft ? "WindUp_L" : "WindUp_R", WindUp);
	}
}

void UFootballerAvatar::AddMoves(double DeltaTime)
{
	/** Quick enough that the boot is through the ball as it leaves. */
	constexpr double FadeIn = 0.04;
	constexpr double FadeOut = 0.14;
	constexpr double RunOnAfter = 0.24;

	if (Previous.Clip)
	{
		Previous.Time += DeltaTime;
		Previous.Weight -= DeltaTime / FadeOut;
		if (Previous.Weight <= 0.0)
		{
			Previous = FMove();
		}
		else
		{
			Pose->Layers.Add({Previous.Clip, FMath::Min(Previous.Time, static_cast<double>(Previous.Clip->GetPlayLength())), Previous.Weight});
		}
	}

	if (!Current.Clip)
	{
		return;
	}
	Current.Age += DeltaTime;
	Current.Time += DeltaTime * Current.Rate;
	Current.Weight = FMath::Min(1.0, Current.Weight + DeltaTime / FadeIn);
	Pose->Layers.Add({Current.Clip, FMath::Min(Current.Time, static_cast<double>(Current.Clip->GetPlayLength())), Current.Weight});

	const bool bRunOn = CanRunOutOf(Current.Action) && Standing < 0.5;
	if (Current.Time >= (bRunOn ? RunOnAfter : Current.Clip->GetPlayLength() - FadeOut))
	{
		Previous = Current;
		Current = FMove();
	}
}

void UFootballerAvatar::TurnHead(double DeltaTime, const FVector& LocalBall)
{
	constexpr double LookRate = 10.0;

	// Moves have their own idea of where the head goes.
	const bool bFree = !Current.Clip || CanRunOutOf(Current.Action);
	Gaze = FMath::RInterpTo(Gaze, bFree ? Gait::LookAt(LocalBall) * (1.0 - InAir * WindUp) : FRotator::ZeroRotator, DeltaTime, LookRate);

	const FQuat Turned = GetRelativeRotation().Quaternion();
	Pose->Look = Turned.Inverse() * Gaze.Quaternion() * Turned;
}

void UFootballerAvatar::MakeFaces(double DeltaTime, const FAvatarMotion& Motion)
{
	constexpr double BlinkTime = 0.13;
	constexpr double FaceRate = 16.0;

	const bool bHappy = Current.Action == EAvatarAction::Celebrate;
	const bool bSad = Current.Action == EAvatarAction::Despair || Current.Action == EAvatarAction::Stumble;
	const bool bStraining = Current.Action == EAvatarAction::Dive || Current.Action == EAvatarAction::BicycleKick;
	const double Effort = FMath::Max(Motion.StrikeCharge.Get(0.0), Motion.JumpCharge.Get(0.0));

	Ease(Face.Happy, bHappy ? 1.0 : 0.0, DeltaTime, FaceRate);
	Ease(Face.Sad, bSad ? 1.0 : 0.0, DeltaTime, FaceRate);
	Ease(Face.Strain, bStraining ? 1.0 : 0.0, DeltaTime, FaceRate);
	Ease(Face.Focus, bHappy || bSad ? 0.0 : Effort, DeltaTime, FaceRate);
	if (Clock > NextBlink + BlinkTime)
	{
		NextBlink = Clock + FMath::FRandRange(1.5, 4.5);
	}
	Face.bBlinking = Clock > NextBlink;
	DrawFace(Face);
}

void UFootballerAvatar::DrawFace(const FExpression& Expression)
{
	UMaterialInstanceDynamic* Paint = FootballLook::Coat(*this, "Head", FootballLook::ECoat::Face);
	if (!Paint)
	{
		return;
	}
	const FFaceDrawing Drawn = FootballerStyling::Face(Worn, Expression);
	Paint->SetVectorParameterValue(TEXT("Colour"), Worn.Skin);
	Paint->SetVectorParameterValue(TEXT("EyePlace"), Placed(Drawn.Eyes));
	Paint->SetVectorParameterValue(TEXT("EyeSize"), Sized(Drawn.Eyes));
	Paint->SetVectorParameterValue(TEXT("EyeInk"), Worn.Eyes.Colour);
	Paint->SetVectorParameterValue(TEXT("EyeIris"), Worn.Eyes.Second);
	Paint->SetVectorParameterValue(TEXT("BrowPlace"), Placed(Drawn.Brows));
	Paint->SetVectorParameterValue(TEXT("BrowSize"), Sized(Drawn.Brows));
	Paint->SetVectorParameterValue(TEXT("BrowInk"), Worn.Brows.Colour);
	Paint->SetVectorParameterValue(TEXT("MouthPlace"), Placed(Drawn.Mouth));
	Paint->SetVectorParameterValue(TEXT("MouthSize"), Sized(Drawn.Mouth));
	Paint->SetVectorParameterValue(TEXT("MouthInk"), Worn.Mouth.Colour);
	Paint->SetVectorParameterValue(TEXT("MouthInside"), Worn.Mouth.Second);
	Paint->SetVectorParameterValue(TEXT("CheekPlace"), Placed(Drawn.Cheeks));
	Paint->SetVectorParameterValue(TEXT("CheekSize"), Sized(Drawn.Cheeks));
	Paint->SetVectorParameterValue(TEXT("CheekColour"), Worn.Cheeks.Colour);
}
