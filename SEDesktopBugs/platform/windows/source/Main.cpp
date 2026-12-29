// Copyright Split-E, LLC. All Rights Reserved.
#include <windows.h>
#include <App/SEMainWindow.h>

// SE Desktop Bugs: little creatures that live on top of the desktop.
//   --tray  opens without showing the window
int WINAPI wWinMain( _In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPWSTR _wszArguments, _In_ int )
{
	CreateMutexW( nullptr, FALSE, SEMainWindow::s_wszWindowClass );
	if ( GetLastError() == ERROR_ALREADY_EXISTS )
	{
		// bring up the one that is running
		const HWND hOther = FindWindowW( SEMainWindow::s_wszWindowClass, nullptr );
		if ( hOther != nullptr )
		{
			ShowWindow( hOther, SW_SHOWNORMAL );
			SetForegroundWindow( hOther );
		}
		return 0;
	}

	// real pixels everywhere, or the capture and the overlay would disagree on scaled monitors
	SetProcessDpiAwarenessContext( DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 );
	SEMainWindow Window;
	return Window.Run( wcsstr( _wszArguments, L"--tray" ) != nullptr );
}
