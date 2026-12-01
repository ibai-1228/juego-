#include "UI/CVRUIKit.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

#define LOCTEXT_NAMESPACE "CVRUI"

namespace CVRUI
{
	FLinearColor TeamColor(ECVRTeam Team)
	{
		return Team == ECVRTeam::Police ? Color::Police : Team == ECVRTeam::Robbers ? Color::Robbers : Color::Accent;
	}

	FText Money(int64 Value)
	{
		return FText::Format(LOCTEXT("Euro", "{0} €"), FText::AsNumber(Value));
	}

	UTextBlock* Text(UWidgetTree* Tree, const FText& Value, int32 Size, const FLinearColor& Col, bool bBold)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>();
		T->SetText(Value);
		FSlateFontInfo Font = T->GetFont();
		Font.Size = Size;
		Font.TypefaceFontName = bBold ? FName("Bold") : FName("Regular");
		T->SetFont(Font);
		T->SetColorAndOpacity(FSlateColor(Col));
		T->SetAutoWrapText(true);
		return T;
	}

	static FSlateBrush Rounded(const FLinearColor& Col, float Radius = 6.f)
	{
		FSlateBrush B;
		B.DrawAs = ESlateBrushDrawType::RoundedBox;
		B.TintColor = FSlateColor(Col);
		B.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
		B.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		return B;
	}

	UBorder* Panel(UWidgetTree* Tree, UWidget* Content, const FLinearColor& Col, float Padding)
	{
		UBorder* B = Tree->ConstructWidget<UBorder>();
		B->SetBrush(Rounded(Col, 10.f));
		B->SetPadding(FMargin(Padding));
		if (Content) B->SetContent(Content);
		return B;
	}

	UProgressBar* Bar(UWidgetTree* Tree, float Percent, const FLinearColor& Col)
	{
		UProgressBar* P = Tree->ConstructWidget<UProgressBar>();
		P->SetPercent(FMath::Clamp(Percent, 0.f, 1.f));
		P->SetFillColorAndOpacity(Col);
		return P;
	}

	UWidget* Spacer(UWidgetTree* Tree, float Size)
	{
		USizeBox* S = Tree->ConstructWidget<USizeBox>();
		S->SetHeightOverride(Size);
		S->SetWidthOverride(Size);
		return S;
	}

	void Add(UPanelWidget* Box, UWidget* Child, float Pad, bool bFill)
	{
		if (!Box || !Child) return;
		UPanelSlot* Slot = Box->AddChild(Child);
		if (UVerticalBoxSlot* V = Cast<UVerticalBoxSlot>(Slot))
		{
			V->SetPadding(FMargin(0.f, 0.f, 0.f, Pad));
			if (bFill) V->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
		else if (UHorizontalBoxSlot* H = Cast<UHorizontalBoxSlot>(Slot))
		{
			H->SetPadding(FMargin(0.f, 0.f, Pad, 0.f));
			H->SetVerticalAlignment(VAlign_Center);
			if (bFill) H->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
	}
}

UCVRButton* UCVRButton::Make(UWidgetTree* Tree, const FText& Label, TFunction<void()> OnClick, const FLinearColor& Tint, int32 FontSize)
{
	UCVRButton* B = Tree->ConstructWidget<UCVRButton>();
	B->Callback = MoveTemp(OnClick);
	B->OnClicked.AddUniqueDynamic(B, &UCVRButton::HandleClicked);

	FButtonStyle Style = B->GetStyle();
	Style.Normal = CVRUI::Rounded(Tint);
	Style.Hovered = CVRUI::Rounded(FLinearColor::LerpUsingHSV(Tint, CVRUI::Color::Accent, 0.35f));
	Style.Pressed = CVRUI::Rounded(CVRUI::Color::Accent);
	Style.NormalPadding = FMargin(18.f, 10.f);
	Style.PressedPadding = FMargin(18.f, 11.f, 18.f, 9.f);
	B->SetStyle(Style);

	B->LabelText = CVRUI::Text(Tree, Label, FontSize, CVRUI::Color::Text, true);
	B->LabelText->SetAutoWrapText(false);
	B->LabelText->SetJustification(ETextJustify::Center);
	B->SetContent(B->LabelText);
	return B;
}

void UCVRButton::SetLabel(const FText& Label)
{
	if (LabelText) LabelText->SetText(Label);
}

UCVRCombo* UCVRCombo::Make(UWidgetTree* Tree, const TArray<FString>& Options, const FString& Selected, TFunction<void(const FString&)> OnChanged)
{
	UCVRCombo* C = Tree->ConstructWidget<UCVRCombo>();
	for (const FString& O : Options) C->AddOption(O);
	C->SetSelectedOption(Selected);
	C->Callback = MoveTemp(OnChanged);
	C->OnSelectionChanged.AddUniqueDynamic(C, &UCVRCombo::HandleChanged);
	return C;
}

UCVRSlider* UCVRSlider::Make(UWidgetTree* Tree, float Min, float Max, float Value, TFunction<void(float)> OnChanged)
{
	UCVRSlider* S = Tree->ConstructWidget<UCVRSlider>();
	S->SetMinValue(Min);
	S->SetMaxValue(Max);
	S->SetValue(Value);
	S->Callback = MoveTemp(OnChanged);
	// Se aplica al soltar (evita reconstruir controles o ajustes en cada píxel arrastrado).
	S->OnMouseCaptureEnd.AddUniqueDynamic(S, &UCVRSlider::HandleReleased);
	S->OnControllerCaptureEnd.AddUniqueDynamic(S, &UCVRSlider::HandleReleased);
	return S;
}

UCVRCheck* UCVRCheck::Make(UWidgetTree* Tree, bool bChecked, TFunction<void(bool)> OnChanged)
{
	UCVRCheck* C = Tree->ConstructWidget<UCVRCheck>();
	C->SetIsChecked(bChecked);
	C->Callback = MoveTemp(OnChanged);
	C->OnCheckStateChanged.AddUniqueDynamic(C, &UCVRCheck::HandleChanged);
	return C;
}

#undef LOCTEXT_NAMESPACE
