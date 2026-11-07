// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EchoArtSettings.generated.h"

class UMaterialInterface;
class UNiagaraSystem;
class UStaticMesh;
class UStaticMeshComponent;

/** One replaceable look: leave Mesh or Material empty to keep the current placeholder. */
USTRUCT(BlueprintType)
struct THAT_API FEchoArtPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art")
	TObjectPtr<UMaterialInterface> Material;

	/** Parts the game fits to a size itself treat this as a multiplier on that size. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art")
	FVector Scale = FVector::OneVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art", meta=(Units="cm"))
	FVector Offset = FVector::ZeroVector;
};

/**
 * The single entry point for art: every look the game code creates by itself is listed here.
 * Models already placed in the level are replaced on the level actors instead.
 * Lives at /Game/LEVEL/Echo/DA_EchoArt. Changes show when the level reloads or the game starts.
 */
UCLASS(BlueprintType)
class THAT_API UEchoArtSettings : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UEchoArtSettings();

	/** The project's asset, or the built-in defaults if it is missing. */
	static const UEchoArtSettings& Get();

	/** Sets the part's mesh and material, and its scale and offset when bPlace is true. */
	static void Apply(UStaticMeshComponent* Component, const FEchoArtPart& Part, bool bPlace = true);

	// ---- Bell tower. The tower model is fitted to the height set on the tower actor.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 钟楼", meta=(DisplayName="钟楼模型"))
	FEchoArtPart Tower;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 钟楼", meta=(DisplayName="钟环"))
	FEchoArtPart TowerRing;

	/** One per voice in order: base, wind, wood, water. Empty keeps the ring's own material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 钟楼", meta=(DisplayName="各声部钟环材质"))
	TArray<TObjectPtr<UMaterialInterface>> RingMaterials;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 钟楼", meta=(DisplayName="风交付槽"))
	FEchoArtPart SlotWind;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 钟楼", meta=(DisplayName="木交付槽"))
	FEchoArtPart SlotWood;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 钟楼", meta=(DisplayName="水交付槽"))
	FEchoArtPart SlotWater;

	// ---- Water court.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 镜水院", meta=(DisplayName="共鸣柱"))
	FEchoArtPart Pillar;

	/** Fitted to each curtain's radius and height. Collision stays a plain cylinder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 镜水院", meta=(DisplayName="水幕"))
	FEchoArtPart WaterCurtain;

	/** Fitted to each float's radius, with its top on the walking surface. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 镜水院", meta=(DisplayName="荷叶浮台"))
	FEchoArtPart LotusFloat;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 镜水院", meta=(DisplayName="荷叶浮台颜色（未指定材质时）"))
	FLinearColor LotusColor = FLinearColor(0.3f, 0.52f, 0.3f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 镜水院", meta=(DisplayName="水幕颜色（未指定材质时）"))
	FLinearColor CurtainColor = FLinearColor(0.45f, 0.75f, 0.9f);

	// ---- Wood court art slots.
	/** Applied to the central ground. Its scalar parameter Progress runs from 0 to 1 with the order. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 落叶院", meta=(DisplayName="中央地面花纹材质"))
	TObjectPtr<UMaterialInterface> GroundPattern;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 落叶院", meta=(DisplayName="触树时的落叶粒子"))
	TObjectPtr<UNiagaraSystem> TreeTouchEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 落叶院", meta=(DisplayName="完成时的落叶汇聚粒子"))
	TObjectPtr<UNiagaraSystem> GatherEffect;

	// ---- Echoes and teaching marker.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 残响", meta=(DisplayName="可领取的残响"))
	FEchoArtPart EchoOrb;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 残响", meta=(DisplayName="残响脚下的波纹"))
	FEchoArtPart EchoRipple;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 残响", meta=(DisplayName="携带中的残响"))
	FEchoArtPart CarriedOrb;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 残响", meta=(DisplayName="第一次聆听的标记"))
	FEchoArtPart TutorialMarker;

	// ---- Effects made of beads and rings.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 特效", meta=(DisplayName="气流和水流的光珠"))
	FEchoArtPart FlowBead;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 特效", meta=(DisplayName="回钟楼引导的光珠"))
	FEchoArtPart GuideBead;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 特效", meta=(DisplayName="聆听波纹"))
	FEchoArtPart ListenRing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 特效", meta=(DisplayName="气流和水流颜色"))
	FLinearColor FlowColor = FLinearColor(1.0f, 0.75f, 0.25f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 特效", meta=(DisplayName="引导颜色一"))
	FLinearColor GuideColorA = FLinearColor(1.0f, 0.78f, 0.3f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 特效", meta=(DisplayName="引导颜色二"))
	FLinearColor GuideColorB = FLinearColor(0.7f, 0.35f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 特效", meta=(DisplayName="聆听波纹颜色"))
	FLinearColor RippleColor = FLinearColor(0.45f, 0.72f, 0.82f);

	/** Order: wind court petals, wood court leaves, water court fireflies, terrace pollen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 特效", meta=(DisplayName="飘落特效颜色"))
	TArray<FLinearColor> DriftColors = {FLinearColor(1.0f, 0.5f, 0.6f), FLinearColor(1.0f, 0.75f, 0.35f), FLinearColor(1.0f, 0.85f, 0.45f), FLinearColor(1.0f, 0.97f, 0.9f)};

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 特效", meta=(DisplayName="飘落特效的模型"))
	FEchoArtPart DriftBead;

	// ---- Colours of machine states and voices.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 状态颜色", meta=(DisplayName="未激活"))
	FLinearColor ColorInactive = FLinearColor(0.55f, 0.6f, 0.7f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 状态颜色", meta=(DisplayName="可操作"))
	FLinearColor ColorAvailable = FLinearColor(0.25f, 0.6f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 状态颜色", meta=(DisplayName="操作中或提示"))
	FLinearColor ColorSelected = FLinearColor(1.0f, 0.72f, 0.2f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 状态颜色", meta=(DisplayName="正确"))
	FLinearColor ColorCorrect = FLinearColor(0.15f, 1.0f, 0.7f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 状态颜色", meta=(DisplayName="错误"))
	FLinearColor ColorError = FLinearColor(0.75f, 0.05f, 0.12f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 状态颜色", meta=(DisplayName="残响"))
	FLinearColor ColorEcho = FLinearColor(0.7f, 0.3f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 状态颜色", meta=(DisplayName="基础声部"))
	FLinearColor VoiceBase = FLinearColor(1.0f, 0.93f, 0.8f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 状态颜色", meta=(DisplayName="风声部"))
	FLinearColor VoiceWind = FLinearColor(1.0f, 0.75f, 0.3f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 状态颜色", meta=(DisplayName="木声部"))
	FLinearColor VoiceWood = FLinearColor(0.35f, 0.9f, 0.55f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 状态颜色", meta=(DisplayName="水声部"))
	FLinearColor VoiceWater = FLinearColor(0.35f, 0.65f, 1.0f);
};
