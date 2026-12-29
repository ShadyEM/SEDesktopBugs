// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#import <AppKit/AppKit.h>

/// The settings window and the menu bar icon. Closing the window only hides it; Quit is on it, in the menu and on Cmd+Q.
@interface SEMainWindow : NSObject <NSApplicationDelegate, NSMenuDelegate>
@end
