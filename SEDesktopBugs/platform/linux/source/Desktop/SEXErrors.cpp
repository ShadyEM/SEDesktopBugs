// Copyright Split-E, LLC. All Rights Reserved.
#include <X11/Xlib.h>
#include <Desktop/SEXErrors.h>

namespace SEXErrorsTools
{
	static Display* s_pOther = nullptr;
	static XErrorHandler s_fnOther = nullptr;
	/// Xlib calls the handler on the thread that uses the connection
	static thread_local int s_iErrors = 0;

	static int Handle( Display* _pDisplay, XErrorEvent* _pError )
	{
		if ( _pDisplay == s_pOther && s_fnOther != nullptr )
		{
			return s_fnOther( _pDisplay, _pError );
		}
		// windows come and go while we look at them
		++s_iErrors;
		return 0;
	}
}

using namespace SEXErrorsTools;

void SEXErrors::Install( _XDisplay* _pOther )
{
	s_pOther = _pOther;
	s_fnOther = XSetErrorHandler( Handle );
}

int SEXErrors::GetCount()
{
	return s_iErrors;
}
