// Copyright Split-E, LLC. All Rights Reserved.
#import <QuartzCore/QuartzCore.h>
#include <algorithm>
#include <vector>
#include <SEVersion.h>
#include <App/SEBugs.h>
#include <App/SECreatureTexts.h>
#include <App/SEMainWindow.h>
#include <App/SEPreview.h>
#include <App/SESettingsStore.h>
#include <App/SEText.h>

namespace SEMainWindowConstants
{
	static NSString* const s_pTitle = @"SE Desktop Bugs";
	/// points
	static constexpr CGFloat s_fWidth = 440.0;
	static constexpr CGFloat s_fHeight = 690.0;
	static constexpr CGFloat s_fBannerHeight = 60.0;
	static constexpr CGFloat s_fPreviewHeight = 70.0;

	enum eSESlider : int
	{
		eSESlider_Count,
		eSESlider_Size,
		eSESlider_Activity,
		eSESlider_Habit,
		eSESlider_Volume,
		eSESlider_Total
	};

	enum eSEChoice : int
	{
		eSEChoice_Mode,
		eSEChoice_Colors,
		eSEChoice_Movement,
		eSEChoice_Mouse,
		eSEChoice_Total
	};
}

using namespace SEMainWindowConstants;

/// Coordinates that start in the upper left, like everywhere else in this app.
@interface SEFlippedView : NSView
@end

@implementation SEFlippedView

- (BOOL)isFlipped
{
	return YES;
}

@end

@implementation SEMainWindow
{
	SEBugs m_Bugs;
	SEBugsSettings m_Settings;
	SEPreview m_Preview;
	std::vector<uint32> m_PreviewPixels;
	/// the mode that the controls are named for
	int m_iShownMode;

	NSWindow* m_pWindow;
	NSStatusItem* m_pStatusItem;
	NSTimer* m_pPreviewTimer;
	NSView* m_pPreviewView;
	/// keeps macOS from slowing us down while there is no window
	id m_pActivity;
	/// says more than on or off; nil when there is nothing more to say
	NSString* m_pDetail;

	NSTextField* m_pStatus;
	NSButton* m_pAccess;
	NSButton* m_pToggle;
	NSTextField* m_pTypesLabel;
	NSButton* m_pTypes[ SECreatureSettings::s_iMaxTypes ];
	NSTextField* m_pHint;
	NSSlider* m_pSliders[ eSESlider_Total ];
	NSTextField* m_pSliderLabels[ eSESlider_Total ];
	NSTextField* m_pValues[ eSESlider_Total ];
	NSPopUpButton* m_pChoices[ eSEChoice_Total ];
	NSTextField* m_pChoiceLabels[ eSEChoice_Total ];
	NSButton* m_pPickColor;
	NSButton* m_pScreenshots;
	NSButton* m_pSignIn;
}

#pragma mark - Application

- (void)applicationDidFinishLaunching:(NSNotification*)_pNotification
{
	NSAppleEventDescriptor* pEvent = NSAppleEventManager.sharedAppleEventManager.currentAppleEvent;
	const bool bAtSignIn = pEvent.eventID == kAEOpenApplication && [ pEvent paramDescriptorForKeyword:keyAEPropData ].enumCodeValue == keyAELaunchedAsLogInItem;
	const bool bInTray = bAtSignIn || [ NSProcessInfo.processInfo.arguments containsObject:@"--tray" ];

	m_iShownMode = -1;
	SESettingsStore::Load( &m_Settings );
	[ self createMenus ];
	[ self createWindow ];
	[ self showSettings ];
	m_pSignIn.state = SESettingsStore::StartsAtSignIn() ? NSControlStateValueOn : NSControlStateValueOff;

	__weak SEMainWindow* pWeak = self;
	m_Bugs.Initialize( [ pWeak ]( bool _bOnScreen )
	{
		dispatch_async( dispatch_get_main_queue(), ^{
			[ pWeak showDetail:_bOnScreen ? nil : @"Waiting for the screen. The bugs come out when macOS lets the app draw on it." ];
		} );
	}, [ pWeak ]( int _iTool )
	{
		dispatch_async( dispatch_get_main_queue(), ^{
			[ pWeak showDetail:_iTool == eSETool_None ? nil : @"Click to hit, or hold the button down. The wheel changes tools, the right button or Esc puts them away." ];
		} );
	} );
	m_Bugs.SetSettings( &m_Settings );
	if ( !SEDesktopCapture::IsAllowed() )
	{
		// macOS only asks the first time
		CGRequestScreenCaptureAccess();
	}
	[ self setRunning:SESettingsStore::WasRunning() ];
	if ( !bInTray )
	{
		[ self open:nil ];
	}
}

- (BOOL)applicationShouldHandleReopen:(NSApplication*)_pApplication hasVisibleWindows:(BOOL)_bVisible
{
	// opened again while it is running
	[ self open:nil ];
	return NO;
}

- (void)applicationDidBecomeActive:(NSNotification*)_pNotification
{
	// the user may come from System Settings
	[ self showState ];
}

- (void)applicationWillTerminate:(NSNotification*)_pNotification
{
	[ m_pPreviewTimer invalidate ];
	m_Bugs.Stop();
}

#pragma mark - Menus

- (NSMenuItem*)addItem:(NSString*)_pTitle action:(SEL)_pAction to:(NSMenu*)_pMenu
{
	NSMenuItem* pItem = [ _pMenu addItemWithTitle:_pTitle action:_pAction keyEquivalent:@"" ];
	pItem.target = _pAction != nil ? self : nil;
	return pItem;
}

- (void)createMenus
{
	m_pStatusItem = [ NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength ];
	NSImage* pIcon = [ [ NSImage imageNamed:@"SEDesktopBugs" ] copy ];
	pIcon.size = NSMakeSize( 18.0, 18.0 );
	m_pStatusItem.button.image = pIcon;
	m_pStatusItem.button.toolTip = [ self titleAndVersion ];
	m_pStatusItem.button.accessibilityLabel = s_pTitle;
	NSMenu* pMenu = [ [ NSMenu alloc ] init ];
	pMenu.delegate = self;
	m_pStatusItem.menu = pMenu;

	// never seen, but the keys work while the window is open
	NSMenu* pKeys = [ [ NSMenu alloc ] init ];
	[ pKeys addItemWithTitle:@"Close" action:@selector( performClose: ) keyEquivalent:@"w" ];
	[ pKeys addItemWithTitle:@"Minimize" action:@selector( performMiniaturize: ) keyEquivalent:@"m" ];
	[ pKeys addItemWithTitle:@"Quit" action:@selector( terminate: ) keyEquivalent:@"q" ];
	NSMenu* pMain = [ [ NSMenu alloc ] init ];
	[ pMain addItemWithTitle:s_pTitle action:nil keyEquivalent:@"" ].submenu = pKeys;
	NSApp.mainMenu = pMain;
}

- (void)menuNeedsUpdate:(NSMenu*)_pMenu
{
	[ _pMenu removeAllItems ];
	[ self addItem:[ self titleAndVersion ] action:nil to:_pMenu ];
	[ _pMenu addItem:NSMenuItem.separatorItem ];
	[ self addItem:@"Open" action:@selector( open: ) to:_pMenu ];
	[ self addItem:m_Bugs.IsRunning() ? @"Stop" : @"Start" action:@selector( toggle: ) to:_pMenu ];
	[ self addItem:@"Grab the hammer (Esc puts it away)" action:@selector( grabTool: ) to:_pMenu ].tag = eSETool_Hammer;
	[ self addItem:@"Grab the drill (Esc puts it away)" action:@selector( grabTool: ) to:_pMenu ].tag = eSETool_Drill;
	[ self addItem:@"Grab the fly racket (Esc puts it away)" action:@selector( grabTool: ) to:_pMenu ].tag = eSETool_Racket;
	if ( [ self creature ] != nullptr )
	{
		const SECreatureTexts* pTexts = SECreatureTexts::Get( m_Settings.m_iMode );
		[ self addItem:SEMakeText( pTexts->m_wszMore ) action:@selector( changeCount: ) to:_pMenu ].tag = 1;
		[ self addItem:SEMakeText( pTexts->m_wszFewer ) action:@selector( changeCount: ) to:_pMenu ].tag = -1;
	}
	[ _pMenu addItem:NSMenuItem.separatorItem ];
	[ _pMenu addItemWithTitle:@"Quit" action:@selector( terminate: ) keyEquivalent:@"" ];
}

- (NSString*)titleAndVersion
{
	return [ NSString stringWithFormat:@"%@ %@", s_pTitle, SEMakeText( SEDESKTOPBUGS_VERSION_TEXT ) ];
}

#pragma mark - Window

- (NSTextField*)addText:(NSString*)_pText frame:(NSRect)_Frame
{
	NSTextField* pText = [ NSTextField wrappingLabelWithString:_pText ];
	pText.selectable = NO;
	pText.frame = _Frame;
	[ m_pWindow.contentView addSubview:pText ];
	return pText;
}

- (NSButton*)addButton:(NSString*)_pTitle action:(SEL)_pAction frame:(NSRect)_Frame
{
	NSButton* pButton = [ NSButton buttonWithTitle:_pTitle target:self action:_pAction ];
	pButton.frame = _Frame;
	[ m_pWindow.contentView addSubview:pButton ];
	return pButton;
}

- (NSButton*)addCheck:(NSString*)_pTitle action:(SEL)_pAction frame:(NSRect)_Frame
{
	NSButton* pCheck = [ NSButton checkboxWithTitle:_pTitle target:self action:_pAction ];
	pCheck.frame = _Frame;
	[ m_pWindow.contentView addSubview:pCheck ];
	return pCheck;
}

/// _fX is where the label starts, _fFrom where the slider does
- (void)addSlider:(int)_iSlider title:(NSString*)_pTitle x:(CGFloat)_fX from:(CGFloat)_fFrom y:(CGFloat)_fY
{
	m_pSliderLabels[ _iSlider ] = [ self addText:_pTitle frame:NSMakeRect( _fX, _fY + 3.0, _fFrom - _fX, 20.0 ) ];
	NSSlider* pSlider = [ NSSlider sliderWithValue:0.0 minValue:0.0 maxValue:100.0 target:self action:@selector( readSettings: ) ];
	pSlider.frame = NSMakeRect( _fFrom, _fY, 364.0 - _fFrom, 24.0 );
	pSlider.accessibilityLabel = _pTitle;
	[ m_pWindow.contentView addSubview:pSlider ];
	m_pSliders[ _iSlider ] = pSlider;
	m_pValues[ _iSlider ] = [ self addText:@"" frame:NSMakeRect( 366.0, _fY + 3.0, 54.0, 20.0 ) ];
	m_pValues[ _iSlider ].alignment = NSTextAlignmentRight;
}

- (void)addChoice:(int)_iChoice title:(NSString*)_pTitle right:(CGFloat)_fRight y:(CGFloat)_fY
{
	m_pChoiceLabels[ _iChoice ] = [ self addText:_pTitle frame:NSMakeRect( 20.0, _fY + 4.0, 88.0, 20.0 ) ];
	NSPopUpButton* pChoice = [ [ NSPopUpButton alloc ] initWithFrame:NSMakeRect( 108.0, _fY, _fRight - 108.0, 26.0 ) pullsDown:NO ];
	pChoice.target = self;
	pChoice.action = @selector( readSettings: );
	pChoice.accessibilityLabel = _pTitle;
	[ m_pWindow.contentView addSubview:pChoice ];
	m_pChoices[ _iChoice ] = pChoice;
}

- (void)createBanner
{
	NSView* pBanner = [ [ SEFlippedView alloc ] initWithFrame:NSMakeRect( 0.0, 0.0, s_fWidth, s_fBannerHeight ) ];
	pBanner.wantsLayer = YES;
	pBanner.layer.backgroundColor = NSColor.blackColor.CGColor;
	NSTextField* pTitle = [ NSTextField labelWithString:s_pTitle ];
	pTitle.font = [ NSFont boldSystemFontOfSize:22.0 ];
	pTitle.textColor = NSColor.whiteColor;
	[ pTitle sizeToFit ];
	pTitle.frameOrigin = NSMakePoint( 20.0, 0.5 * ( s_fBannerHeight - pTitle.frame.size.height ) );
	NSTextField* pVersion = [ NSTextField labelWithString:SEMakeText( SEDESKTOPBUGS_VERSION_TEXT ) ];
	pVersion.textColor = [ NSColor colorWithWhite:0.67 alpha:1.0 ];
	[ pVersion sizeToFit ];
	pVersion.frameOrigin = NSMakePoint( NSMaxX( pTitle.frame ) + 8.0, 0.5 * ( s_fBannerHeight - pVersion.frame.size.height ) + 3.0 );
	NSImageView* pIcon = [ NSImageView imageViewWithImage:[ NSImage imageNamed:@"SEDesktopBugs" ] ];
	pIcon.imageScaling = NSImageScaleProportionallyUpOrDown;
	pIcon.frame = NSMakeRect( s_fWidth - 64.0, 6.0, 48.0, 48.0 );
	pBanner.subviews = @[ pTitle, pVersion, pIcon ];
	[ m_pWindow.contentView addSubview:pBanner ];
}

- (void)createWindow
{
	m_pWindow = [ [ NSWindow alloc ] initWithContentRect:NSMakeRect( 0.0, 0.0, s_fWidth, s_fHeight )
		styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:YES ];
	m_pWindow.releasedWhenClosed = NO;
	m_pWindow.title = s_pTitle;
	// comes to where the user is
	m_pWindow.collectionBehavior = NSWindowCollectionBehaviorMoveToActiveSpace;
	m_pWindow.contentView = [ [ SEFlippedView alloc ] initWithFrame:NSMakeRect( 0.0, 0.0, s_fWidth, s_fHeight ) ];
	[ self createBanner ];
	m_pPreviewView = [ [ SEFlippedView alloc ] initWithFrame:NSMakeRect( 0.0, s_fBannerHeight, s_fWidth, s_fPreviewHeight ) ];
	m_pPreviewView.wantsLayer = YES;
	[ m_pWindow.contentView addSubview:m_pPreviewView ];

	m_pStatus = [ self addText:@"" frame:NSMakeRect( 20.0, 140.0, 400.0, 36.0 ) ];
	m_pAccess = [ self addButton:@"Allow..." action:@selector( openPrivacySettings: ) frame:NSMakeRect( 330.0, 140.0, 94.0, 30.0 ) ];
	m_pToggle = [ self addButton:@"Start" action:@selector( toggle: ) frame:NSMakeRect( 16.0, 188.0, 114.0, 36.0 ) ];
	m_pToggle.controlSize = NSControlSizeLarge;
	m_pToggle.keyEquivalent = @"\r";
	[ self addButton:@"Hammer" action:@selector( grabTool: ) frame:NSMakeRect( 132.0, 188.0, 96.0, 36.0 ) ].tag = eSETool_Hammer;
	[ self addButton:@"Drill" action:@selector( grabTool: ) frame:NSMakeRect( 230.0, 188.0, 88.0, 36.0 ) ].tag = eSETool_Drill;
	[ self addButton:@"Fly racket" action:@selector( grabTool: ) frame:NSMakeRect( 320.0, 188.0, 104.0, 36.0 ) ].tag = eSETool_Racket;

	[ self addChoice:eSEChoice_Mode title:@"Mode" right:422.0 y:242.0 ];
	m_pTypesLabel = [ self addText:@"Types" frame:NSMakeRect( 20.0, 281.0, 88.0, 20.0 ) ];
	for ( int i = 0; i < SECreatureSettings::s_iMaxTypes; ++i )
	{
		const NSRect Frame = NSMakeRect( i % 2 == 0 ? 110.0 : 270.0, 280.0 + i / 2 * 24.0, 154.0, 22.0 );
		m_pTypes[ i ] = [ self addCheck:@"" action:@selector( readSettings: ) frame:Frame ];
	}
	m_pHint = [ self addText:@"Every bug is out. Pick one kind above to change its settings. Spiders hunt the ants and flies." frame:NSMakeRect( 110.0, 281.0, 310.0, 66.0 ) ];
	[ self addSlider:eSESlider_Count title:@"Number" x:20.0 from:110.0 y:360.0 ];
	[ self addSlider:eSESlider_Size title:@"Size" x:20.0 from:110.0 y:390.0 ];
	[ self addSlider:eSESlider_Activity title:@"Activity" x:20.0 from:110.0 y:420.0 ];
	[ self addSlider:eSESlider_Habit title:@"" x:20.0 from:110.0 y:450.0 ];
	[ self addChoice:eSEChoice_Colors title:@"Colors" right:314.0 y:486.0 ];
	m_pPickColor = [ self addButton:@"Pick color..." action:@selector( pickColor: ) frame:NSMakeRect( 318.0, 485.0, 106.0, 30.0 ) ];
	[ self addChoice:eSEChoice_Movement title:@"Movement" right:422.0 y:520.0 ];
	[ self addChoice:eSEChoice_Mouse title:@"Mouse" right:422.0 y:554.0 ];
	m_pScreenshots = [ self addCheck:@"Show it in screenshots and recordings" action:@selector( readSettings: ) frame:NSMakeRect( 20.0, 592.0, 400.0, 22.0 ) ];
	m_pSignIn = [ self addCheck:@"Start with macOS, with these settings" action:@selector( changeSignIn: ) frame:NSMakeRect( 20.0, 618.0, 300.0, 22.0 ) ];
	// closing the window never does
	[ self addButton:@"Quit" action:@selector( quit: ) frame:NSMakeRect( 330.0, 614.0, 94.0, 30.0 ) ];
	[ self addButton:@"Reset to defaults" action:@selector( resetToDefaults: ) frame:NSMakeRect( 16.0, 647.0, 144.0, 30.0 ) ];
	[ self addSlider:eSESlider_Volume title:@"Sound" x:180.0 from:230.0 y:650.0 ];

	m_pSliders[ eSESlider_Count ].maxValue = SECreatureSettings::s_iMaxCount;
	m_pSliders[ eSESlider_Size ].minValue = SECreatureSettings::s_iMinSize;
	m_pSliders[ eSESlider_Size ].maxValue = SECreatureSettings::s_iMaxSize;
	for ( int i = 0; i < eSECreature_Count; ++i )
	{
		[ m_pChoices[ eSEChoice_Mode ] addItemWithTitle:SEMakeText( SECreatureTexts::Get( i )->m_wszName ) ];
	}
	[ m_pChoices[ eSEChoice_Mode ] addItemWithTitle:@"All bugs together" ];

	__weak SEMainWindow* pWeak = self;
	m_pPreviewTimer = [ NSTimer timerWithTimeInterval:1.0 / 30.0 repeats:YES block:^( NSTimer* ) { [ pWeak stepPreview ]; } ];
	// also while a menu is open
	[ NSRunLoop.mainRunLoop addTimer:m_pPreviewTimer forMode:NSRunLoopCommonModes ];
	[ m_pWindow center ];
}

- (void)stepPreview
{
	if ( ( m_pWindow.occlusionState & NSWindowOcclusionStateVisible ) == 0 || !m_pWindow.visible )
	{
		return;
	}
	const CGFloat fScale = m_pWindow.backingScaleFactor;
	const int iWidth = static_cast<int>( s_fWidth * fScale );
	const int iHeight = static_cast<int>( s_fPreviewHeight * fScale );
	if ( m_Preview.GetWidth() != iWidth || m_Preview.GetHeight() != iHeight )
	{
		m_Preview.Resize( iWidth, iHeight );
		m_PreviewPixels.assign( static_cast<size_t>( iWidth ) * iHeight, 0u );
	}
	const NSPoint Cursor = [ m_pPreviewView convertPoint:m_pWindow.mouseLocationOutsideOfEventStream fromView:nil ];
	SEStepPreviewDesc Step;
	Step.m_pSettings = &m_Settings;
	Step.m_vCursor = { static_cast<float>( Cursor.x * fScale ), static_cast<float>( Cursor.y * fScale ) };
	Step.m_bButtonDown = SEDesktop::IsButtonDown();
	Step.m_fDpiScale = static_cast<float>( fScale );
	m_Preview.Step( &Step );
	m_Preview.CopyPixels( m_PreviewPixels.data() );

	NSData* pPixels = [ NSData dataWithBytes:m_PreviewPixels.data() length:m_PreviewPixels.size() * sizeof( uint32 ) ];
	const CGDataProviderRef pProvider = CGDataProviderCreateWithCFData( (__bridge CFDataRef)pPixels );
	const CGColorSpaceRef pColors = CGColorSpaceCreateWithName( kCGColorSpaceSRGB );
	const CGImageRef pImage = CGImageCreate( static_cast<size_t>( iWidth ), static_cast<size_t>( iHeight ), 8, 32, static_cast<size_t>( iWidth ) * sizeof( uint32 ), pColors,
		static_cast<CGBitmapInfo>( kCGImageAlphaNoneSkipFirst ) | kCGBitmapByteOrder32Little, pProvider, nullptr, false, kCGRenderingIntentDefault );
	[ CATransaction begin ];
	CATransaction.disableActions = YES;
	m_pPreviewView.layer.contents = (__bridge id)pImage;
	[ CATransaction commit ];
	CGImageRelease( pImage );
	CGColorSpaceRelease( pColors );
	CGDataProviderRelease( pProvider );
}

#pragma mark - Settings

/// the settings that the controls change; null when all kinds are out together
- (SECreatureSettings*)creature
{
	return m_Settings.m_iMode < eSECreature_Count ? &m_Settings.m_Creatures[ m_Settings.m_iMode ] : nullptr;
}

- (void)fillChoice:(int)_iChoice with:(const wchar_t* const*)_pTexts count:(int)_iTexts
{
	[ m_pChoices[ _iChoice ] removeAllItems ];
	for ( int i = 0; i < _iTexts; ++i )
	{
		[ m_pChoices[ _iChoice ] addItemWithTitle:SEMakeText( _pTexts[ i ] ) ];
	}
}

/// names the controls for what the mode can do
- (void)showMode
{
	if ( m_iShownMode == m_Settings.m_iMode )
	{
		return;
	}
	m_iShownMode = m_Settings.m_iMode;
	const bool bOneKind = [ self creature ] != nullptr;
	[ m_pChoices[ eSEChoice_Mode ] selectItemAtIndex:m_iShownMode ];
	m_pHint.hidden = bOneKind;
	m_pPickColor.enabled = bOneKind;
	NSColor* pLabelColor = bOneKind ? NSColor.labelColor : NSColor.disabledControlTextColor;
	m_pTypesLabel.textColor = pLabelColor;
	for ( int i = 0; i < eSESlider_Volume; ++i )
	{
		m_pSliders[ i ].enabled = bOneKind;
		m_pSliderLabels[ i ].textColor = pLabelColor;
	}
	for ( int i = eSEChoice_Colors; i < eSEChoice_Total; ++i )
	{
		m_pChoices[ i ].enabled = bOneKind;
		m_pChoiceLabels[ i ].textColor = pLabelColor;
	}
	for ( int i = 0; i < SECreatureSettings::s_iMaxTypes; ++i )
	{
		const bool bUsed = bOneKind && i < SECreatureTexts::Get( m_iShownMode )->m_iTypes;
		m_pTypes[ i ].hidden = !bUsed;
		m_pTypes[ i ].title = bUsed ? SEMakeText( SECreatureTexts::GetTypeName( m_iShownMode, i ) ) : @"";
	}
	if ( bOneKind )
	{
		const SECreatureTexts* pTexts = SECreatureTexts::Get( m_iShownMode );
		m_pSliderLabels[ eSESlider_Habit ].stringValue = SEMakeText( pTexts->m_wszHabit );
		m_pSliders[ eSESlider_Habit ].accessibilityLabel = SEMakeText( pTexts->m_wszHabit );
		[ self fillChoice:eSEChoice_Colors with:pTexts->m_pColors count:eSEColors_Count ];
		[ self fillChoice:eSEChoice_Movement with:pTexts->m_wszMovements count:SECreatureSettings::s_iMovements ];
		[ self fillChoice:eSEChoice_Mouse with:pTexts->m_pMouse count:eSEMouse_Count ];
	}
}

/// puts m_Settings on the controls
- (void)showSettings
{
	[ self showMode ];
	m_pScreenshots.state = m_Settings.m_bShowInScreenshots ? NSControlStateValueOn : NSControlStateValueOff;
	m_pSliders[ eSESlider_Volume ].intValue = m_Settings.m_iVolume;
	m_pValues[ eSESlider_Volume ].stringValue = m_Settings.m_iVolume == 0 ? @"off" : @( m_Settings.m_iVolume ).stringValue;
	const SECreatureSettings* pCreature = [ self creature ];
	if ( pCreature == nullptr )
	{
		for ( int i = 0; i < eSESlider_Volume; ++i )
		{
			m_pValues[ i ].stringValue = @"";
		}
		return;
	}
	m_pSliders[ eSESlider_Count ].intValue = pCreature->m_iCount;
	m_pSliders[ eSESlider_Size ].intValue = pCreature->m_iSize;
	m_pSliders[ eSESlider_Activity ].intValue = pCreature->m_iActivity;
	m_pSliders[ eSESlider_Habit ].intValue = pCreature->m_iHabit;
	m_pValues[ eSESlider_Count ].stringValue = @( pCreature->m_iCount ).stringValue;
	m_pValues[ eSESlider_Size ].stringValue = [ NSString stringWithFormat:@"%d%%", pCreature->m_iSize ];
	m_pValues[ eSESlider_Activity ].stringValue = @( pCreature->m_iActivity ).stringValue;
	m_pValues[ eSESlider_Habit ].stringValue = pCreature->m_iHabit == 0 ? @"never" : @( pCreature->m_iHabit ).stringValue;
	[ m_pChoices[ eSEChoice_Colors ] selectItemAtIndex:pCreature->m_iColors ];
	[ m_pChoices[ eSEChoice_Movement ] selectItemAtIndex:pCreature->m_iMovement ];
	[ m_pChoices[ eSEChoice_Mouse ] selectItemAtIndex:pCreature->m_iMouse ];
	for ( int i = 0; i < SECreatureSettings::s_iMaxTypes; ++i )
	{
		m_pTypes[ i ].state = ( pCreature->m_iTypes >> i & 1 ) != 0 ? NSControlStateValueOn : NSControlStateValueOff;
	}
}

/// saves m_Settings and hands them to the bugs
- (void)applySettings
{
	[ self showSettings ];
	SESettingsStore::Save( &m_Settings );
	m_Bugs.SetSettings( &m_Settings );
}

- (void)readSettings:(id)_pSender
{
	m_Settings.m_bShowInScreenshots = m_pScreenshots.state == NSControlStateValueOn;
	m_Settings.m_iVolume = m_pSliders[ eSESlider_Volume ].intValue;
	SECreatureSettings* pCreature = [ self creature ];
	if ( pCreature != nullptr )
	{
		pCreature->m_iCount = m_pSliders[ eSESlider_Count ].intValue;
		pCreature->m_iSize = m_pSliders[ eSESlider_Size ].intValue;
		pCreature->m_iActivity = m_pSliders[ eSESlider_Activity ].intValue;
		pCreature->m_iHabit = m_pSliders[ eSESlider_Habit ].intValue;
		pCreature->m_iColors = static_cast<int>( m_pChoices[ eSEChoice_Colors ].indexOfSelectedItem );
		pCreature->m_iMovement = static_cast<int>( m_pChoices[ eSEChoice_Movement ].indexOfSelectedItem );
		pCreature->m_iMouse = static_cast<int>( m_pChoices[ eSEChoice_Mouse ].indexOfSelectedItem );
		int iTypes = 0;
		for ( int i = 0; i < SECreatureTexts::Get( m_Settings.m_iMode )->m_iTypes; ++i )
		{
			iTypes |= m_pTypes[ i ].state == NSControlStateValueOn ? 1 << i : 0;
		}
		// the last type cannot be turned off
		pCreature->m_iTypes = iTypes != 0 ? iTypes : pCreature->m_iTypes;
	}
	// the controls held the old mode's settings until here
	m_Settings.m_iMode = static_cast<int>( m_pChoices[ eSEChoice_Mode ].indexOfSelectedItem );
	[ self applySettings ];
}

- (void)resetToDefaults:(id)_pSender
{
	const SEBugsSettings Defaults;
	for ( int i = 0; i < eSECreature_Count; ++i )
	{
		if ( m_Settings.m_iMode == i || ( m_Settings.m_iMode == eSEBugsMode_Together && i < eSECreature_BugCount ) )
		{
			m_Settings.m_Creatures[ i ] = Defaults.m_Creatures[ i ];
		}
	}
	m_Settings.m_bShowInScreenshots = Defaults.m_bShowInScreenshots;
	m_Settings.m_iVolume = Defaults.m_iVolume;
	[ self applySettings ];
}

- (void)changeCount:(NSMenuItem*)_pSender
{
	SECreatureSettings* pCreature = [ self creature ];
	if ( pCreature != nullptr )
	{
		const int iCount = pCreature->m_iCount + static_cast<int>( _pSender.tag ) * SECreatureTexts::Get( m_Settings.m_iMode )->m_iStep;
		pCreature->m_iCount = std::clamp( iCount, 0, SECreatureSettings::s_iMaxCount );
		[ self applySettings ];
	}
}

- (void)changeSignIn:(id)_pSender
{
	SESettingsStore::SetStartsAtSignIn( m_pSignIn.state == NSControlStateValueOn );
	m_pSignIn.state = SESettingsStore::StartsAtSignIn() ? NSControlStateValueOn : NSControlStateValueOff;
}

- (void)pickColor:(id)_pSender
{
	const SECreatureSettings* pCreature = [ self creature ];
	if ( pCreature == nullptr )
	{
		return;
	}
	const int iColor = pCreature->m_iCustomColor;
	NSColorPanel* pPanel = NSColorPanel.sharedColorPanel;
	// setting the color would already call it
	pPanel.target = nil;
	pPanel.showsAlpha = NO;
	pPanel.color = [ NSColor colorWithSRGBRed:( iColor >> 16 & 0xFF ) / 255.0 green:( iColor >> 8 & 0xFF ) / 255.0 blue:( iColor & 0xFF ) / 255.0 alpha:1.0 ];
	pPanel.target = self;
	pPanel.action = @selector( takeColor: );
	[ pPanel orderFront:nil ];
}

- (void)takeColor:(NSColorPanel*)_pPanel
{
	SECreatureSettings* pCreature = [ self creature ];
	NSColor* pColor = [ _pPanel.color colorUsingColorSpace:NSColorSpace.sRGBColorSpace ];
	if ( pCreature == nullptr || pColor == nil )
	{
		return;
	}
	const int iRed = static_cast<int>( std::clamp( pColor.redComponent, 0.0, 1.0 ) * 255.0 + 0.5 );
	const int iGreen = static_cast<int>( std::clamp( pColor.greenComponent, 0.0, 1.0 ) * 255.0 + 0.5 );
	const int iBlue = static_cast<int>( std::clamp( pColor.blueComponent, 0.0, 1.0 ) * 255.0 + 0.5 );
	pCreature->m_iCustomColor = iRed << 16 | iGreen << 8 | iBlue;
	pCreature->m_iColors = eSEColors_Custom;
	[ self applySettings ];
}

#pragma mark - Running

- (void)open:(id)_pSender
{
	[ NSApp activateIgnoringOtherApps:YES ];
	[ m_pWindow makeKeyAndOrderFront:nil ];
}

- (void)quit:(id)_pSender
{
	[ NSApp terminate:nil ];
}

- (void)toggle:(id)_pSender
{
	[ self setRunning:!m_Bugs.IsRunning() ];
}

- (void)setRunning:(bool)_bRunning
{
	if ( _bRunning )
	{
		if ( m_pActivity == nil )
		{
			m_pActivity = [ NSProcessInfo.processInfo beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep reason:@"Bugs on the desktop" ];
		}
		m_Bugs.Start();
	}
	else
	{
		m_Bugs.Stop();
		if ( m_pActivity != nil )
		{
			[ NSProcessInfo.processInfo endActivity:m_pActivity ];
			m_pActivity = nil;
		}
	}
	SESettingsStore::SetRunning( _bRunning );
	m_pDetail = nil;
	[ self showState ];
}

- (void)grabTool:(id)_pSender
{
	if ( !m_Bugs.IsRunning() )
	{
		[ self setRunning:true ];
	}
	m_Bugs.TakeTool( static_cast<int>( [ _pSender tag ] ) );
}

- (void)showDetail:(NSString*)_pDetail
{
	m_pDetail = m_Bugs.IsRunning() ? _pDetail : nil;
	[ self showState ];
}

- (void)showState
{
	const bool bRunning = m_Bugs.IsRunning();
	const bool bBlind = bRunning && m_pDetail == nil && !SEDesktopCapture::IsAllowed();
	NSString* pState = bRunning ? @"On. Closing this window keeps it going in the menu bar." : @"Off. Press Start to let it loose on your desktop. Closing this window leaves it in the menu bar.";
	m_pStatus.stringValue = m_pDetail != nil ? m_pDetail : bBlind ? @"On, but it cannot see your desktop. Allow screen recording, then open it again." : pState;
	m_pStatus.frame = NSMakeRect( 20.0, 140.0, bBlind ? 304.0 : 400.0, 36.0 );
	m_pAccess.hidden = !bBlind;
	m_pToggle.title = bRunning ? @"Stop" : @"Start";
}

- (void)openPrivacySettings:(id)_pSender
{
	[ NSWorkspace.sharedWorkspace openURL:[ NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture" ] ];
}

@end
