#pragma once

#include "CoreMinimal.h"

class ASGPlayerController;

/**
 * Test-only: drives the local player from a text script (sg.Debug.Script <file>) so handling,
 * the figure and the map can be checked and photographed without anyone at the keyboard.
 * See Tools/demo/README.md for the commands. Compiled out of shipping builds.
 */
namespace SGDebugScript
{
	void Tick(ASGPlayerController* Controller, float DeltaTime);
}
