#pragma once

#include "CoreMinimal.h"
#include "UI/CVRScreens.h"
#include "CVRHackWidget.generated.h"

class UTextBlock;
class UProgressBar;

/**
 * Minijuego de hackeo (fase "Hack" de los atracos): teclear una secuencia de 6 dígitos antes de
 * que acabe el tiempo. Un fallo reinicia el progreso y resta 2 s. Al terminar avisa al servidor.
 */
UCLASS()
class COPSVSROBBERS_API UCVRHackWidget : public UCVRScreenWidget
{
	GENERATED_BODY()

public:
	void Setup(AActor* InTarget, float InTimeLimit);

protected:
	virtual FText GetTitle() const override;
	virtual void Populate(UVerticalBox* InBody) override;
	virtual bool ShowsHeaderMoney() const override { return false; }
	virtual bool ShowsBackButton() const override { return false; }
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void Finish(bool bSuccess);
	FText SequenceText() const;

	TWeakObjectPtr<AActor> Target;
	TArray<int32> Sequence;
	int32 Progress = 0;
	float TimeLimit = 30.f;
	float TimeLeft = 30.f;
	bool bDone = false;

	UPROPERTY() TObjectPtr<UTextBlock> SequenceLabel;
	UPROPERTY() TObjectPtr<UTextBlock> InfoLabel;
	UPROPERTY() TObjectPtr<UProgressBar> TimeBar;
};
