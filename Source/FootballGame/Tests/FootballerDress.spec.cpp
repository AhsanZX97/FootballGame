#include "Components/StaticMeshComponent.h"
#include "Core/FootballLook.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Locker/Appearance.h"
#include "Locker/Wardrobe.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Player/FootballerAvatar.h"
#include "Player/FootballerStyling.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFootballerStylingSpec, "JustFootball.FootballerStyling",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	const FAppearance Home = Looks::Default(EFootballTeam::Home);
	const FVector Hat = FVector(3.0, 1.0, 140.0);
END_DEFINE_SPEC(FFootballerStylingSpec)

void FFootballerStylingSpec::Define()
{
	It("leaves a model where it was made until a slider is moved", [this]()
	{
		TestTrue("in place", FootballerStyling::Place(FItemFit(), false, Hat).Equals(FTransform::Identity));
		TestTrue("nose too", FootballerStyling::PlaceNose(FFacePart(), Hat).Equals(FTransform::Identity));
	});

	It("flips a model over to the other side of the body", [this]()
	{
		const FTransform Flipped = FootballerStyling::Place(FItemFit(), true, Hat);
		TestTrue("mirrored", Flipped.TransformPosition(FVector(7.0, 2.0, 130.0)).Equals(FVector(-7.0, 2.0, 130.0), 1e-3));
	});

	It("turns and stretches a model about its own middle", [this]()
	{
		FItemFit Fit;
		Fit.Turn = 0.5f;
		Fit.Tilt = -0.3f;
		Fit.Size = 1.f;
		const FTransform Turned = FootballerStyling::Place(Fit, false, Hat);
		TestTrue("the middle stays put", Turned.TransformPosition(Hat).Equals(Hat, 1e-3));
		TestTrue("and it is bigger", FVector::Dist(Turned.TransformPosition(Hat + FVector(10.0, 0.0, 0.0)), Hat) > 15.0);
	});

	It("moves a model the way the slider says", [this]()
	{
		FItemFit Fit;
		Fit.Up = 0.5f;
		TestTrue("up", FootballerStyling::Place(Fit, false, Hat).TransformPosition(Hat).Z > Hat.Z + 5.0);
	});

	It("draws nothing for a part of the face that is left off", [this]()
	{
		FAppearance Look = Home;
		Look.Brows.Style = NAME_None;
		const FFaceDrawing Drawn = FootballerStyling::Face(Look, FExpression());
		TestFalse("no brows", Drawn.Brows.bShown);
		TestTrue("but eyes", Drawn.Eyes.bShown);
	});

	It("shows what the player feels, on top of the face they chose", [this]()
	{
		FAppearance Look = Home;
		Look.Mouth.Fit.Up = 0.4f;
		const FFaceDrawing Calm = FootballerStyling::Face(Look, FExpression());

		FExpression Expression;
		Expression.Happy = 1.0;
		const FFaceDrawing Happy = FootballerStyling::Face(Look, Expression);
		TestNotEqual("mouth", Happy.Mouth.Cell, Calm.Mouth.Cell);
		TestEqual("still where they put it", Happy.Mouth.Height, Calm.Mouth.Height);

		Expression = FExpression();
		Expression.bBlinking = true;
		TestTrue("blinks", FootballerStyling::Face(Look, Expression).Eyes.Size.Y < Calm.Eyes.Size.Y * 0.3);

		Expression = FExpression();
		Expression.Focus = 1.0;
		TestTrue("frowns with the outer ends of the brows up", FootballerStyling::Face(Look, Expression).Brows.Tilt > Calm.Brows.Tilt);
	});
}

BEGIN_DEFINE_SPEC(FFootballerDressSpec, "JustFootball.FootballerDress",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	const FAppearance Home = Looks::Default(EFootballTeam::Home);
	UWorld* World = nullptr;
	UFootballerAvatar* Avatar = nullptr;

	double HeightOf(FName Bone)
	{
		Avatar->Animate(0.0, FAvatarMotion());
		Avatar->TickAnimation(0.f, false);
		Avatar->RefreshBoneTransforms();
		return Avatar->GetBoneLocation(Bone).Z;
	}

	/** Every part of every model has to have been given a colour, or it shows up grey. */
	void TestPainted(const UMeshComponent& Mesh, const FString& Name)
	{
		for (const FName Slot : Mesh.GetMaterialSlotNames())
		{
			TestNotNull(FString::Printf(TEXT("%s, %s is painted"), *Name, *Slot.ToString()), Cast<UMaterialInstanceDynamic>(Mesh.GetMaterial(Mesh.GetMaterialIndex(Slot))));
		}
	}
END_DEFINE_SPEC(FFootballerDressSpec)

void FFootballerDressSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		World->InitializeActorsForPlay(FURL());

		AActor* Actor = World->SpawnActor<AActor>();
		Avatar = NewObject<UFootballerAvatar>(Actor);
		Actor->SetRootComponent(Avatar);
		Avatar->RegisterComponent();
		Avatar->Build(Home);
	});
	AfterEach([this]()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World = nullptr;
		Avatar = nullptr;
	});

	It("puts on and paints everything in the wardrobe", [this]()
	{
		for (int32 Index = 0; Index < 20; ++Index)
		{
			const auto Pick = [Index](EWardrobe Kind) { const TConstArrayView<FWardrobeItem> Items = Wardrobe::Items(Kind); return Items[Index % Items.Num()].Id; };
			FAppearance Look = Home;
			Look.Ears = Pick(EWardrobe::Ears);
			Look.Nose.Style = Pick(EWardrobe::Nose);
			Look.Hair = Pick(EWardrobe::Hair);
			Look.Beard = Pick(EWardrobe::Beard);
			Look.HeadItems[0].Item = Pick(EWardrobe::HeadItem);
			Look.FaceItems[1].Item = Pick(EWardrobe::FaceItem);
			Look.BodyItems[2].Item = Pick(EWardrobe::BodyItem);
			Look.Shirt = Pick(EWardrobe::Shirt);
			Look.Shorts = Pick(EWardrobe::Shorts);
			Look.Socks = Pick(EWardrobe::Socks);
			Look.Boots = Pick(EWardrobe::Boots);
			Look.Knees = Pick(EWardrobe::Knees);
			Look.bGloves = Look.bArmband = true;
			Avatar->Wear(Look);

			TestEqual("clothes", Avatar->GetClothes().Num(), 7);
			TestEqual("pieces", Avatar->GetPieces().Num(), 7);
			TestPainted(*Avatar, TEXT("head"));
			for (const USkeletalMeshComponent* Part : Avatar->GetClothes())
			{
				TestPainted(*Part, Part->GetSkeletalMeshAsset()->GetName());
				TestTrue("bends with the head", Part->LeaderPoseComponent == Avatar);
			}
			for (const UStaticMeshComponent* Piece : Avatar->GetPieces())
			{
				TestPainted(*Piece, Piece->GetStaticMesh()->GetName());
				TestTrue("hangs from a bone it has", Avatar->GetBoneIndex(Piece->GetAttachSocketName()) != INDEX_NONE);
			}
		}
	});

	It("takes everything off that can be", [this]()
	{
		FAppearance Bare = Home;
		Bare.Hair = Bare.Ears = Bare.Nose.Style = Bare.Socks = NAME_None;
		Avatar->Wear(Bare);
		TestEqual("pieces", Avatar->GetPieces().Num(), 0);
		TestEqual("shirt, shorts and boots", Avatar->GetClothes().Num(), 3);
	});

	It("takes the hair off for a hat that hides it", [this]()
	{
		FAppearance Look = Home;
		const int32 Before = Avatar->GetPieces().Num();
		Look.HeadItems[0].Item = "Crown";
		Look.HeadItems[0].bHideHair = true;
		Avatar->Wear(Look);
		TestEqual("a hat instead of hair", Avatar->GetPieces().Num(), Before);
	});

	It("covers whatever is put on later too", [this]()
	{
		UMaterialInterface* Glow = FootballLook::Rim();
		Avatar->Cover(Glow);
		FAppearance Look = Home;
		Look.HeadItems[0].Item = "Crown";
		Avatar->Wear(Look);
		for (const UStaticMeshComponent* Piece : Avatar->GetPieces())
		{
			TestTrue("covered", Piece->GetOverlayMaterial() == Glow);
		}
		Avatar->Cover(nullptr);
		TestNull("uncovered", Avatar->GetClothes()[0]->GetOverlayMaterial());
	});

	It("stretches what is on the body along with it", [this]()
	{
		constexpr double Slack = 1.0;

		for (const FWardrobeItem& Item : Wardrobe::Items(EWardrobe::BodyItem))
		{
			const UStaticMesh* Model = Wardrobe::LoadPiece(EWardrobe::BodyItem, Item.Id);

			/** From the bone to the top left corner of the model. */
			const auto Reach = [this, &Item, Model](const FAppearance& Look)
			{
				Avatar->Wear(Look);
				HeightOf(Item.Bone);
				Avatar->UpdateChildTransforms();
				for (const UStaticMeshComponent* Piece : Avatar->GetPieces())
				{
					if (Piece->GetStaticMesh() == Model)
					{
						return Piece->GetComponentTransform().TransformPosition(Model->GetBounds().Origin + FVector(Model->GetBounds().BoxExtent.X, 0.0, Model->GetBounds().BoxExtent.Z)) - Avatar->GetBoneLocation(Item.Bone);
					}
				}
				return FVector::ZeroVector;
			};
			FAppearance Look = Home;
			Looks::PutOn(Look.BodyItems[0], EWardrobe::BodyItem, Item.Id);
			const FVector Usual = Reach(Look);
			for (const float Way : {1.f, -1.f})
			{
				Look.Height = Way;
				Look.Build = -Way;
				const FPhysique Body = FootballerStyling::Physique(Look);
				const FVector Now = Reach(Look);
				TestNearlyEqual(FString::Printf(TEXT("%s, height"), *Item.Id.ToString()), Now.Z, Usual.Z * Body.Height, Slack);
				TestNearlyEqual(FString::Printf(TEXT("%s, across"), *Item.Id.ToString()), Now.Size2D(), Usual.Size2D() * Body.Build, Slack);
			}
		}
	});

	It("grows from the ground up", [this]()
	{
		const double Head = HeightOf("head");
		const double Ankle = HeightOf("foot_l");
		for (const float Taller : {1.f, -1.f})
		{
			FAppearance Look = Home;
			Look.Height = Taller;
			Avatar->Wear(Look);
			const double Grown = HeightOf("head") - Head;
			TestTrue(FString::Printf(TEXT("the head moves %.1f cm"), Grown), Grown * Taller > 6.0 && Grown * Taller < 20.0);
			TestNearlyEqual("the ankle does not", HeightOf("foot_l"), Ankle, 1.0);
			TestTrue("the head stays the same size", Avatar->GetBoneTransform("head").GetScale3D().Equals(FVector::OneVector, 0.01));
		}
	});
}

#endif
