// Copyright Split-E, LLC. All Rights Reserved.
#import <AppKit/AppKit.h>
#include <App/SEMainWindow.h>

// SE Desktop Bugs: little creatures that live on top of the desktop.
//   --tray  opens without showing the window
int main()
{
	@autoreleasepool
	{
		NSApplication* pApplication = NSApplication.sharedApplication;
		// the application does not keep it
		SEMainWindow* pWindow = [ [ SEMainWindow alloc ] init ];
		pApplication.delegate = pWindow;
		// in the menu bar instead of the Dock
		pApplication.activationPolicy = NSApplicationActivationPolicyAccessory;
		[ pApplication run ];
	}
	return 0;
}
