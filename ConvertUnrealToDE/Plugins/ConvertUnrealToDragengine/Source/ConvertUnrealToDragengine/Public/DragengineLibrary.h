// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

// Undefine Windows macros that conflict with Unreal
#ifdef DeleteFile
#undef DeleteFile
#endif
#ifdef PlaySoundW
#undef PlaySoundW
#endif

// DEBridge forward declarations
namespace DEBridge {
	class Engine;
}

// Drag[en]gine forward declarations
class deEngine;

/**
 * Load Drag[en]gine library via DEBridge.
 * Provides methods to create a DEBridge::Engine instance for
 * running the game engine in-process to create and save Drag[en]gine resources.
 */
class DragengineLibrary
{
public:
	DragengineLibrary();
	~DragengineLibrary();

	inline bool IsReady() const { return pReady; }
	inline bool IsNotReady() const { return !pReady; }
	inline const FString& GetPathDragengine() const { return pPathDragengine; }
	inline const FString& GetProblem() const { return pProblem; }

	// Engine instance access (valid after CreateEngineInstance succeeds)
	inline DEBridge::Engine* GetEngine() const { return pEngine; }
	inline bool IsEngineRunning() const { return pEngineRunning; }
	
	// Get internal deEngine* for legacy components (WARNING: bypasses memory safety)
	deEngine* GetInternalEngine() const;
	
	// Get the path where engine logs are stored
	FString GetEngineLogPath() const;

	/**
	 * Create and initialize the launcher and engine instance.
	 * Sets up the VFS with the given data directory as the shared data path.
	 * \param dataDirectory Full path to the exported project data directory
	 * \return true if successful
	 */
	bool CreateEngineInstance(const FString& dataDirectory);

	/**
	 * Shut down the engine instance and clean up.
	 */
	void DestroyEngineInstance();

private:
	bool pFindDragengine();
	static FString pGetLastError();

	FString pPathDragengine;
	FString pProblem;

	bool pReady;

	// Engine state
	DEBridge::Engine* pEngine;
	bool pEngineRunning;
};
