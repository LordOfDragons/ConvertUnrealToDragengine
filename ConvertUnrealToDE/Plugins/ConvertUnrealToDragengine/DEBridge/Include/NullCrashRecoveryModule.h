#pragma once

#include <dragengine/systems/modules/deInternalModule.h>
#include <dragengine/systems/modules/crashrecovery/deBaseCrashRecoveryModule.h>

/**
 * Null CrashRecovery Module.
 * Provides a no-op crash recovery module for the converter.
 */
class NullCrashRecoveryModule : public deBaseCrashRecoveryModule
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
	NullCrashRecoveryModule(deLoadableModule& loadableModule);
	
	/** Destructor */
	~NullCrashRecoveryModule() override;
	
	/** Initialize module */
	bool Init() override;
	
	/** Shut down module and clean up */
	void CleanUp() override;
	
	/** Crash recovery */
	bool RecoverFromError() override;
};
