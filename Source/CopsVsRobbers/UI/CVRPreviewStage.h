#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/CVRTypes.h"
#include "CVRPreviewStage.generated.h"

class USceneCaptureComponent2D;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class UPointLightComponent;
class UTextureRenderTarget2D;

/**
 * Escenario de vista previa 3D para la tienda y el garaje: muestra el artículo girando y lo
 * captura en una textura que la interfaz dibuja. Solo existe en el cliente local (no se replica).
 */
UCLASS(NotPlaceable)
class COPSVSROBBERS_API ACVRPreviewStage : public AActor
{
	GENERATED_BODY()

public:
	ACVRPreviewStage();
	virtual void Tick(float DeltaSeconds) override;

	static ACVRPreviewStage* SpawnFor(UWorld* World);
	/** Devuelve false si el artículo no tiene modelo que mostrar. */
	bool ShowItem(const FCVRShopItem* Item);
	void SetPaint(const FLinearColor* Body, const FLinearColor* Rims);
	UTextureRenderTarget2D* GetRenderTarget() const { return RenderTarget; }

private:
	void Frame(UPrimitiveComponent* Comp);

	UPROPERTY() TObjectPtr<USceneComponent> Pivot;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> StaticMesh;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> SkeletalMesh;
	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Capture;
	UPROPERTY() TObjectPtr<UPointLightComponent> KeyLight;
	UPROPERTY() TObjectPtr<UPointLightComponent> FillLight;
	UPROPERTY() TObjectPtr<UTextureRenderTarget2D> RenderTarget;
};
