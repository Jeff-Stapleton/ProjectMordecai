// Project Mordecai — Floating Damage Number Component (US-065, US-110)

#include "MordecaiDamagePopComponent.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Mordecai/MordecaiGameplayTags.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiDamagePopComponent)

// Default color for unknown/untagged damage (US-110: Tin Tally DamagePhysical, never grey)
const FLinearColor UMordecaiDamagePopComponent::DefaultDamageColor =
	FMordecaiUIThemeColors::MakeDiorama().DamagePhysical;

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

UMordecaiDamagePopComponent::UMordecaiDamagePopComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	HealingColor = FMordecaiUIThemeColors::MakeDiorama().Heal;
	InitDefaultColors();
}

void UMordecaiDamagePopComponent::InitDefaultColors()
{
	const FMordecaiUIThemeColors Diorama = FMordecaiUIThemeColors::MakeDiorama();
	DamageTypeColors.Add(MordecaiGameplayTags::Damage_Physical,        Diorama.DamagePhysical);
	DamageTypeColors.Add(MordecaiGameplayTags::Damage_Physical_Slash,  Diorama.DamagePhysical);
	DamageTypeColors.Add(MordecaiGameplayTags::Damage_Physical_Pierce, Diorama.DamagePhysical);
	DamageTypeColors.Add(MordecaiGameplayTags::Damage_Physical_Blunt,  Diorama.DamagePhysical);
	DamageTypeColors.Add(MordecaiGameplayTags::Damage_Fire,            Diorama.DamageFire);
	DamageTypeColors.Add(MordecaiGameplayTags::Damage_Frost,           Diorama.DamageFrost);
	DamageTypeColors.Add(MordecaiGameplayTags::Damage_Lightning,       Diorama.DamageLightning);
	DamageTypeColors.Add(MordecaiGameplayTags::Damage_Poison,          Diorama.DamagePoison);
	DamageTypeColors.Add(MordecaiGameplayTags::Damage_Corrosive,       Diorama.DamageCorrosive);
	DamageTypeColors.Add(MordecaiGameplayTags::Damage_Arcane,          Diorama.DamageArcane);
	DamageTypeColors.Add(MordecaiGameplayTags::Damage_Shadow,          Diorama.DamageShadow);
	DamageTypeColors.Add(MordecaiGameplayTags::Damage_Radiant,         Diorama.DamageRadiant);
}

// ---------------------------------------------------------------------------
// Color Lookup (AC-065.5, AC-065.6, AC-110.4)
// ---------------------------------------------------------------------------

FLinearColor UMordecaiDamagePopComponent::GetThemeColorForDamageType(
	const FGameplayTag& DamageTypeTag,
	const FMordecaiUIThemeColors& Colors)
{
	if (!DamageTypeTag.IsValid())
	{
		return Colors.DamagePhysical;
	}
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Fire))      return Colors.DamageFire;
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Frost))     return Colors.DamageFrost;
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Lightning)) return Colors.DamageLightning;
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Poison))    return Colors.DamagePoison;
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Corrosive)) return Colors.DamageCorrosive;
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Arcane))    return Colors.DamageArcane;
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Shadow))    return Colors.DamageShadow;
	if (DamageTypeTag.MatchesTag(MordecaiGameplayTags::Damage_Radiant))   return Colors.DamageRadiant;
	return Colors.DamagePhysical;
}

FLinearColor UMordecaiDamagePopComponent::GetColorForDamageType(const FGameplayTag& DamageTypeTag) const
{
	if (DamageTypeTag.IsValid())
	{
		if (const FLinearColor* Found = DamageTypeColors.Find(DamageTypeTag))
		{
			return *Found;
		}
	}
	return DefaultDamageColor;
}

// ---------------------------------------------------------------------------
// Scatter (AC-065.9)
// ---------------------------------------------------------------------------

FVector UMordecaiDamagePopComponent::ApplyScatterOffset(const FVector& BaseLocation) const
{
	if (PopScatterRadius <= 0.f)
	{
		return BaseLocation;
	}

	const float Angle = FMath::FRand() * 2.0f * UE_PI;
	const float Distance = FMath::FRand() * PopScatterRadius;
	const FVector Offset(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.f);
	return BaseLocation + Offset;
}

// ---------------------------------------------------------------------------
// Pop Entry Management (AC-065.10, AC-110.3)
// ---------------------------------------------------------------------------

void UMordecaiDamagePopComponent::CleanupExpiredPops(float CurrentWorldTime)
{
	ActivePops.RemoveAll([this, CurrentWorldTime](const FMordecaiDamagePopEntry& Entry)
	{
		return (CurrentWorldTime - Entry.SpawnWorldTime) >= PopLifespanSec;
	});

	for (auto It = TargetAlternatingSide.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

void UMordecaiDamagePopComponent::RecycleOldestPop()
{
	if (ActivePops.Num() > 0)
	{
		ActivePops.RemoveAt(0);
	}
}

void UMordecaiDamagePopComponent::EnforceTargetCap(AActor* TargetActor)
{
	if (!TargetActor || MaxPopsPerTarget <= 0)
	{
		return;
	}

	int32 TargetCount = 0;
	int32 OldestTargetIndex = INDEX_NONE;
	for (int32 i = 0; i < ActivePops.Num(); ++i)
	{
		if (ActivePops[i].TargetActor.Get() == TargetActor)
		{
			if (OldestTargetIndex == INDEX_NONE)
			{
				OldestTargetIndex = i;
			}
			++TargetCount;
		}
	}

	if (TargetCount >= MaxPopsPerTarget && OldestTargetIndex != INDEX_NONE)
	{
		ActivePops.RemoveAt(OldestTargetIndex);
	}
}

float UMordecaiDamagePopComponent::NextDriftDirection(AActor* TargetActor)
{
	for (auto It = TargetAlternatingSide.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}

	if (TargetActor)
	{
		bool& bFlip = TargetAlternatingSide.FindOrAdd(TargetActor);
		const float Dir = bFlip ? -1.f : 1.f;
		bFlip = !bFlip;
		return Dir;
	}
	const float Dir = bGlobalAlternatingSide ? -1.f : 1.f;
	bGlobalAlternatingSide = !bGlobalAlternatingSide;
	return Dir;
}

FMordecaiDamagePopEntry& UMordecaiDamagePopComponent::CreatePopEntry(
	int32 Amount,
	const FGameplayTag& DamageTypeTag,
	const FVector& WorldLocation,
	const FLinearColor& Color,
	bool bIsCritical,
	bool bIsHealing,
	bool bBlocked,
	int32 ResistanceSign,
	bool bImmune,
	AActor* TargetActor)
{
	EnforceTargetCap(TargetActor);

	if (MaxConcurrentPops > 0 && ActivePops.Num() >= MaxConcurrentPops)
	{
		RecycleOldestPop();
	}

	FMordecaiDamagePopEntry& NewEntry = ActivePops.AddDefaulted_GetRef();
	NewEntry.DamageAmount = Amount;
	NewEntry.DamageTypeTag = DamageTypeTag;
	NewEntry.WorldLocation = ApplyScatterOffset(WorldLocation);
	NewEntry.Color = Color;
	NewEntry.bIsCritical = bIsCritical;
	NewEntry.bIsHealing = bIsHealing;
	NewEntry.bBlocked = bBlocked;
	NewEntry.ResistanceSign = FMath::Clamp(ResistanceSign, -1, 1);
	NewEntry.bImmune = bImmune;
	NewEntry.Scale = bIsCritical ? (PopScale * CriticalHitScale) : PopScale;
	NewEntry.TargetActor = TargetActor;
	NewEntry.DriftDirection = NextDriftDirection(TargetActor);
	NewEntry.SequenceId = NextSequenceId++;

	if (const UWorld* World = GetWorld())
	{
		NewEntry.SpawnWorldTime = World->GetTimeSeconds();
	}

	return NewEntry;
}

// ---------------------------------------------------------------------------
// Public API — Damage & Healing Pops
// ---------------------------------------------------------------------------

void UMordecaiDamagePopComponent::RequestDamagePop(
	int32 DamageAmount, const FGameplayTag& DamageTypeTag,
	const FVector& WorldLocation, bool bIsCritical)
{
	RequestDamagePopEx(DamageAmount, DamageTypeTag, WorldLocation, bIsCritical);
}

void UMordecaiDamagePopComponent::RequestDamagePopEx(
	int32 DamageAmount,
	const FGameplayTag& DamageTypeTag,
	const FVector& WorldLocation,
	bool bIsCritical,
	bool bBlocked,
	int32 ResistanceSign,
	bool bImmune,
	AActor* TargetActor)
{
	const FLinearColor Color = GetColorForDamageType(DamageTypeTag);
	CreatePopEntry(
		DamageAmount,
		DamageTypeTag,
		WorldLocation,
		Color,
		bIsCritical,
		/*bIsHealing=*/false,
		bBlocked,
		ResistanceSign,
		bImmune,
		TargetActor);
}

void UMordecaiDamagePopComponent::RequestHealingPop(int32 HealAmount, const FVector& WorldLocation)
{
	RequestHealingPopEx(HealAmount, WorldLocation, nullptr);
}

void UMordecaiDamagePopComponent::RequestHealingPopEx(
	int32 HealAmount, const FVector& WorldLocation, AActor* TargetActor)
{
	CreatePopEntry(
		HealAmount,
		FGameplayTag(),
		WorldLocation,
		HealingColor,
		/*bIsCritical=*/false,
		/*bIsHealing=*/true,
		/*bBlocked=*/false,
		/*ResistanceSign=*/0,
		/*bImmune=*/false,
		TargetActor);
}

// ---------------------------------------------------------------------------
// Lyra NumberPop Override
// ---------------------------------------------------------------------------

void UMordecaiDamagePopComponent::AddNumberPop(const FLyraNumberPopRequest& NewRequest)
{
	FGameplayTag DamageTypeTag;
	for (const FGameplayTag& Tag : NewRequest.SourceTags)
	{
		if (Tag.MatchesTag(MordecaiGameplayTags::Damage_Physical))
		{
			DamageTypeTag = Tag;
			break;
		}
	}

	if (NewRequest.NumberToDisplay >= 0)
	{
		RequestHealingPop(NewRequest.NumberToDisplay, NewRequest.WorldLocation);
	}
	else
	{
		RequestDamagePop(-NewRequest.NumberToDisplay, DamageTypeTag,
			NewRequest.WorldLocation, NewRequest.bIsCriticalDamage);
	}
}

// ---------------------------------------------------------------------------
// Static Broadcast Helpers
// ---------------------------------------------------------------------------

void UMordecaiDamagePopComponent::BroadcastDamagePop(
	const UWorld* World, int32 DamageAmount, const FGameplayTag& DamageTypeTag,
	const FVector& WorldLocation, bool bIsCritical)
{
	BroadcastDamagePopEx(World, DamageAmount, DamageTypeTag, WorldLocation, bIsCritical);
}

void UMordecaiDamagePopComponent::BroadcastDamagePopEx(
	const UWorld* World,
	int32 DamageAmount,
	const FGameplayTag& DamageTypeTag,
	const FVector& WorldLocation,
	bool bIsCritical,
	bool bBlocked,
	int32 ResistanceSign,
	bool bImmune,
	AActor* TargetActor)
{
	if (!World)
	{
		return;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}

	if (UMordecaiDamagePopComponent* PopComp = PC->FindComponentByClass<UMordecaiDamagePopComponent>())
	{
		PopComp->RequestDamagePopEx(
			DamageAmount, DamageTypeTag, WorldLocation, bIsCritical,
			bBlocked, ResistanceSign, bImmune, TargetActor);
	}
}

void UMordecaiDamagePopComponent::BroadcastHealingPop(
	const UWorld* World, int32 HealAmount, const FVector& WorldLocation)
{
	BroadcastHealingPopEx(World, HealAmount, WorldLocation, nullptr);
}

void UMordecaiDamagePopComponent::BroadcastHealingPopEx(
	const UWorld* World, int32 HealAmount, const FVector& WorldLocation, AActor* TargetActor)
{
	if (!World)
	{
		return;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}

	if (UMordecaiDamagePopComponent* PopComp = PC->FindComponentByClass<UMordecaiDamagePopComponent>())
	{
		PopComp->RequestHealingPopEx(HealAmount, WorldLocation, TargetActor);
	}
}
