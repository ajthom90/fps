#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SGHUD.generated.h"

/** Graybox HUD drawn on the canvas: crosshair, hit marker, health, ammo, latency warning and net stats. */
UCLASS()
class SGUI_API ASGHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};
