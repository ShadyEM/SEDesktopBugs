// Copyright Split-E, LLC. All Rights Reserved.
#pragma once

/// The file behind SESettingsValues. Only for the main thread.
namespace SESettingsFile
{
	/// writes what has changed; happens by itself soon after, but not when the app ends first
	void Flush();
}
