// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "EchoTypes.h"
#include "EchoVisuals.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMeshComponent;

namespace EchoVisual
{
	FLinearColor FeedbackColor(EEchoFeedback State);

	/** A glowing material from the override, or from the shared glow material. */
	UMaterialInstanceDynamic* MakeGlow(UObject* Outer, UMaterialInterface* Override, const FLinearColor& Color, float Intensity, float Fade);

	/**
	 * Returns dynamic materials of a mesh that can glow, creating them once. A material with an EmissiveStrength
	 * parameter is kept as it is. A white-box material is swapped for the shared surface, keeping its colour.
	 * Any other material is left alone and returns nothing, so an artist's look is never replaced.
	 */
	void GetSurfaceMaterials(UStaticMeshComponent* Mesh, TArray<UMaterialInstanceDynamic*>& OutMaterials);

	/** Adds all static meshes of the given actors to OutMaterials. */
	void GetSurfaceMaterials(const TArray<TObjectPtr<AActor>>& Actors, TArray<UMaterialInstanceDynamic*>& OutMaterials);

	void SetEmissive(UMaterialInstanceDynamic* Material, const FLinearColor& Color, float Strength);

	/** Limits the glow to world heights above MinZ, fading in over Soft centimetres. */
	void SetEmissiveMask(UMaterialInstanceDynamic* Material, float MinZ, float Soft);
}

/** Glows a set of scene meshes to show a feedback state, with optional breathing, flashes and a boost while the player is near. */
UCLASS(ClassGroup=(Echo))
class THAT_API UEchoFeedbackComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEchoFeedbackComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void AddActors(const TArray<TObjectPtr<AActor>>& Actors);
	void AddMesh(UStaticMeshComponent* Mesh);

	/** Applies to the meshes added so far. */
	void SetHeightMask(float MinZ, float Soft);

	void SetFeedback(EEchoFeedback State, bool bBreathe = false);

	/** Shows another state for a moment, then returns to the current one. */
	void Flash(EEchoFeedback State, float Seconds);

	void SetPlayerNear(bool bNear) { bPlayerNear = bNear; }

	/** Strength of the glow; trees use a lower value so the whole picture does not over-brighten. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo")
	float GlowStrength = 2.0f;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	EEchoFeedback Current = EEchoFeedback::Off;
	EEchoFeedback FlashState = EEchoFeedback::Off;
	float FlashRemaining = 0.0f;
	bool bBreathing = false;
	bool bPlayerNear = false;
	float DisplayedStrength = 0.0f;
	FLinearColor DisplayedColor = FLinearColor::Black;
};

/** Beads of light travelling along world-space lines, used for the wind and water routes. Each line can be switched on and off. */
UCLASS(ClassGroup=(Echo))
class THAT_API UEchoFlowComponent : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:
	UEchoFlowComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void SetSegments(const TArray<FEchoPolyline>& InSegments, const FLinearColor& Color);

	/** A segment that turns on grows along its line; one that turns off disappears at once. */
	void SetSegmentVisible(int32 Index, bool bShow);

	/** Shows the first Count segments and hides the rest. */
	void SetVisibleCount(int32 Count);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(Units="cm"))
	float BeadSpacing = 70.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(Units="cm"))
	float BeadSize = 13.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(Units="cm/s"))
	float BeadSpeed = 120.0f;

	/** How fast a newly visible segment grows along its line. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Echo", meta=(Units="cm/s"))
	float GrowSpeed = 900.0f;

private:
	struct FSegment
	{
		TArray<FVector> Points;
		TArray<float> Distances;
		float Length = 0.0f;
		int32 FirstBead = 0;
		int32 BeadCount = 0;
		float Revealed = 0.0f;
		bool bVisible = false;

		FVector Sample(float Distance) const;
	};

	TArray<FSegment> Segments;
	TArray<FTransform> BeadTransforms;
	float Phase = 0.0f;
};
