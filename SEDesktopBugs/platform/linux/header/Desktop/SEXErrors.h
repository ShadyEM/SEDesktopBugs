// Copyright Split-E, LLC. All Rights Reserved.
#pragma once

/// Xlib without what it leaves lying around, and its errors as something to ask for instead of the end of the app.
struct _XDisplay;

namespace SEXErrors
{
	/// after GTK has started, which has a handler of its own; that one keeps GTK's errors
	void Install( _XDisplay* _pOther );
	/// how many this thread has seen; sync with the X server first
	int GetCount();
}
