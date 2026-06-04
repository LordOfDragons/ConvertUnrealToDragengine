// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include <dragengine/systems/modules/deInternalModule.h>
#include <dragengine/systems/modules/scripting/deBaseScriptingModule.h>
#include <dragengine/systems/modules/scripting/deBaseScriptingCollider.h>
#include <dragengine/common/math/decMath.h>

/**
 * Null Script Module.
 * Provides a no-op scripting module for the converter.
 */
class FNullScriptModule : public deBaseScriptingModule
{
public:
	class cModule : public deInternalModule
	{
	public:
		using Ref = deTObjectReference<cModule>;
		cModule(deModuleSystem* system);
		
	protected:
		~cModule() override;
		
	public:
		void CreateModule() override;
	};
	
public:
	/** Constructor */
	FNullScriptModule(deLoadableModule& loadableModule);
	
	/** Destructor */
	~FNullScriptModule() override;
	
	// Module Management
	/**
	 * Directory relative to the module share directory where shared module data is located.
	 * Returns nullptr if no such directory is used.
	 */
	const char* GetSharedDataDir() const override;
	
	/**
	 * VFS directory where the module share directory is shown at.
	 * Returns nullptr if no such directory is used.
	 */
	const char* GetVFSSharedDataDir() const override;
	
	/**
	 * Prepares the scripting module to operate the game.
	 */
	bool Init(const char* scriptDirectory, const char* gameObject) override;
	
	/** Shut down scripting module and free all resources */
	void ShutDown() override;
	
	// Management
	/** Create peer for the given collider object */
	deBaseScriptingCollider* CreateCollider(deCollider* collider) override;
	
	/** Create peer for the given server object */
	deBaseScriptingServer* CreateServer(deServer* server) override;
	
	/** Create peer for the given connection object */
	deBaseScriptingConnection* CreateConnection(deConnection* connection) override;
	
	/** Create peer for the given network state object */
	deBaseScriptingNetworkState* CreateNetworkState(deNetworkState* state) override;
	
	/** Create peer for the given touch sensor object */
	deBaseScriptingTouchSensor* CreateTouchSensor(deTouchSensor* touchSensor) override;
	
	/** Create peer for the given prop field object */
	deBaseScriptingPropField* CreatePropField(dePropField* propField) override;
	
	/** Create peer for the given particle emitter instance object or nullptr if not used */
	deBaseScriptingParticleEmitterInstance* CreateParticleEmitterInstance(
		deParticleEmitterInstance* instance) override;
	
	/** Create deSoundLevelMeter peer */
	deBaseScriptingSoundLevelMeter* CreateSoundLevelMeter(deSoundLevelMeter* meter) override;
	
	/** Create deSpeaker peer */
	deBaseScriptingSpeaker* CreateSpeaker(deSpeaker* speaker) override;
	
	/**
	 * Initialize game scripts.
	 * This usually involves creating the game objects and calling init functions on them.
	 */
	bool InitGame() override;
	
	/**
	 * Exit game scripts.
	 * This usually involves calling exit functions and freeing game objects.
	 */
	bool ExitGame() override;
	
	/**
	 * Called at the beginning of each update cycle.
	 * This gives the game scripts the chance to do frame update related tasks.
	 */
	bool OnFrameUpdate() override;
	
	/** Called after the render window changed size */
	bool OnResizeRenderWindow() override;
	
	/** Send the given event to game scripts */
	bool SendEvent(deInputEvent* event) override;
	
	/** User requested window to be closed */
	void UserRequestQuit() override;
};
