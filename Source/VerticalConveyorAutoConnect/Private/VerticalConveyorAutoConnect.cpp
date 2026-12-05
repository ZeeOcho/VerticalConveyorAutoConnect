#include "VerticalConveyorAutoConnect.h"

#include "BlueprintVerticalConveyorConnectionManager.h"
#include "Buildables/FGBuildable.h"
#include "Equipment/FGBuildGunBuild.h"
#include "FGConstructDisqualifier.h"
#include "FGConstructionMessageInterface.h"
#include "FGRecipe.h"
#include "Hologram/FGBlueprintHologram.h"
#include "Hologram/FGConveyorLiftHologram.h"
#include "Patching/NativeHookManager.h"

DEFINE_LOG_CATEGORY(LogVerticalConveyorAutoConnect);

namespace
{
	// Spelled without a comma so it can appear inside a hook macro argument.
	using FChildHologramMap = TMap<FName, TObjectPtr<AFGHologram>>;
}

void FVerticalConveyorAutoConnectModule::
	HandleConveyorLiftValidationAfter(AFGConveyorLiftHologram* hologram)
{
	if (!IsValid(hologram))
	{
		return;
	}

	const bool isAutoBridge =
		hologram->ActorHasTag(
			VerticalConveyorAutoConnect::
				PreviewInvalidFloorSuppressionTag()) &&
		IsValid(Cast<AFGBlueprintHologram>(hologram->GetParentHologram()));

	// Preserve the one narrow compatibility correction we have actually proven:
	// our synthetic child can transiently inherit InvalidFloor from the blueprint
	// placement context even though a completed lift does not require a floor.
	if (isAutoBridge)
	{
		TArray<TSubclassOf<UFGConstructDisqualifier>> disqualifiers;
		hologram->GetConstructDisqualifiers(disqualifiers);
		const int32 removedCount = disqualifiers.RemoveAll(
			[](const TSubclassOf<UFGConstructDisqualifier>& disqualifier)
			{
				return disqualifier.Get() == UFGCDInvalidFloor::StaticClass();
			});

		if (removedCount > 0)
		{
			hologram->ResetConstructDisqualifiers();
			for (const TSubclassOf<UFGConstructDisqualifier>& disqualifier :
				 disqualifiers)
			{
				hologram->AddConstructDisqualifier(disqualifier);
			}
		}
	}
}

void FVerticalConveyorAutoConnectModule::StartupModule()
{
	if (WITH_EDITOR)
	{
		return;
	}


	BlueprintBeginPlayHook = SUBSCRIBE_METHOD_VIRTUAL(
		AFGBlueprintHologram::BeginPlay,
		GetMutableDefault<AFGBlueprintHologram>(),
		[](auto& /*scope*/, AFGBlueprintHologram* hologram)
		{
			if (IsValid(hologram))
			{
				hologram->RegisterOpenConnectionManager<
					FBlueprintVerticalConveyorConnectionManager>();
				UE_LOG(
					LogVerticalConveyorAutoConnect,
					Verbose,
					TEXT("VerticalConveyorAutoConnect: registered manager on %s"),
					*hologram->GetName());
			}
		});

	// Leave bridge previews out of the blueprint's construct message. Each one
	// is a full child hologram, and with many seams they pushed a client's
	// placement request past the 64 KB limit, so the game dropped it and the
	// blueprint could not be placed. The receiver rebuilds the bridges from the
	// manager's per-endpoint bits. Ported from Conveyor Lift Auto-Connect Plus
	// 1.1.4 to 1.1.6 (benvrakas).
	BlueprintSerializeConstructMessageHook = SUBSCRIBE_METHOD_VIRTUAL(
		AFGBlueprintHologram::SerializeConstructMessage,
		GetMutableDefault<AFGBlueprintHologram>(),
		[](auto& scope,
		   AFGBlueprintHologram* interfaceThis,
		   FArchive& archive,
		   FNetConstructionID id)
		{
			// The hooked body overrides an IFGConstructionMessageInterface
			// function, so SML passes that interface sub-object as this, not the
			// hologram. Convert it back; the void* step keeps clang
			// (-Wreinterpret-base-class, Linux server builds) quiet.
			AFGBlueprintHologram* hologram = static_cast<AFGBlueprintHologram*>(
				static_cast<IFGConstructionMessageInterface*>(
					static_cast<void*>(interfaceThis)));
			if (!IsValid(hologram) || !archive.IsSaving())
			{
				return;
			}

			const FString prefix =
				FBlueprintVerticalConveyorConnectionManager::BridgeChildNamePrefix;
			const TArray<TObjectPtr<AFGHologram>> children = hologram->mChildren;
			const FChildHologramMap childrenByName =
				hologram->mChildrenNameLookupMap;
			int32 hidden = 0;
			for (auto it = hologram->mChildrenNameLookupMap.CreateIterator(); it; ++it)
			{
				if (it.Key().ToString().StartsWith(prefix, ESearchCase::CaseSensitive))
				{
					hologram->mChildren.Remove(it.Value());
					it.RemoveCurrent();
					++hidden;
				}
			}

			scope(interfaceThis, archive, id);

			if (hidden > 0)
			{
				hologram->mChildren = children;
				hologram->mChildrenNameLookupMap = childrenByName;
			}
		});

	// The game drops a placement request over the engine's 65535 byte
	// replicated array limit without any message. Log it so the cause is visible.
	ConstructHologramRequestHook = SUBSCRIBE_METHOD(
		UFGBuildGunStateBuild::Server_ConstructHologram,
		[](auto& /*scope*/,
		   UFGBuildGunStateBuild* /*state*/,
		   FNetConstructionID /*id*/,
		   FConstructHologramMessage message)
		{
			constexpr int32 maxBytes =
				FBlueprintVerticalConveyorConnectionManager::MaxConstructMessageBytes;
			if (message.SerializedHologramData.Num() > maxBytes)
			{
				UE_LOG(
					LogVerticalConveyorAutoConnect,
					Error,
					TEXT("VerticalConveyorAutoConnect: placement request for %s is %d bytes (%lld bits), over the %d byte limit; the game will drop it"),
					*GetNameSafe(message.Recipe.Get()),
					message.SerializedHologramData.Num(),
					static_cast<int64>(message.NumBits),
					maxBytes);
			}
		});

	// Any buildable that begins or ends play may change the clearance a cached
	// preview bridge was validated against. Bump the world change count so the
	// manager revalidates instead of showing a link it can no longer build.
	// BeginPlay also covers foundations and walls: they become lightweight
	// instances inside their own BeginPlay. Removals of lightweight instances
	// are not watched: a removal can only make a rejected bridge valid, and
	// rejected bridges are not cached.
	BuildableBeginPlayHook = SUBSCRIBE_METHOD_VIRTUAL_AFTER(
		AFGBuildable::BeginPlay,
		GetMutableDefault<AFGBuildable>(),
		[](AFGBuildable* /*buildable*/)
		{
			++VerticalConveyorAutoConnect::WorldChangeVersion();
		});
	BuildableEndPlayHook = SUBSCRIBE_METHOD_VIRTUAL_AFTER(
		AFGBuildable::EndPlay,
		GetMutableDefault<AFGBuildable>(),
		[](AFGBuildable* /*buildable*/, const EEndPlayReason::Type /*reason*/)
		{
			++VerticalConveyorAutoConnect::WorldChangeVersion();
		});

	ConveyorLiftValidationHook = SUBSCRIBE_METHOD_VIRTUAL_AFTER(
		AFGConveyorLiftHologram::CheckValidPlacement,
		GetMutableDefault<AFGConveyorLiftHologram>(),
		[](AFGConveyorLiftHologram* hologram)
		{
			HandleConveyorLiftValidationAfter(hologram);
		});
}

void FVerticalConveyorAutoConnectModule::ShutdownModule()
{
	if (BlueprintBeginPlayHook.IsValid())
	{
		UNSUBSCRIBE_METHOD(AFGBlueprintHologram::BeginPlay, BlueprintBeginPlayHook);
		BlueprintBeginPlayHook.Reset();
	}

	if (BlueprintSerializeConstructMessageHook.IsValid())
	{
		UNSUBSCRIBE_METHOD(
			AFGBlueprintHologram::SerializeConstructMessage,
			BlueprintSerializeConstructMessageHook);
		BlueprintSerializeConstructMessageHook.Reset();
	}

	if (ConstructHologramRequestHook.IsValid())
	{
		UNSUBSCRIBE_METHOD(
			UFGBuildGunStateBuild::Server_ConstructHologram,
			ConstructHologramRequestHook);
		ConstructHologramRequestHook.Reset();
	}

	if (BuildableBeginPlayHook.IsValid())
	{
		UNSUBSCRIBE_METHOD(AFGBuildable::BeginPlay, BuildableBeginPlayHook);
		BuildableBeginPlayHook.Reset();
	}

	if (BuildableEndPlayHook.IsValid())
	{
		UNSUBSCRIBE_METHOD(AFGBuildable::EndPlay, BuildableEndPlayHook);
		BuildableEndPlayHook.Reset();
	}

	if (ConveyorLiftValidationHook.IsValid())
	{
		UNSUBSCRIBE_METHOD(
			AFGConveyorLiftHologram::CheckValidPlacement,
			ConveyorLiftValidationHook);
		ConveyorLiftValidationHook.Reset();
	}
}

IMPLEMENT_MODULE(
	FVerticalConveyorAutoConnectModule,
	VerticalConveyorAutoConnect)
