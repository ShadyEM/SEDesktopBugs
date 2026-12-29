// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <Modes/SEBugsSettings.h>

/// What the user chose, kept where the system wants it.
class SESettingsStore
{
public:
	static void Load( SEBugsSettings* _pSettings );
	static void Save( const SEBugsSettings* _pSettings );

	/// whether the bugs were out when the app was last used
	static bool WasRunning();
	static void SetRunning( bool _bRunning );

	static bool StartsAtSignIn();
	static void SetStartsAtSignIn( bool _bStarts );
};
