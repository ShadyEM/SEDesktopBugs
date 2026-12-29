// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <gdk/gdkx.h>
#include <SEVersion.h>
#include <App/SECreatureTexts.h>
#include <App/SEMainWindow.h>
#include <App/SESettingsFile.h>
#include <App/SESettingsStore.h>
#include <App/SEText.h>
#include <Desktop/SEXErrors.h>

namespace SEMainWindowConstants
{
	static constexpr const char* s_szTitle = "SE Desktop Bugs";
	static constexpr int s_iWidth = 440;
	static constexpr int s_iPreviewHeight = 70;
	static constexpr int s_iMargin = 20;
}

namespace SEMainWindowTools
{
	static void OnCalled( gpointer, gpointer _pFunction )
	{
		( *static_cast<std::function<void()>*>( _pFunction ) )();
	}

	static void OnGone( gpointer _pFunction, GClosure* )
	{
		delete static_cast<std::function<void()>*>( _pFunction );
	}

	static gboolean OnIdle( gpointer _pFunction )
	{
		( *static_cast<std::function<void()>*>( _pFunction ) )();
		return G_SOURCE_REMOVE;
	}

	/// for the bugs' thread; never waits
	static void RunOnMainThread( std::function<void()> _fnWork )
	{
		g_idle_add_full( G_PRIORITY_DEFAULT, OnIdle, new std::function<void()>( std::move( _fnWork ) ),
			[]( gpointer _pFunction ) { delete static_cast<std::function<void()>*>( _pFunction ); } );
	}

	static std::string GetTitleAndVersion()
	{
		return std::string( SEMainWindowConstants::s_szTitle ) + " " + SEMakeText( SEDESKTOPBUGS_VERSION_TEXT );
	}
}

using namespace SEMainWindowConstants;
using namespace SEMainWindowTools;

int SEMainWindow::Run( bool _bInTray )
{
	m_bInTray = _bInTray;
	// the overlay is an X11 window, and the preview follows the pointer the same way
	gdk_set_allowed_backends( "x11" );
	g_set_prgname( "SEDesktopBugs" );
	m_pApplication = gtk_application_new( "com.split_e.SEDesktopBugs", G_APPLICATION_DEFAULT_FLAGS );
	// also when somebody starts the app again
	Connect( m_pApplication, "activate", [ this ]() { Activate(); } );
	const int iResult = g_application_run( G_APPLICATION( m_pApplication ), 0, nullptr );
	m_Bugs.Stop();
	SESettingsFile::Flush();
	g_object_unref( m_pApplication );
	return iResult;
}

void SEMainWindow::Activate()
{
	if ( m_pWindow != nullptr )
	{
		Open();
		return;
	}
	SEXErrors::Install( gdk_x11_get_default_xdisplay() );
	SESettingsStore::Load( &m_Settings );
	CreateMenu();
	CreateWindow();
	m_bHasTray = m_Tray.Initialize( m_pMenu, GetTitleAndVersion().c_str() );
	ShowSettings();

	m_Bugs.Initialize( [ this ]( bool _bOnScreen )
	{
		RunOnMainThread( [ this, _bOnScreen ]() { ShowDetail( _bOnScreen ? "" : "Waiting for the screen. The bugs come out when the app can draw on it." ); } );
	}, [ this ]( int _iTool )
	{
		RunOnMainThread( [ this, _iTool ]()
		{
			ShowDetail( _iTool == eSETool_None ? "" : "Click to hit, or hold the button down. The wheel changes tools, the right button or Esc puts them away." );
		} );
	} );
	m_Bugs.SetSettings( &m_Settings );
	SetRunning( SESettingsStore::WasRunning() );
	// keeps the app going without a window
	g_application_hold( G_APPLICATION( m_pApplication ) );
	if ( !m_bInTray )
	{
		Open();
	}
}

void SEMainWindow::Open()
{
	gtk_widget_show( m_pWindow );
	// with the time of the X server, or GNOME only says that the window is ready
	gtk_window_present_with_time( GTK_WINDOW( m_pWindow ), gdk_x11_get_server_time( gtk_widget_get_window( m_pWindow ) ) );
}

void SEMainWindow::Quit()
{
	g_application_quit( G_APPLICATION( m_pApplication ) );
}

void SEMainWindow::Connect( gpointer _pObject, const char* _szSignal, std::function<void()> _fnCalled )
{
	g_signal_connect_data( _pObject, _szSignal, G_CALLBACK( OnCalled ), new std::function<void()>( std::move( _fnCalled ) ), OnGone, static_cast<GConnectFlags>( 0 ) );
}

GtkWidget* SEMainWindow::AddItem( const char* _szText, std::function<void()> _fnClicked )
{
	GtkWidget* pItem = gtk_menu_item_new_with_label( _szText );
	Connect( pItem, "activate", std::move( _fnClicked ) );
	gtk_menu_shell_append( GTK_MENU_SHELL( m_pMenu ), pItem );
	return pItem;
}

void SEMainWindow::CreateMenu()
{
	m_pMenu = gtk_menu_new();
	gtk_widget_set_sensitive( AddItem( GetTitleAndVersion().c_str(), []() {} ), FALSE );
	gtk_menu_shell_append( GTK_MENU_SHELL( m_pMenu ), gtk_separator_menu_item_new() );
	AddItem( "Open", [ this ]() { Open(); } );
	m_pToggleItem = AddItem( "Start", [ this ]() { SetRunning( !m_Bugs.IsRunning() ); } );
	AddItem( "Grab the hammer (Esc puts it away)", [ this ]() { GrabTool( eSETool_Hammer ); } );
	AddItem( "Grab the drill (Esc puts it away)", [ this ]() { GrabTool( eSETool_Drill ); } );
	AddItem( "Grab the fly racket (Esc puts it away)", [ this ]() { GrabTool( eSETool_Racket ); } );
	m_pMoreItem = AddItem( "", [ this ]() { ChangeCount( 1 ); } );
	m_pFewerItem = AddItem( "", [ this ]() { ChangeCount( -1 ); } );
	gtk_menu_shell_append( GTK_MENU_SHELL( m_pMenu ), gtk_separator_menu_item_new() );
	AddItem( "Quit", [ this ]() { Quit(); } );
	gtk_widget_show_all( m_pMenu );
}

GtkWidget* SEMainWindow::MakeButton( const char* _szText, std::function<void()> _fnClicked )
{
	GtkWidget* pButton = gtk_button_new_with_label( _szText );
	Connect( pButton, "clicked", std::move( _fnClicked ) );
	return pButton;
}

GtkWidget* SEMainWindow::AddLabel( const char* _szText, int _iRow )
{
	GtkWidget* pLabel = gtk_label_new( _szText );
	gtk_label_set_xalign( GTK_LABEL( pLabel ), 0.0f );
	gtk_grid_attach( GTK_GRID( m_pGrid ), pLabel, 0, _iRow, 1, 1 );
	return pLabel;
}

GtkWidget* SEMainWindow::AddSlider( int _iSlider, int _iMin, int _iMax )
{
	GtkWidget* pBox = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	GtkWidget* pSlider = gtk_scale_new_with_range( GTK_ORIENTATION_HORIZONTAL, _iMin, _iMax, 1.0 );
	gtk_scale_set_draw_value( GTK_SCALE( pSlider ), FALSE );
	gtk_widget_set_hexpand( pSlider, TRUE );
	Connect( pSlider, "value-changed", [ this ]() { ReadSettings(); } );
	GtkWidget* pValue = gtk_label_new( "" );
	gtk_label_set_xalign( GTK_LABEL( pValue ), 1.0f );
	gtk_label_set_width_chars( GTK_LABEL( pValue ), 5 );
	gtk_box_pack_start( GTK_BOX( pBox ), pSlider, TRUE, TRUE, 0 );
	gtk_box_pack_start( GTK_BOX( pBox ), pValue, FALSE, FALSE, 0 );
	m_pSliders[ _iSlider ] = pSlider;
	m_pValues[ _iSlider ] = pValue;
	return pBox;
}

void SEMainWindow::AddChoice( int _iChoice, const char* _szText, int _iRow )
{
	m_pChoiceLabels[ _iChoice ] = AddLabel( _szText, _iRow );
	m_pChoices[ _iChoice ] = gtk_combo_box_text_new();
	gtk_widget_set_hexpand( m_pChoices[ _iChoice ], TRUE );
	Connect( m_pChoices[ _iChoice ], "changed", [ this ]() { ReadSettings(); } );
}

GtkWidget* SEMainWindow::CreateBanner()
{
	GtkWidget* pBanner = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 8 );
	gtk_style_context_add_class( gtk_widget_get_style_context( pBanner ), "sebanner" );
	GtkWidget* pTitle = gtk_label_new( s_szTitle );
	gtk_style_context_add_class( gtk_widget_get_style_context( pTitle ), "setitle" );
	GtkWidget* pVersion = gtk_label_new( SEMakeText( SEDESKTOPBUGS_VERSION_TEXT ).c_str() );
	gtk_style_context_add_class( gtk_widget_get_style_context( pVersion ), "seversion" );
	gtk_widget_set_margin_start( pTitle, s_iMargin );
	gtk_box_pack_start( GTK_BOX( pBanner ), pTitle, FALSE, FALSE, 0 );
	gtk_box_pack_start( GTK_BOX( pBanner ), pVersion, FALSE, FALSE, 0 );

	GdkPixbuf* pIcon = gdk_pixbuf_new_from_resource( "/com/split_e/SEDesktopBugs/SEDesktopBugs.png", nullptr );
	if ( pIcon != nullptr )
	{
		gtk_window_set_icon( GTK_WINDOW( m_pWindow ), pIcon );
		const int iScale = gtk_widget_get_scale_factor( m_pWindow );
		GdkPixbuf* pSmall = gdk_pixbuf_scale_simple( pIcon, 48 * iScale, 48 * iScale, GDK_INTERP_BILINEAR );
		cairo_surface_t* pSurface = gdk_cairo_surface_create_from_pixbuf( pSmall, iScale, nullptr );
		GtkWidget* pImage = gtk_image_new_from_surface( pSurface );
		gtk_widget_set_margin_end( pImage, 16 );
		gtk_box_pack_end( GTK_BOX( pBanner ), pImage, FALSE, FALSE, 0 );
		cairo_surface_destroy( pSurface );
		g_object_unref( pSmall );
		g_object_unref( pIcon );
	}

	GtkCssProvider* pStyle = gtk_css_provider_new();
	gtk_css_provider_load_from_data( pStyle, ".sebanner { background: black; min-height: 60px; } .setitle { color: white; font-weight: bold; font-size: 22px; } .seversion { color: #aaaaaa; }", -1, nullptr );
	gtk_style_context_add_provider_for_screen( gdk_screen_get_default(), GTK_STYLE_PROVIDER( pStyle ), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION );
	g_object_unref( pStyle );
	return pBanner;
}

void SEMainWindow::CreateWindow()
{
	m_pWindow = gtk_application_window_new( m_pApplication );
	gtk_window_set_title( GTK_WINDOW( m_pWindow ), s_szTitle );
	gtk_window_set_resizable( GTK_WINDOW( m_pWindow ), FALSE );
	gtk_window_set_position( GTK_WINDOW( m_pWindow ), GTK_WIN_POS_CENTER );
	// closing never quits
	g_signal_connect( m_pWindow, "delete-event", G_CALLBACK( gtk_widget_hide_on_delete ), nullptr );

	GtkWidget* pColumn = gtk_box_new( GTK_ORIENTATION_VERTICAL, 0 );
	gtk_container_add( GTK_CONTAINER( m_pWindow ), pColumn );
	gtk_box_pack_start( GTK_BOX( pColumn ), CreateBanner(), FALSE, FALSE, 0 );
	m_pPreviewArea = gtk_drawing_area_new();
	gtk_widget_set_size_request( m_pPreviewArea, s_iWidth, s_iPreviewHeight );
	g_signal_connect( m_pPreviewArea, "draw", G_CALLBACK( +[]( GtkWidget*, cairo_t* _pCairo, gpointer _pThis ) -> gboolean
	{
		static_cast<SEMainWindow*>( _pThis )->PaintPreview( _pCairo );
		return TRUE;
	} ), this );
	g_timeout_add( 33, +[]( gpointer _pThis ) -> gboolean
	{
		GtkWidget* pArea = static_cast<SEMainWindow*>( _pThis )->m_pPreviewArea;
		if ( gtk_widget_get_mapped( pArea ) )
		{
			gtk_widget_queue_draw( pArea );
		}
		return G_SOURCE_CONTINUE;
	}, this );
	gtk_box_pack_start( GTK_BOX( pColumn ), m_pPreviewArea, FALSE, FALSE, 0 );

	m_pGrid = gtk_grid_new();
	gtk_grid_set_row_spacing( GTK_GRID( m_pGrid ), 6 );
	gtk_grid_set_column_spacing( GTK_GRID( m_pGrid ), 12 );
	g_object_set( m_pGrid, "margin", s_iMargin, nullptr );
	gtk_box_pack_start( GTK_BOX( pColumn ), m_pGrid, TRUE, TRUE, 0 );
	const auto Place = [ this ]( GtkWidget* _pWidget, int _iColumn, int _iRow, int _iWidth )
	{
		gtk_grid_attach( GTK_GRID( m_pGrid ), _pWidget, _iColumn, _iRow, _iWidth, 1 );
	};

	int iRow = 0;
	m_pStatus = AddLabel( "", iRow );
	gtk_container_child_set( GTK_CONTAINER( m_pGrid ), m_pStatus, "width", 3, nullptr );
	gtk_label_set_line_wrap( GTK_LABEL( m_pStatus ), TRUE );
	gtk_label_set_lines( GTK_LABEL( m_pStatus ), 3 );
	gtk_label_set_max_width_chars( GTK_LABEL( m_pStatus ), 48 );
	gtk_label_set_yalign( GTK_LABEL( m_pStatus ), 0.0f );
	gtk_widget_set_size_request( m_pStatus, -1, 40 );

	GtkWidget* pButtons = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	gtk_box_set_homogeneous( GTK_BOX( pButtons ), TRUE );
	m_pToggle = MakeButton( "Start", [ this ]() { SetRunning( !m_Bugs.IsRunning() ); } );
	gtk_container_add( GTK_CONTAINER( pButtons ), m_pToggle );
	gtk_container_add( GTK_CONTAINER( pButtons ), MakeButton( "Hammer", [ this ]() { GrabTool( eSETool_Hammer ); } ) );
	gtk_container_add( GTK_CONTAINER( pButtons ), MakeButton( "Drill", [ this ]() { GrabTool( eSETool_Drill ); } ) );
	gtk_container_add( GTK_CONTAINER( pButtons ), MakeButton( "Fly racket", [ this ]() { GrabTool( eSETool_Racket ); } ) );
	Place( pButtons, 0, ++iRow, 3 );

	AddChoice( eSEChoice_Mode, "Mode", ++iRow );
	Place( m_pChoices[ eSEChoice_Mode ], 1, iRow, 2 );
	m_pTypesLabel = AddLabel( "Types", ++iRow );
	gtk_label_set_yalign( GTK_LABEL( m_pTypesLabel ), 0.0f );
	GtkWidget* pTypes = gtk_grid_new();
	gtk_grid_set_column_homogeneous( GTK_GRID( pTypes ), TRUE );
	for ( int i = 0; i < SECreatureSettings::s_iMaxTypes; ++i )
	{
		m_pTypes[ i ] = gtk_check_button_new_with_label( "" );
		Connect( m_pTypes[ i ], "toggled", [ this ]() { ReadSettings(); } );
		gtk_grid_attach( GTK_GRID( pTypes ), m_pTypes[ i ], i % 2, i / 2, 1, 1 );
	}
	GtkWidget* pHint = gtk_label_new( "Every bug is out. Pick one kind above to change its settings. Spiders hunt the ants and flies." );
	gtk_label_set_line_wrap( GTK_LABEL( pHint ), TRUE );
	gtk_label_set_max_width_chars( GTK_LABEL( pHint ), 36 );
	gtk_label_set_xalign( GTK_LABEL( pHint ), 0.0f );
	gtk_label_set_yalign( GTK_LABEL( pHint ), 0.0f );
	// the window keeps its size whichever is shown
	m_pTypesStack = gtk_stack_new();
	gtk_stack_add_named( GTK_STACK( m_pTypesStack ), pTypes, "types" );
	gtk_stack_add_named( GTK_STACK( m_pTypesStack ), pHint, "hint" );
	gtk_widget_set_size_request( m_pTypesStack, -1, 80 );
	Place( m_pTypesStack, 1, iRow, 2 );

	static constexpr const char* s_szSliders[] = { "Number", "Size", "Activity", "Habit" };
	for ( int i = 0; i < eSESlider_Volume; ++i )
	{
		m_pSliderLabels[ i ] = AddLabel( s_szSliders[ i ], ++iRow );
		const int iMin = i == eSESlider_Size ? SECreatureSettings::s_iMinSize : 0;
		const int iMax = i == eSESlider_Size ? SECreatureSettings::s_iMaxSize : i == eSESlider_Count ? SECreatureSettings::s_iMaxCount : 100;
		Place( AddSlider( i, iMin, iMax ), 1, iRow, 2 );
	}
	AddChoice( eSEChoice_Colors, "Colors", ++iRow );
	Place( m_pChoices[ eSEChoice_Colors ], 1, iRow, 1 );
	m_pPickColor = MakeButton( "Pick color...", [ this ]() { PickColor(); } );
	Place( m_pPickColor, 2, iRow, 1 );
	AddChoice( eSEChoice_Movement, "Movement", ++iRow );
	Place( m_pChoices[ eSEChoice_Movement ], 1, iRow, 2 );
	AddChoice( eSEChoice_Mouse, "Mouse", ++iRow );
	Place( m_pChoices[ eSEChoice_Mouse ], 1, iRow, 2 );
	m_pSliderLabels[ eSESlider_Volume ] = AddLabel( "Sound", ++iRow );
	Place( AddSlider( eSESlider_Volume, 0, 100 ), 1, iRow, 2 );

	GtkWidget* pScreenshots = gtk_check_button_new_with_label( "Show it in screenshots and recordings (always, on Linux)" );
	gtk_toggle_button_set_active( GTK_TOGGLE_BUTTON( pScreenshots ), TRUE );
	gtk_widget_set_sensitive( pScreenshots, FALSE );
	Place( pScreenshots, 0, ++iRow, 3 );
	m_pSignIn = gtk_check_button_new_with_label( "Start with Linux, with these settings" );
	gtk_toggle_button_set_active( GTK_TOGGLE_BUTTON( m_pSignIn ), SESettingsStore::StartsAtSignIn() );
	Connect( m_pSignIn, "toggled", [ this ]() { ChangeSignIn(); } );
	Place( m_pSignIn, 0, ++iRow, 2 );
	// closing the window never does
	Place( MakeButton( "Quit", [ this ]() { Quit(); } ), 2, iRow, 1 );
	Place( MakeButton( "Reset to defaults", [ this ]() { ResetToDefaults(); } ), 0, ++iRow, 2 );

	m_bShowing = true;
	for ( int i = 0; i < eSECreature_Count; ++i )
	{
		gtk_combo_box_text_append_text( GTK_COMBO_BOX_TEXT( m_pChoices[ eSEChoice_Mode ] ), SEMakeText( SECreatureTexts::Get( i )->m_wszName ).c_str() );
	}
	gtk_combo_box_text_append_text( GTK_COMBO_BOX_TEXT( m_pChoices[ eSEChoice_Mode ] ), "All bugs together" );
	m_bShowing = false;
	gtk_widget_show_all( pColumn );
}

void SEMainWindow::PaintPreview( cairo_t* _pCairo )
{
	const int iScale = gtk_widget_get_scale_factor( m_pPreviewArea );
	const int iWidth = gtk_widget_get_allocated_width( m_pPreviewArea ) * iScale;
	const int iHeight = gtk_widget_get_allocated_height( m_pPreviewArea ) * iScale;
	if ( m_Preview.GetWidth() != iWidth || m_Preview.GetHeight() != iHeight )
	{
		m_Preview.Resize( iWidth, iHeight );
		m_PreviewPixels.assign( static_cast<size_t>( iWidth ) * iHeight, 0u );
	}
	GdkSeat* pSeat = gdk_display_get_default_seat( gdk_display_get_default() );
	int iX = 0;
	int iY = 0;
	GdkModifierType eButtons = static_cast<GdkModifierType>( 0 );
	gdk_window_get_device_position( gtk_widget_get_window( m_pPreviewArea ), gdk_seat_get_pointer( pSeat ), &iX, &iY, &eButtons );
	SEStepPreviewDesc Step;
	Step.m_pSettings = &m_Settings;
	Step.m_vCursor = { static_cast<float>( iX * iScale ), static_cast<float>( iY * iScale ) };
	Step.m_bButtonDown = ( eButtons & GDK_BUTTON1_MASK ) != 0;
	Step.m_fDpiScale = static_cast<float>( iScale );
	m_Preview.Step( &Step );
	m_Preview.CopyPixels( m_PreviewPixels.data() );
	cairo_surface_t* pSurface = cairo_image_surface_create_for_data( reinterpret_cast<unsigned char*>( m_PreviewPixels.data() ), CAIRO_FORMAT_RGB24, iWidth, iHeight, iWidth * 4 );
	cairo_surface_set_device_scale( pSurface, iScale, iScale );
	cairo_set_source_surface( _pCairo, pSurface, 0.0, 0.0 );
	cairo_paint( _pCairo );
	// done with our pixels, whoever still holds it
	cairo_surface_finish( pSurface );
	cairo_surface_destroy( pSurface );
}

SECreatureSettings* SEMainWindow::GetCreature()
{
	return m_Settings.m_iMode < eSECreature_Count ? &m_Settings.m_Creatures[ m_Settings.m_iMode ] : nullptr;
}

void SEMainWindow::ShowMode()
{
	if ( m_iShownMode == m_Settings.m_iMode )
	{
		return;
	}
	m_iShownMode = m_Settings.m_iMode;
	const bool bOneKind = GetCreature() != nullptr;
	gtk_combo_box_set_active( GTK_COMBO_BOX( m_pChoices[ eSEChoice_Mode ] ), m_iShownMode );
	gtk_stack_set_visible_child_name( GTK_STACK( m_pTypesStack ), bOneKind ? "types" : "hint" );
	gtk_widget_set_sensitive( m_pPickColor, bOneKind );
	gtk_widget_set_sensitive( m_pTypesLabel, bOneKind );
	for ( int i = 0; i < eSESlider_Volume; ++i )
	{
		gtk_widget_set_sensitive( m_pSliders[ i ], bOneKind );
		gtk_widget_set_sensitive( m_pSliderLabels[ i ], bOneKind );
	}
	for ( int i = eSEChoice_Colors; i < eSEChoice_Total; ++i )
	{
		gtk_widget_set_sensitive( m_pChoices[ i ], bOneKind );
		gtk_widget_set_sensitive( m_pChoiceLabels[ i ], bOneKind );
	}
	gtk_widget_set_visible( m_pMoreItem, bOneKind );
	gtk_widget_set_visible( m_pFewerItem, bOneKind );
	if ( !bOneKind )
	{
		return;
	}
	const SECreatureTexts* pTexts = SECreatureTexts::Get( m_iShownMode );
	for ( int i = 0; i < SECreatureSettings::s_iMaxTypes; ++i )
	{
		const bool bUsed = i < pTexts->m_iTypes;
		gtk_widget_set_visible( m_pTypes[ i ], bUsed );
		gtk_button_set_label( GTK_BUTTON( m_pTypes[ i ] ), bUsed ? SEMakeText( SECreatureTexts::GetTypeName( m_iShownMode, i ) ).c_str() : "" );
	}
	gtk_label_set_text( GTK_LABEL( m_pSliderLabels[ eSESlider_Habit ] ), SEMakeText( pTexts->m_wszHabit ).c_str() );
	gtk_menu_item_set_label( GTK_MENU_ITEM( m_pMoreItem ), SEMakeText( pTexts->m_wszMore ).c_str() );
	gtk_menu_item_set_label( GTK_MENU_ITEM( m_pFewerItem ), SEMakeText( pTexts->m_wszFewer ).c_str() );
	const auto Fill = [ this ]( int _iChoice, const wchar_t* const* _pTexts, int _iTexts )
	{
		GtkComboBoxText* pChoice = GTK_COMBO_BOX_TEXT( m_pChoices[ _iChoice ] );
		gtk_combo_box_text_remove_all( pChoice );
		for ( int i = 0; i < _iTexts; ++i )
		{
			gtk_combo_box_text_append_text( pChoice, SEMakeText( _pTexts[ i ] ).c_str() );
		}
	};
	Fill( eSEChoice_Colors, pTexts->m_pColors, eSEColors_Count );
	Fill( eSEChoice_Movement, pTexts->m_wszMovements, SECreatureSettings::s_iMovements );
	Fill( eSEChoice_Mouse, pTexts->m_pMouse, eSEMouse_Count );
}

void SEMainWindow::ShowSettings()
{
	m_bShowing = true;
	ShowMode();
	const auto Show = [ this ]( int _iSlider, int _iValue, const std::string& _Text )
	{
		gtk_range_set_value( GTK_RANGE( m_pSliders[ _iSlider ] ), _iValue );
		gtk_label_set_text( GTK_LABEL( m_pValues[ _iSlider ] ), _Text.c_str() );
	};
	Show( eSESlider_Volume, m_Settings.m_iVolume, m_Settings.m_iVolume == 0 ? "off" : std::to_string( m_Settings.m_iVolume ) );
	const SECreatureSettings* pCreature = GetCreature();
	if ( pCreature != nullptr )
	{
		Show( eSESlider_Count, pCreature->m_iCount, std::to_string( pCreature->m_iCount ) );
		Show( eSESlider_Size, pCreature->m_iSize, std::to_string( pCreature->m_iSize ) + "%" );
		Show( eSESlider_Activity, pCreature->m_iActivity, std::to_string( pCreature->m_iActivity ) );
		Show( eSESlider_Habit, pCreature->m_iHabit, pCreature->m_iHabit == 0 ? "never" : std::to_string( pCreature->m_iHabit ) );
		gtk_combo_box_set_active( GTK_COMBO_BOX( m_pChoices[ eSEChoice_Colors ] ), pCreature->m_iColors );
		gtk_combo_box_set_active( GTK_COMBO_BOX( m_pChoices[ eSEChoice_Movement ] ), pCreature->m_iMovement );
		gtk_combo_box_set_active( GTK_COMBO_BOX( m_pChoices[ eSEChoice_Mouse ] ), pCreature->m_iMouse );
		for ( int i = 0; i < SECreatureSettings::s_iMaxTypes; ++i )
		{
			gtk_toggle_button_set_active( GTK_TOGGLE_BUTTON( m_pTypes[ i ] ), ( pCreature->m_iTypes >> i & 1 ) != 0 );
		}
	}
	for ( int i = 0; i < eSESlider_Volume && pCreature == nullptr; ++i )
	{
		gtk_label_set_text( GTK_LABEL( m_pValues[ i ] ), "" );
	}
	m_bShowing = false;
}

void SEMainWindow::ReadSettings()
{
	if ( m_bShowing )
	{
		return;
	}
	const auto GetSlider = [ this ]( int _iSlider )
	{
		return static_cast<int>( gtk_range_get_value( GTK_RANGE( m_pSliders[ _iSlider ] ) ) + 0.5 );
	};
	const auto GetChoice = [ this ]( int _iChoice )
	{
		return (std::max)( gtk_combo_box_get_active( GTK_COMBO_BOX( m_pChoices[ _iChoice ] ) ), 0 );
	};
	m_Settings.m_iVolume = GetSlider( eSESlider_Volume );
	SECreatureSettings* pCreature = GetCreature();
	if ( pCreature != nullptr )
	{
		pCreature->m_iCount = GetSlider( eSESlider_Count );
		pCreature->m_iSize = GetSlider( eSESlider_Size );
		pCreature->m_iActivity = GetSlider( eSESlider_Activity );
		pCreature->m_iHabit = GetSlider( eSESlider_Habit );
		pCreature->m_iColors = GetChoice( eSEChoice_Colors );
		pCreature->m_iMovement = GetChoice( eSEChoice_Movement );
		pCreature->m_iMouse = GetChoice( eSEChoice_Mouse );
		int iTypes = 0;
		for ( int i = 0; i < SECreatureTexts::Get( m_Settings.m_iMode )->m_iTypes; ++i )
		{
			iTypes |= gtk_toggle_button_get_active( GTK_TOGGLE_BUTTON( m_pTypes[ i ] ) ) ? 1 << i : 0;
		}
		// the last type cannot be turned off
		pCreature->m_iTypes = iTypes != 0 ? iTypes : pCreature->m_iTypes;
	}
	// the controls held the old mode's settings until here
	m_Settings.m_iMode = GetChoice( eSEChoice_Mode );
	ApplySettings();
}

void SEMainWindow::ApplySettings()
{
	ShowSettings();
	SESettingsStore::Save( &m_Settings );
	m_Bugs.SetSettings( &m_Settings );
}

void SEMainWindow::ResetToDefaults()
{
	const SEBugsSettings Defaults;
	for ( int i = 0; i < eSECreature_Count; ++i )
	{
		if ( m_Settings.m_iMode == i || ( m_Settings.m_iMode == eSEBugsMode_Together && i < eSECreature_BugCount ) )
		{
			m_Settings.m_Creatures[ i ] = Defaults.m_Creatures[ i ];
		}
	}
	m_Settings.m_iVolume = Defaults.m_iVolume;
	ApplySettings();
}

void SEMainWindow::ChangeCount( int _iDirection )
{
	SECreatureSettings* pCreature = GetCreature();
	if ( pCreature != nullptr )
	{
		const int iCount = pCreature->m_iCount + _iDirection * SECreatureTexts::Get( m_Settings.m_iMode )->m_iStep;
		pCreature->m_iCount = std::clamp( iCount, 0, SECreatureSettings::s_iMaxCount );
		ApplySettings();
	}
}

void SEMainWindow::ChangeSignIn()
{
	const bool bWanted = gtk_toggle_button_get_active( GTK_TOGGLE_BUTTON( m_pSignIn ) );
	if ( bWanted == SESettingsStore::StartsAtSignIn() )
	{
		return;
	}
	SESettingsStore::SetStartsAtSignIn( bWanted );
	// goes back when it did not work
	gtk_toggle_button_set_active( GTK_TOGGLE_BUTTON( m_pSignIn ), SESettingsStore::StartsAtSignIn() );
}

void SEMainWindow::PickColor()
{
	SECreatureSettings* pCreature = GetCreature();
	if ( pCreature == nullptr )
	{
		return;
	}
	const int iColor = pCreature->m_iCustomColor;
	GtkWidget* pDialog = gtk_color_chooser_dialog_new( "Pick color", GTK_WINDOW( m_pWindow ) );
	gtk_color_chooser_set_use_alpha( GTK_COLOR_CHOOSER( pDialog ), FALSE );
	GdkRGBA Color = { ( iColor >> 16 & 0xFF ) / 255.0, ( iColor >> 8 & 0xFF ) / 255.0, ( iColor & 0xFF ) / 255.0, 1.0 };
	gtk_color_chooser_set_rgba( GTK_COLOR_CHOOSER( pDialog ), &Color );
	const int iAnswer = gtk_dialog_run( GTK_DIALOG( pDialog ) );
	gtk_color_chooser_get_rgba( GTK_COLOR_CHOOSER( pDialog ), &Color );
	gtk_widget_destroy( pDialog );
	// the tray may have changed something meanwhile, but never the mode
	if ( iAnswer == GTK_RESPONSE_OK )
	{
		const auto GetByte = []( double _fPart ) { return static_cast<int>( std::clamp( _fPart, 0.0, 1.0 ) * 255.0 + 0.5 ); };
		pCreature->m_iCustomColor = GetByte( Color.red ) << 16 | GetByte( Color.green ) << 8 | GetByte( Color.blue );
		pCreature->m_iColors = eSEColors_Custom;
		ApplySettings();
	}
}

void SEMainWindow::SetRunning( bool _bRunning )
{
	if ( _bRunning )
	{
		m_Bugs.Start();
	}
	else
	{
		m_Bugs.Stop();
	}
	SESettingsStore::SetRunning( _bRunning );
	m_Detail.clear();
	ShowState();
}

void SEMainWindow::GrabTool( int _iTool )
{
	if ( !m_Bugs.IsRunning() )
	{
		SetRunning( true );
	}
	m_Bugs.TakeTool( _iTool );
}

void SEMainWindow::ShowDetail( const char* _szDetail )
{
	m_Detail = m_Bugs.IsRunning() ? _szDetail : "";
	ShowState();
}

void SEMainWindow::ShowState()
{
	const bool bRunning = m_Bugs.IsRunning();
	std::string State = bRunning ? "On. Closing this window keeps it going in the tray." : "Off. Press Start to let it loose on your desktop. Closing this window leaves it in the tray.";
	if ( !m_bHasTray )
	{
		State = bRunning ? "On. Closing this window keeps it going. Start the app again to get the window back."
			: "Off. Press Start to let it loose on your desktop. After closing this window, start the app again to get it back.";
	}
	gtk_label_set_text( GTK_LABEL( m_pStatus ), m_Detail.empty() ? State.c_str() : m_Detail.c_str() );
	gtk_button_set_label( GTK_BUTTON( m_pToggle ), bRunning ? "Stop" : "Start" );
	gtk_menu_item_set_label( GTK_MENU_ITEM( m_pToggleItem ), bRunning ? "Stop" : "Start" );
}
