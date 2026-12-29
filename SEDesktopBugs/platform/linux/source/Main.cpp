// Copyright Split-E, LLC. All Rights Reserved.
#include <X11/Xlib.h>
#include <cstring>
#include <App/SEMainWindow.h>

// SE Desktop Bugs: little creatures that live on top of the desktop.
//   --tray  opens without showing the window
int main( int _iArguments, char** _pArguments )
{
	// the bugs and the capture have connections of their own; older versions of Xlib have to be told
	XInitThreads();
	bool bInTray = false;
	for ( int i = 1; i < _iArguments; ++i )
	{
		bInTray = bInTray || strcmp( _pArguments[ i ], "--tray" ) == 0;
	}
	SEMainWindow Window;
	return Window.Run( bInTray );
}
