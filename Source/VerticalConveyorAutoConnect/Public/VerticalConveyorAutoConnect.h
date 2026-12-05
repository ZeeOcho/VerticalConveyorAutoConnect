#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

class AFGConveyorLiftHologram;

DECLARE_LOG_CATEGORY_EXTERN(LogVerticalConveyorAutoConnect, Log, All);

namespace VerticalConveyorAutoConnect
{
	inline const FName& PreviewInvalidFloorSuppressionTag()
	{
		static const FName Tag(
			TEXT("VerticalConveyorAutoConnect.PreviewInvalidFloorSuppression"));
		return Tag;
	}

	// Counts buildables that began or ended play in this world (including
	// foundations and walls, which run BeginPlay before turning lightweight).
	// A preview bridge whose validation was cached at an older count is
	// revalidated, because the clearance it checked may have changed.
	inline uint32& WorldChangeVersion()
	{
		static uint32 Version = 0;
		return Version;
	}
}

class FVerticalConveyorAutoConnectModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	static void HandleConveyorLiftValidationAfter(
		AFGConveyorLiftHologram* hologram);

	FDelegateHandle BlueprintBeginPlayHook;
	FDelegateHandle BlueprintSerializeConstructMessageHook;
	FDelegateHandle ConstructHologramRequestHook;
	FDelegateHandle ConveyorLiftValidationHook;
	FDelegateHandle BuildableBeginPlayHook;
	FDelegateHandle BuildableEndPlayHook;
};
