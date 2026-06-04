// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

// Undefine Windows macros that conflict with Drag[en]gine method names
#ifdef DeleteFile
#undef DeleteFile
#endif

// Drag[en]gine forward declarations and includes
class delLauncher;
class deEngine;
#include <delauncher/engine/delEngineInstance.h>

/**
 * Load Drag[en]gine library and launcher library from system wide installation.
 * Provides methods to create a delLauncher and delEngineInstance for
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
	inline delLauncher* GetLauncher() const { return pLauncher; }
	inline delEngineInstance* GetEngineInstance() const { return pEngineInstance; }
	inline deEngine* GetEngine() const { return pEngine; }
	inline bool IsEngineRunning() const { return pEngineRunning; }
	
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
	delLauncher* pLauncher;
	delEngineInstance::Ref pEngineInstance;
	deEngine* pEngine;
	bool pEngineRunning;
	HMODULE pFoxDll;  // Preloaded fox-1.7.dll handle
};
