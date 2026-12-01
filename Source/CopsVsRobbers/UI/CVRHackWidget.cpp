#include "UI/CVRHackWidget.h"
#include "UI/CVRUIKit.h"
#include "Characters/CVRCharacter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

#define LOCTEXT_NAMESPACE "CVRHack"

void UCVRHackWidget::Setup(AActor* InTarget, float InTimeLimit)
{
	Target = InTarget;
	TimeLimit = TimeLeft = FMath::Max(InTimeLimit, 5.f);
	Sequence.Reset();
	for (int32 i = 0; i < 6; ++i) Sequence.Add(FMath::RandRange(1, 9));
	Progress = 0;
}

FText UCVRHackWidget::GetTitle() const
{
	return LOCTEXT("Title", "HACKEO EN CURSO");
}

FText UCVRHackWidget::SequenceText() const
{
	FString S;
	for (int32 i = 0; i < Sequence.Num(); ++i)
	{
		S += i < Progress ? TEXT("· ") : FString::Printf(TEXT("%d "), Sequence[i]);
	}
	return FText::FromString(S);
}

void UCVRHackWidget::Populate(UVerticalBox* InBody)
{
	CVRUI::Add(InBody, CVRUI::Text(WidgetTree, LOCTEXT("Help", "Teclea los números en orden (fila superior o teclado numérico). Un error reinicia la secuencia y cuesta 2 segundos. Esc para abandonar."), 18, CVRUI::Color::TextDim), 24.f);
	SequenceLabel = CVRUI::Text(WidgetTree, SequenceText(), 72, CVRUI::Color::Accent, true);
	SequenceLabel->SetAutoWrapText(false);
	CVRUI::Add(InBody, SequenceLabel, 24.f);
	TimeBar = CVRUI::Bar(WidgetTree, 1.f, CVRUI::Color::Good);
	USizeBox* BarBox = WidgetTree->ConstructWidget<USizeBox>();
	BarBox->SetWidthOverride(600.f);
	BarBox->SetHeightOverride(14.f);
	BarBox->SetContent(TimeBar);
	CVRUI::Add(InBody, BarBox, 12.f);
	InfoLabel = CVRUI::Text(WidgetTree, FText::GetEmpty(), 20, CVRUI::Color::Text, true);
	CVRUI::Add(InBody, InfoLabel, 0.f);
}

void UCVRHackWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetKeyboardFocus();
}

void UCVRHackWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bDone) return;
	TimeLeft -= InDeltaTime;
	if (TimeBar) TimeBar->SetPercent(FMath::Clamp(TimeLeft / TimeLimit, 0.f, 1.f));
	if (InfoLabel) InfoLabel->SetText(FText::Format(LOCTEXT("Time", "{0} s"), FMath::Max(0, FMath::CeilToInt(TimeLeft))));
	if (TimeLeft <= 0.f) Finish(false);
}

static int32 DigitFromKey(const FKey& K)
{
	static const FKey Top[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	static const FKey Pad[] = { EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive,
		EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine };
	for (int32 i = 0; i < 9; ++i) { if (K == Top[i] || K == Pad[i]) return i + 1; }
	return 0;
}

FReply UCVRHackWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (bDone) return FReply::Handled();
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		Finish(false);
		return FReply::Handled();
	}
	const int32 Digit = DigitFromKey(InKeyEvent.GetKey());
	if (Digit == 0) return FReply::Handled();

	if (Sequence.IsValidIndex(Progress) && Sequence[Progress] == Digit)
	{
		++Progress;
		if (Progress >= Sequence.Num()) Finish(true);
	}
	else
	{
		Progress = 0;
		TimeLeft -= 2.f;
	}
	if (SequenceLabel) SequenceLabel->SetText(SequenceText());
	return FReply::Handled();
}

void UCVRHackWidget::Finish(bool bSuccess)
{
	if (bDone) return;
	bDone = true;
	ACVRPlayerController* PC = CVRPC();
	if (bSuccess)
	{
		// El servidor vuelve a comprobar que sigues junto al objetivo.
		if (ACVRCharacter* C = PC ? Cast<ACVRCharacter>(PC->GetPawn()) : nullptr) C->Server_CompleteHack(Target.Get());
		if (PC) PC->Client_Notify(LOCTEXT("Ok", "Sistema hackeado."));
	}
	else if (PC)
	{
		PC->Client_Notify(LOCTEXT("Fail", "Hackeo fallido. Vuelve a intentarlo con E."));
	}
	if (PC) PC->CloseScreen();
}

#undef LOCTEXT_NAMESPACE
