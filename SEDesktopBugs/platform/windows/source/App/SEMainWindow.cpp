// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <string>
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <SEVersion.h>
#include <App/SECreatureTexts.h>
#include <App/SEMainWindow.h>
#include <App/SESettingsStore.h>

#pragma comment( linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"" )

namespace SEMainWindowConstants
{
	static const wchar_t* const s_wszTitle = L"SE Desktop Bugs";
	static const wchar_t* const s_wszTitleAndVersion = L"SE Desktop Bugs " SEDESKTOPBUGS_VERSION_TEXT;
	static constexpr UINT s_uiTrayMessage = WM_APP + 1;
	/// wParam: whether the desktop can be drawn on
	static constexpr UINT s_uiScreenMessage = WM_APP + 2;
	static constexpr UINT s_uiToolMessage = WM_APP + 9;
	static constexpr UINT_PTR s_uiPreviewTimer = 1;

	enum eSEControl : int
	{
		eSEControl_Status = 100,
		eSEControl_Toggle,
		eSEControl_Mode,
		eSEControl_Count,
		eSEControl_Size,
		eSEControl_Activity,
		eSEControl_Habit,
		eSEControl_Colors,
		eSEControl_PickColor,
		eSEControl_Movement,
		eSEControl_Mouse,
		eSEControl_Screenshots,
		eSEControl_SignIn,
		eSEControl_Defaults,
		eSEControl_Volume,
		eSEControl_Open,
		eSEControl_More,
		eSEControl_Fewer,
		eSEControl_Quit,
		eSEControl_Hammer,
		eSEControl_Drill,
		eSEControl_Racket,
		eSEControl_Material,
		/// in the window; the one in the tray menu is eSEControl_SwitchMaterial
		eSEControl_MaterialOn,
		eSEControl_SwitchMaterial,
		eSEControl_Strength,
		eSEControl_MouseLight,
		/// says where the settings are when all kinds are out together
		eSEControl_Hint,
		/// up to SECreatureSettings::s_iMaxTypes
		eSEControl_Types = 200,
		/// added to a slider's id for the number beside it
		eSEControl_Values = 300,
		/// added to a control's id for the label before it
		eSEControl_Labels = 400
	};

	static COLORREF ToColorRef( int _iRgb )
	{
		return RGB( ( _iRgb >> 16 ) & 0xFF, ( _iRgb >> 8 ) & 0xFF, _iRgb & 0xFF );
	}
}

using namespace SEMainWindowConstants;

int SEMainWindow::Run( bool _bInTray )
{
	const INITCOMMONCONTROLSEX Common = { sizeof( Common ), ICC_BAR_CLASSES | ICC_STANDARD_CLASSES };
	InitCommonControlsEx( &Common );
	SESettingsStore::Load( &m_Settings );

	const HINSTANCE hInstance = GetModuleHandleW( nullptr );
	WNDCLASSW Type = {};
	Type.lpfnWndProc = Procedure;
	Type.hInstance = hInstance;
	Type.lpszClassName = s_wszWindowClass;
	Type.hCursor = LoadCursorW( nullptr, IDC_ARROW );
	Type.hbrBackground = GetSysColorBrush( COLOR_WINDOW );
	RegisterClassW( &Type );
	CreateWindowExW( 0, s_wszWindowClass, s_wszTitle, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
		100, 100, nullptr, nullptr, hInstance, this );
	if ( m_hWnd == nullptr )
	{
		return 1;
	}

	const HWND hWnd = m_hWnd;
	m_Bugs.Initialize( [ hWnd ]( bool _bOnScreen )
	{
		PostMessageW( hWnd, s_uiScreenMessage, _bOnScreen, 0 );
	}, [ hWnd ]( int _iTool )
	{
		PostMessageW( hWnd, s_uiToolMessage, static_cast<WPARAM>( _iTool ), 0 );
	} );
	m_Bugs.SetSettings( &m_Settings );
	SetRunning( SESettingsStore::WasRunning() );
	if ( !_bInTray )
	{
		ShowWindow( m_hWnd, SW_SHOWNORMAL );
	}

	MSG Message = {};
	while ( GetMessageW( &Message, nullptr, 0, 0 ) > 0 )
	{
		if ( !IsDialogMessageW( m_hWnd, &Message ) )
		{
			TranslateMessage( &Message );
			DispatchMessageW( &Message );
		}
	}
	return 0;
}

LRESULT CALLBACK SEMainWindow::Procedure( HWND _hWnd, UINT _uiMessage, WPARAM _wParam, LPARAM _lParam )
{
	if ( _uiMessage == WM_NCCREATE )
	{
		SEMainWindow* pCreated = static_cast<SEMainWindow*>( reinterpret_cast<CREATESTRUCTW*>( _lParam )->lpCreateParams );
		pCreated->m_hWnd = _hWnd;
		SetWindowLongPtrW( _hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>( pCreated ) );
	}
	SEMainWindow* pWindow = reinterpret_cast<SEMainWindow*>( GetWindowLongPtrW( _hWnd, GWLP_USERDATA ) );
	return pWindow != nullptr ? pWindow->Handle( _uiMessage, _wParam, _lParam ) : DefWindowProcW( _hWnd, _uiMessage, _wParam, _lParam );
}

LRESULT SEMainWindow::Handle( UINT _uiMessage, WPARAM _wParam, LPARAM _lParam )
{
	if ( _uiMessage == m_uiTaskbarCreated && m_uiTaskbarCreated != 0 )
	{
		// Explorer restarted and forgot every icon
		AddTrayIcon();
		return 0;
	}

	switch ( _uiMessage )
	{
	case WM_CREATE:
		LoadIcons();
		CreateControls();
		m_uiTaskbarCreated = RegisterWindowMessageW( L"TaskbarCreated" );
		AddTrayIcon();
		SetTimer( m_hWnd, s_uiPreviewTimer, 33, nullptr );
		return 0;
	case WM_DPICHANGED:
		LoadIcons();
		LayOut();
		return 0;
	case WM_PAINT:
		PaintBanner();
		return 0;
	case WM_CTLCOLORSTATIC:
		SetBkMode( reinterpret_cast<HDC>( _wParam ), TRANSPARENT );
		return reinterpret_cast<LRESULT>( GetSysColorBrush( COLOR_WINDOW ) );
	case WM_HSCROLL:
		ReadSettings();
		return 0;
	case WM_COMMAND:
		Command( LOWORD( _wParam ), HIWORD( _wParam ) );
		return 0;
	case WM_TIMER:
		if ( IsWindowVisible( m_hWnd ) && !IsIconic( m_hWnd ) )
		{
			StepPreview();
			const HDC hDc = GetDC( m_hWnd );
			PaintPreview( hDc );
			ReleaseDC( m_hWnd, hDc );
		}
		return 0;
	case s_uiScreenMessage:
		if ( m_Bugs.IsRunning() )
		{
			ShowState( _wParam != 0 ? nullptr : L"Waiting for the screen. It starts when Windows lets the app draw on it." );
		}
		return 0;
	case s_uiToolMessage:
		ShowState( _wParam != eSETool_None ? L"Click to hit, or hold the button down. The wheel changes tools, the right button or Esc puts them away." : nullptr );
		return 0;
	case s_uiTrayMessage:
		if ( LOWORD( _lParam ) == WM_LBUTTONUP )
		{
			ShowWindowNow();
		}
		else if ( LOWORD( _lParam ) == WM_RBUTTONUP )
		{
			ShowTrayMenu();
		}
		return 0;
	case WM_CLOSE:
		// only Quit ends the app
		ShowWindow( m_hWnd, SW_HIDE );
		return 0;
	case WM_DESTROY:
		Destroy();
		PostQuitMessage( 0 );
		return 0;
	}
	return DefWindowProcW( m_hWnd, _uiMessage, _wParam, _lParam );
}

void SEMainWindow::Destroy()
{
	NOTIFYICONDATAW Icon = GetTrayIcon();
	Shell_NotifyIconW( NIM_DELETE, &Icon );
	m_Bugs.Stop();
	DeleteObject( m_hNormalFont );
	DeleteObject( m_hLargeFont );
	DestroyIcon( m_hBannerIcon );
}

HWND SEMainWindow::AddControl( const SEControlDesc* _pDesc )
{
	const HWND hControl = CreateWindowExW( 0, _pDesc->m_wszType, _pDesc->m_wszText, WS_CHILD | WS_VISIBLE | _pDesc->m_uiStyle, 0, 0, 0, 0, m_hWnd,
		reinterpret_cast<HMENU>( static_cast<INT_PTR>( _pDesc->m_iId ) ), nullptr, nullptr );
	m_Controls[ m_iControls ] = hControl;
	m_ControlAreas[ m_iControls ] = _pDesc->m_Area;
	++m_iControls;
	return hControl;
}

void SEMainWindow::AddLabel( int _iId, const wchar_t* _wszText, int _iY )
{
	SEControlDesc Label;
	Label.m_wszType = L"STATIC";
	Label.m_wszText = _wszText;
	Label.m_iId = _iId + eSEControl_Labels;
	Label.m_Area = { 20, _iY + 3, 108, _iY + 24 };
	AddControl( &Label );
}

void SEMainWindow::AddSlider( int _iId, const wchar_t* _wszText, int _iY )
{
	// the label comes first: screen readers name a slider after the text before it
	AddLabel( _iId, _wszText, _iY );
	SEControlDesc Slider;
	Slider.m_wszType = TRACKBAR_CLASSW;
	Slider.m_wszText = _wszText;
	Slider.m_uiStyle = WS_TABSTOP | TBS_HORZ | TBS_NOTICKS;
	Slider.m_iId = _iId;
	Slider.m_Area = { 104, _iY, 364, _iY + 26 };
	AddControl( &Slider );

	SEControlDesc Value;
	Value.m_wszType = L"STATIC";
	Value.m_uiStyle = SS_RIGHT;
	Value.m_iId = _iId + eSEControl_Values;
	Value.m_Area = { 364, _iY + 3, 420, _iY + 24 };
	AddControl( &Value );
}

void SEMainWindow::AddChoice( int _iId, const wchar_t* _wszText, int _iY )
{
	AddLabel( _iId, _wszText, _iY );
	SEControlDesc Choice;
	Choice.m_wszType = L"COMBOBOX";
	Choice.m_uiStyle = WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST;
	Choice.m_iId = _iId;
	Choice.m_Area = { 110, _iY, _iId == eSEControl_Colors ? 324 : 420, _iY + 240 };
	AddControl( &Choice );
}

void SEMainWindow::AddCheck( int _iId, const wchar_t* _wszText, const RECT* _pArea )
{
	SEControlDesc Check;
	Check.m_wszType = L"BUTTON";
	Check.m_wszText = _wszText;
	Check.m_uiStyle = WS_TABSTOP | BS_AUTOCHECKBOX;
	Check.m_iId = _iId;
	Check.m_Area = *_pArea;
	AddControl( &Check );
}

void SEMainWindow::CreateControls()
{
	SEControlDesc Status;
	Status.m_wszType = L"STATIC";
	Status.m_uiStyle = SS_NOPREFIX;
	Status.m_iId = eSEControl_Status;
	Status.m_Area = { 20, 142, 420, 182 };
	AddControl( &Status );

	SEControlDesc Button;
	Button.m_wszType = L"BUTTON";
	Button.m_uiStyle = WS_TABSTOP | BS_DEFPUSHBUTTON;
	Button.m_iId = eSEControl_Toggle;
	Button.m_Area = { 20, 186, 132, 230 };
	AddControl( &Button );
	Button.m_uiStyle = WS_TABSTOP;
	Button.m_wszText = L"Hammer";
	Button.m_iId = eSEControl_Hammer;
	Button.m_Area = { 140, 186, 228, 230 };
	AddControl( &Button );
	Button.m_wszText = L"Drill";
	Button.m_iId = eSEControl_Drill;
	Button.m_Area = { 236, 186, 324, 230 };
	AddControl( &Button );
	Button.m_wszText = L"Fly racket";
	Button.m_iId = eSEControl_Racket;
	Button.m_Area = { 332, 186, 420, 230 };
	AddControl( &Button );

	AddChoice( eSEControl_Mode, L"Mode", 246 );
	AddLabel( eSEControl_Types, L"Types", 280 );
	for ( int i = 0; i < SECreatureSettings::s_iMaxTypes; ++i )
	{
		const int iLeft = i % 2 == 0 ? 110 : 270;
		const int iTop = 282 + i / 2 * 24;
		const RECT Area = { iLeft, iTop, iLeft + 150, iTop + 22 };
		AddCheck( eSEControl_Types + i, L"", &Area );
	}
	SEControlDesc Hint;
	Hint.m_wszType = L"STATIC";
	Hint.m_wszText = L"Every bug is out. Pick one kind above to change its settings. Spiders hunt the ants and flies.";
	Hint.m_iId = eSEControl_Hint;
	Hint.m_Area = { 110, 283, 420, 350 };
	AddControl( &Hint );
	AddSlider( eSEControl_Count, L"Number", 358 );
	AddSlider( eSEControl_Size, L"Size", 386 );
	AddSlider( eSEControl_Activity, L"Activity", 414 );
	AddSlider( eSEControl_Habit, L"", 442 );
	AddChoice( eSEControl_Colors, L"Colors", 472 );
	Button.m_wszText = L"Pick color...";
	Button.m_uiStyle = WS_TABSTOP;
	Button.m_iId = eSEControl_PickColor;
	Button.m_Area = { 330, 471, 420, 498 };
	AddControl( &Button );
	AddChoice( eSEControl_Movement, L"Movement", 502 );
	AddChoice( eSEControl_Mouse, L"Mouse", 532 );
	// its check box is the label
	const RECT MaterialOn = { 20, 563, 108, 585 };
	AddCheck( eSEControl_MaterialOn, L"Material", &MaterialOn );
	SEControlDesc Material;
	Material.m_wszType = L"COMBOBOX";
	Material.m_uiStyle = WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST;
	Material.m_iId = eSEControl_Material;
	Material.m_Area = { 110, 562, 230, 802 };
	AddControl( &Material );
	AddSlider( eSEControl_Strength, L"Strength", 562 );
	// beside the choice
	m_ControlAreas[ m_iControls - 3 ].left = 238;
	m_ControlAreas[ m_iControls - 3 ].right = 292;
	m_ControlAreas[ m_iControls - 2 ].left = 290;
	m_ControlAreas[ m_iControls - 2 ].right = 380;
	m_ControlAreas[ m_iControls - 1 ].left = 380;
	const RECT MouseLight = { 300, 596, 420, 618 };
	AddCheck( eSEControl_MouseLight, L"Light at mouse", &MouseLight );
	const RECT Screenshots = { 20, 596, 292, 618 };
	AddCheck( eSEControl_Screenshots, L"Show it in screenshots and recordings", &Screenshots );
	const RECT SignIn = { 20, 622, 322, 644 };
	AddCheck( eSEControl_SignIn, L"Start with Windows, with these settings", &SignIn );
	Button.m_wszText = L"Quit";
	Button.m_iId = eSEControl_Quit;
	Button.m_Area = { 330, 620, 420, 647 };
	AddControl( &Button );
	Button.m_wszText = L"Reset to defaults";
	Button.m_iId = eSEControl_Defaults;
	Button.m_Area = { 20, 652, 160, 682 };
	AddControl( &Button );
	AddSlider( eSEControl_Volume, L"Sound", 654 );
	// beside the button
	m_ControlAreas[ m_iControls - 3 ].left = 184;
	m_ControlAreas[ m_iControls - 3 ].right = 232;
	m_ControlAreas[ m_iControls - 2 ].left = 230;

	const struct
	{
		int m_iId;
		int m_iMin;
		int m_iMax;
	} Ranges[] = {
		{ eSEControl_Count, 0, SECreatureSettings::s_iMaxCount },
		{ eSEControl_Size, SECreatureSettings::s_iMinSize, SECreatureSettings::s_iMaxSize },
		{ eSEControl_Activity, 0, 100 },
		{ eSEControl_Habit, 0, 100 },
		{ eSEControl_Volume, 0, 100 },
		{ eSEControl_Strength, 0, 100 },
	};
	for ( const auto& Range : Ranges )
	{
		SendDlgItemMessageW( m_hWnd, Range.m_iId, TBM_SETRANGEMIN, FALSE, Range.m_iMin );
		SendDlgItemMessageW( m_hWnd, Range.m_iId, TBM_SETRANGEMAX, FALSE, Range.m_iMax );
		SendDlgItemMessageW( m_hWnd, Range.m_iId, TBM_SETPAGESIZE, 0, 10 );
	}

	// in the order of the enums
	const struct
	{
		int m_iId;
		const wchar_t* m_wszText;
	} Choices[] = {
		{ eSEControl_Mode, SECreatureTexts::Get( eSECreature_Ants )->m_wszName },
		{ eSEControl_Mode, SECreatureTexts::Get( eSECreature_Spiders )->m_wszName },
		{ eSEControl_Mode, SECreatureTexts::Get( eSECreature_Cockroaches )->m_wszName },
		{ eSEControl_Mode, SECreatureTexts::Get( eSECreature_Flies )->m_wszName },
		{ eSEControl_Mode, SECreatureTexts::Get( eSECreature_Blood )->m_wszName },
		{ eSEControl_Mode, SECreatureTexts::Get( eSECreature_Rain )->m_wszName },
		{ eSEControl_Mode, SECreatureTexts::Get( eSECreature_Cracks )->m_wszName },
		{ eSEControl_Mode, L"All bugs together" },
		{ eSEControl_Material, L"Brushed metal" },
		{ eSEControl_Material, L"Wood" },
		{ eSEControl_Material, L"Water" },
		{ eSEControl_Material, L"Water and toys" },
	};
	for ( const auto& Choice : Choices )
	{
		SendDlgItemMessageW( m_hWnd, Choice.m_iId, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>( Choice.m_wszText ) );
	}

	LayOut();
	ShowSettings();
	CheckDlgButton( m_hWnd, eSEControl_SignIn, SESettingsStore::StartsAtSignIn() ? BST_CHECKED : BST_UNCHECKED );
}

HFONT SEMainWindow::MakeFont( int _iSize, int _iWeight ) const
{
	return CreateFontW( -Scaled( _iSize ), 0, 0, 0, _iWeight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
		CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI" );
}

void SEMainWindow::LayOut()
{
	const HFONT hOldNormal = m_hNormalFont;
	const HFONT hOldLarge = m_hLargeFont;
	m_hNormalFont = MakeFont( 14, FW_NORMAL );
	m_hLargeFont = MakeFont( 18, FW_SEMIBOLD );
	for ( int i = 0; i < m_iControls; ++i )
	{
		const RECT* pArea = &m_ControlAreas[ i ];
		const HFONT hFont = GetDlgCtrlID( m_Controls[ i ] ) == eSEControl_Toggle ? m_hLargeFont : m_hNormalFont;
		SetWindowPos( m_Controls[ i ], nullptr, Scaled( pArea->left ), Scaled( pArea->top ), Scaled( pArea->right - pArea->left ),
			Scaled( pArea->bottom - pArea->top ), SWP_NOZORDER | SWP_NOACTIVATE );
		SendMessageW( m_Controls[ i ], WM_SETFONT, reinterpret_cast<WPARAM>( hFont ), TRUE );
	}

	RECT Size = { 0, 0, Scaled( s_iWidth ), Scaled( s_iHeight ) };
	AdjustWindowRectExForDpi( &Size, static_cast<DWORD>( GetWindowLongW( m_hWnd, GWL_STYLE ) ), FALSE, 0, GetDpiForWindow( m_hWnd ) );
	SetWindowPos( m_hWnd, nullptr, 0, 0, Size.right - Size.left, Size.bottom - Size.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE );
	const RECT Preview = GetPreviewArea();
	m_Preview.Resize( Preview.right - Preview.left, Preview.bottom - Preview.top );
	DeleteObject( hOldNormal );
	DeleteObject( hOldLarge );
	InvalidateRect( m_hWnd, nullptr, TRUE );
}

int SEMainWindow::GetSlider( int _iId ) const
{
	return static_cast<int>( SendDlgItemMessageW( m_hWnd, _iId, TBM_GETPOS, 0, 0 ) );
}

int SEMainWindow::GetChoice( int _iId ) const
{
	return (std::max)( 0, static_cast<int>( SendDlgItemMessageW( m_hWnd, _iId, CB_GETCURSEL, 0, 0 ) ) );
}

bool SEMainWindow::IsChecked( int _iId ) const
{
	return IsDlgButtonChecked( m_hWnd, _iId ) == BST_CHECKED;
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
	SendDlgItemMessageW( m_hWnd, eSEControl_Mode, CB_SETCURSEL, m_iShownMode, 0 );
	ShowWindow( GetDlgItem( m_hWnd, eSEControl_Hint ), bOneKind ? SW_HIDE : SW_SHOWNA );
	EnableWindow( GetDlgItem( m_hWnd, eSEControl_PickColor ), bOneKind );
	static constexpr int s_iLabeled[] = { eSEControl_Types, eSEControl_Count, eSEControl_Size, eSEControl_Activity, eSEControl_Habit, eSEControl_Colors, eSEControl_Movement, eSEControl_Mouse };
	for ( const int iId : s_iLabeled )
	{
		EnableWindow( GetDlgItem( m_hWnd, iId ), bOneKind );
		EnableWindow( GetDlgItem( m_hWnd, iId + static_cast<int>( eSEControl_Labels ) ), bOneKind );
	}
	for ( int i = 0; i < SECreatureSettings::s_iMaxTypes; ++i )
	{
		const HWND hType = GetDlgItem( m_hWnd, eSEControl_Types + i );
		const bool bUsed = bOneKind && i < SECreatureTexts::Get( m_iShownMode )->m_iTypes;
		ShowWindow( hType, bUsed ? SW_SHOWNA : SW_HIDE );
		SetWindowTextW( hType, bUsed ? SECreatureTexts::GetTypeName( m_iShownMode, i ) : L"" );
	}

	if ( bOneKind )
	{
		const SECreatureTexts* pTexts = SECreatureTexts::Get( m_iShownMode );
		SetDlgItemTextW( m_hWnd, eSEControl_Habit + static_cast<int>( eSEControl_Labels ), pTexts->m_wszHabit );
		SetDlgItemTextW( m_hWnd, eSEControl_Habit, pTexts->m_wszHabit );
		const struct
		{
			int m_iId;
			const wchar_t* const* m_pTexts;
			int m_iTexts;
		} Lists[] = {
			{ eSEControl_Movement, pTexts->m_wszMovements, SECreatureSettings::s_iMovements },
			{ eSEControl_Colors, pTexts->m_pColors, eSEColors_Count },
			{ eSEControl_Mouse, pTexts->m_pMouse, eSEMouse_Count },
		};
		for ( const auto& List : Lists )
		{
			SendDlgItemMessageW( m_hWnd, List.m_iId, CB_RESETCONTENT, 0, 0 );
			for ( int i = 0; i < List.m_iTexts; ++i )
			{
				SendDlgItemMessageW( m_hWnd, List.m_iId, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>( List.m_pTexts[ i ] ) );
			}
		}
	}
}

void SEMainWindow::ShowSettings()
{
	ShowMode();
	CheckDlgButton( m_hWnd, eSEControl_Screenshots, m_Settings.m_bShowInScreenshots ? BST_CHECKED : BST_UNCHECKED );
	SendDlgItemMessageW( m_hWnd, eSEControl_Volume, TBM_SETPOS, TRUE, m_Settings.m_iVolume );
	SendDlgItemMessageW( m_hWnd, eSEControl_Material, CB_SETCURSEL, m_Settings.m_Material.m_iMaterial, 0 );
	SendDlgItemMessageW( m_hWnd, eSEControl_Strength, TBM_SETPOS, TRUE, m_Settings.m_Material.m_iStrength );
	CheckDlgButton( m_hWnd, eSEControl_MouseLight, m_Settings.m_Material.m_bMouseLight ? BST_CHECKED : BST_UNCHECKED );
	const bool bMaterial = m_Settings.m_Material.m_bOn;
	CheckDlgButton( m_hWnd, eSEControl_MaterialOn, bMaterial ? BST_CHECKED : BST_UNCHECKED );
	EnableWindow( GetDlgItem( m_hWnd, eSEControl_Material ), bMaterial );
	EnableWindow( GetDlgItem( m_hWnd, eSEControl_Strength ), bMaterial );
	EnableWindow( GetDlgItem( m_hWnd, eSEControl_MouseLight ), bMaterial );
	// the material is made from what the capture sees, so it must not see the material
	EnableWindow( GetDlgItem( m_hWnd, eSEControl_Screenshots ), !bMaterial );
	const SECreatureSettings* pCreature = GetCreature();
	if ( pCreature != nullptr )
	{
		SendDlgItemMessageW( m_hWnd, eSEControl_Count, TBM_SETPOS, TRUE, pCreature->m_iCount );
		SendDlgItemMessageW( m_hWnd, eSEControl_Size, TBM_SETPOS, TRUE, pCreature->m_iSize );
		SendDlgItemMessageW( m_hWnd, eSEControl_Activity, TBM_SETPOS, TRUE, pCreature->m_iActivity );
		SendDlgItemMessageW( m_hWnd, eSEControl_Habit, TBM_SETPOS, TRUE, pCreature->m_iHabit );
		SendDlgItemMessageW( m_hWnd, eSEControl_Colors, CB_SETCURSEL, pCreature->m_iColors, 0 );
		SendDlgItemMessageW( m_hWnd, eSEControl_Movement, CB_SETCURSEL, pCreature->m_iMovement, 0 );
		SendDlgItemMessageW( m_hWnd, eSEControl_Mouse, CB_SETCURSEL, pCreature->m_iMouse, 0 );
		for ( int i = 0; i < SECreatureSettings::s_iMaxTypes; ++i )
		{
			CheckDlgButton( m_hWnd, eSEControl_Types + i, ( pCreature->m_iTypes >> i & 1 ) != 0 ? BST_CHECKED : BST_UNCHECKED );
		}
	}
	ShowValues();
}

void SEMainWindow::ReadSettings()
{
	m_Settings.m_bShowInScreenshots = IsChecked( eSEControl_Screenshots );
	m_Settings.m_iVolume = GetSlider( eSEControl_Volume );
	m_Settings.m_Material.m_bOn = IsChecked( eSEControl_MaterialOn );
	m_Settings.m_Material.m_iMaterial = GetChoice( eSEControl_Material );
	m_Settings.m_Material.m_iStrength = GetSlider( eSEControl_Strength );
	m_Settings.m_Material.m_bMouseLight = IsChecked( eSEControl_MouseLight );
	SECreatureSettings* pCreature = GetCreature();
	if ( pCreature != nullptr )
	{
		pCreature->m_iCount = GetSlider( eSEControl_Count );
		pCreature->m_iSize = GetSlider( eSEControl_Size );
		pCreature->m_iActivity = GetSlider( eSEControl_Activity );
		pCreature->m_iHabit = GetSlider( eSEControl_Habit );
		pCreature->m_iColors = GetChoice( eSEControl_Colors );
		pCreature->m_iMovement = GetChoice( eSEControl_Movement );
		pCreature->m_iMouse = GetChoice( eSEControl_Mouse );
		int iTypes = 0;
		for ( int i = 0; i < SECreatureTexts::Get( m_Settings.m_iMode )->m_iTypes; ++i )
		{
			iTypes |= IsChecked( eSEControl_Types + i ) ? 1 << i : 0;
		}
		// the last type cannot be turned off
		pCreature->m_iTypes = iTypes != 0 ? iTypes : pCreature->m_iTypes;
	}
	// the controls held the old mode's settings until here
	m_Settings.m_iMode = GetChoice( eSEControl_Mode );
	ShowSettings();
	ApplySettings();
}

void SEMainWindow::ApplySettings()
{
	ShowValues();
	SESettingsStore::Save( &m_Settings );
	UpdateBugs();
}

void SEMainWindow::UpdateBugs()
{
	m_Bugs.SetSettings( &m_Settings );
	if ( m_Settings.m_bBugs || m_Settings.m_Material.m_bOn )
	{
		m_Bugs.Start();
	}
	else
	{
		m_Bugs.Stop();
	}
}

void SEMainWindow::SwitchMaterial()
{
	m_Settings.m_Material.m_bOn = !m_Settings.m_Material.m_bOn;
	ShowSettings();
	ApplySettings();
	ShowState( nullptr );
}

void SEMainWindow::ShowValues()
{
	const SECreatureSettings* pCreature = GetCreature();
	std::wstring Values[ 6 ];
	Values[ 4 ] = m_Settings.m_iVolume == 0 ? std::wstring( L"off" ) : std::to_wstring( m_Settings.m_iVolume );
	Values[ 5 ] = std::to_wstring( m_Settings.m_Material.m_iStrength );
	if ( pCreature != nullptr )
	{
		Values[ 0 ] = std::to_wstring( pCreature->m_iCount );
		Values[ 1 ] = std::to_wstring( pCreature->m_iSize ) + L"%";
		Values[ 2 ] = std::to_wstring( pCreature->m_iActivity );
		Values[ 3 ] = pCreature->m_iHabit == 0 ? std::wstring( L"never" ) : std::to_wstring( pCreature->m_iHabit );
	}
	static constexpr int s_iSliders[ 6 ] = { eSEControl_Count, eSEControl_Size, eSEControl_Activity, eSEControl_Habit, eSEControl_Volume, eSEControl_Strength };
	for ( int i = 0; i < 6; ++i )
	{
		SetDlgItemTextW( m_hWnd, s_iSliders[ i ] + static_cast<int>( eSEControl_Values ), Values[ i ].c_str() );
	}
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
	m_Settings.m_bShowInScreenshots = Defaults.m_bShowInScreenshots;
	m_Settings.m_iVolume = Defaults.m_iVolume;
	m_Settings.m_Material = Defaults.m_Material;
	ShowSettings();
	ApplySettings();
	ShowState( nullptr );
}

void SEMainWindow::ChangeCount( int _iDirection )
{
	SECreatureSettings* pCreature = GetCreature();
	if ( pCreature != nullptr )
	{
		const int iCount = pCreature->m_iCount + _iDirection * SECreatureTexts::Get( m_Settings.m_iMode )->m_iStep;
		pCreature->m_iCount = std::clamp( iCount, 0, SECreatureSettings::s_iMaxCount );
		ShowSettings();
		ApplySettings();
	}
}

void SEMainWindow::Command( int _iId, int _iNotification )
{
	if ( _iId >= eSEControl_Types && _iId < eSEControl_Types + SECreatureSettings::s_iMaxTypes )
	{
		ReadSettings();
		return;
	}

	switch ( _iId )
	{
	case eSEControl_Toggle:
		SetRunning( !m_Settings.m_bBugs );
		break;
	case eSEControl_Mode:
	case eSEControl_Colors:
	case eSEControl_Movement:
	case eSEControl_Mouse:
	case eSEControl_Material:
		if ( _iNotification == CBN_SELCHANGE )
		{
			ReadSettings();
		}
		break;
	case eSEControl_MaterialOn:
		ReadSettings();
		ShowState( nullptr );
		break;
	case eSEControl_SwitchMaterial:
		SwitchMaterial();
		break;
	case eSEControl_Screenshots:
	case eSEControl_MouseLight:
		ReadSettings();
		break;
	case eSEControl_PickColor:
		PickColor();
		break;
	case eSEControl_SignIn:
		SESettingsStore::SetStartsAtSignIn( IsChecked( eSEControl_SignIn ) );
		// shows what became of it
		CheckDlgButton( m_hWnd, eSEControl_SignIn, SESettingsStore::StartsAtSignIn() ? BST_CHECKED : BST_UNCHECKED );
		break;
	case eSEControl_Defaults:
		ResetToDefaults();
		break;
	case eSEControl_More:
		ChangeCount( 1 );
		break;
	case eSEControl_Fewer:
		ChangeCount( -1 );
		break;
	case eSEControl_Open:
		ShowWindowNow();
		break;
	case eSEControl_Hammer:
		GrabTool( eSETool_Hammer );
		break;
	case eSEControl_Drill:
		GrabTool( eSETool_Drill );
		break;
	case eSEControl_Racket:
		GrabTool( eSETool_Racket );
		break;
	case eSEControl_Quit:
		DestroyWindow( m_hWnd );
		break;
	}
}

void SEMainWindow::PickColor()
{
	SECreatureSettings* pCreature = GetCreature();
	if ( pCreature == nullptr )
	{
		return;
	}
	static COLORREF s_Custom[ 16 ] = {};
	CHOOSECOLORW Choose = {};
	Choose.lStructSize = sizeof( Choose );
	Choose.hwndOwner = m_hWnd;
	Choose.rgbResult = ToColorRef( pCreature->m_iCustomColor );
	Choose.lpCustColors = s_Custom;
	Choose.Flags = CC_RGBINIT | CC_FULLOPEN;
	if ( ChooseColorW( &Choose ) )
	{
		pCreature->m_iCustomColor = GetRValue( Choose.rgbResult ) << 16 | GetGValue( Choose.rgbResult ) << 8 | GetBValue( Choose.rgbResult );
		pCreature->m_iColors = eSEColors_Custom;
		ShowSettings();
		ApplySettings();
	}
}

void SEMainWindow::SetRunning( bool _bRunning )
{
	m_Settings.m_bBugs = _bRunning;
	UpdateBugs();
	SESettingsStore::SetRunning( _bRunning );
	ShowState( nullptr );
}

void SEMainWindow::GrabTool( int _iTool )
{
	if ( !m_Settings.m_bBugs )
	{
		SetRunning( true );
	}
	m_Bugs.TakeTool( _iTool );
}

void SEMainWindow::ShowState( const wchar_t* _wszDetail )
{
	const bool bRunning = m_Settings.m_bBugs;
	const wchar_t* wszOff = m_Settings.m_Material.m_bOn ? L"The bugs are off, the material is on. Closing this window keeps it on; untick Material to take it away." : L"Off. Press Start to let it loose on your desktop. Closing this window leaves it in the tray.";
	const wchar_t* wszState = bRunning ? L"On. Closing this window keeps it going in the tray." : wszOff;
	SetDlgItemTextW( m_hWnd, eSEControl_Status, _wszDetail != nullptr ? _wszDetail : wszState );
	SetDlgItemTextW( m_hWnd, eSEControl_Toggle, bRunning ? L"Stop" : L"Start" );
	InvalidateRect( GetDlgItem( m_hWnd, eSEControl_Status ), nullptr, TRUE );
}

RECT SEMainWindow::GetPreviewArea() const
{
	return { 0, Scaled( 60 ), Scaled( s_iWidth ), Scaled( 130 ) };
}

void SEMainWindow::StepPreview()
{
	const RECT Area = GetPreviewArea();
	POINT Cursor = {};
	GetCursorPos( &Cursor );
	ScreenToClient( m_hWnd, &Cursor );
	SEStepPreviewDesc Step;
	Step.m_pSettings = &m_Settings;
	Step.m_vCursor.x = static_cast<float>( Cursor.x - Area.left );
	Step.m_vCursor.y = static_cast<float>( Cursor.y - Area.top );
	Step.m_bButtonDown = SEDesktop::IsButtonDown();
	Step.m_fDpiScale = GetDpiForWindow( m_hWnd ) / 96.0f;
	m_Preview.Step( &Step );
}

void SEMainWindow::PaintPreview( HDC _hDc )
{
	const RECT Area = GetPreviewArea();
	const int iWidth = m_Preview.GetWidth();
	const int iHeight = m_Preview.GetHeight();
	BITMAPINFO Info = {};
	Info.bmiHeader.biSize = sizeof( Info.bmiHeader );
	Info.bmiHeader.biWidth = iWidth;
	Info.bmiHeader.biHeight = -iHeight;
	Info.bmiHeader.biPlanes = 1;
	Info.bmiHeader.biBitCount = 32;

	uint32* pPixels = nullptr;
	const HBITMAP hBitmap = CreateDIBSection( _hDc, &Info, DIB_RGB_COLORS, reinterpret_cast<void**>( &pPixels ), nullptr, 0 );
	if ( hBitmap == nullptr )
	{
		return;
	}
	m_Preview.CopyPixels( pPixels );
	const HDC hMemory = CreateCompatibleDC( _hDc );
	const HGDIOBJ hOld = SelectObject( hMemory, hBitmap );
	BitBlt( _hDc, Area.left, Area.top, iWidth, iHeight, hMemory, 0, 0, SRCCOPY );
	SelectObject( hMemory, hOld );
	DeleteDC( hMemory );
	DeleteObject( hBitmap );
}

void SEMainWindow::PaintBanner()
{
	PAINTSTRUCT Paint = {};
	const HDC hDc = BeginPaint( m_hWnd, &Paint );
	RECT Banner = { 0, 0, Scaled( s_iWidth ), Scaled( 60 ) };
	FillRect( hDc, &Banner, static_cast<HBRUSH>( GetStockObject( BLACK_BRUSH ) ) );
	DrawIconEx( hDc, Scaled( s_iWidth - 64 ), Scaled( 6 ), m_hBannerIcon, Scaled( 48 ), Scaled( 48 ), 0, nullptr, DI_NORMAL );
	SetBkMode( hDc, TRANSPARENT );

	const HFONT hTitle = MakeFont( 24, FW_BOLD );
	const HFONT hLight = MakeFont( 14, FW_NORMAL );
	const HGDIOBJ hOld = SelectObject( hDc, hTitle );
	SetTextColor( hDc, RGB( 255, 255, 255 ) );
	Banner.left = Scaled( 20 );
	DrawTextW( hDc, s_wszTitle, -1, &Banner, DT_SINGLELINE | DT_VCENTER );
	RECT Version = Banner;
	DrawTextW( hDc, s_wszTitle, -1, &Version, DT_SINGLELINE | DT_CALCRECT );
	Version = { Version.right + Scaled( 10 ), Banner.top + Scaled( 6 ), Banner.right, Banner.bottom };
	SelectObject( hDc, hLight );
	SetTextColor( hDc, RGB( 170, 170, 170 ) );
	DrawTextW( hDc, SEDESKTOPBUGS_VERSION_TEXT, -1, &Version, DT_SINGLELINE | DT_VCENTER );
	SelectObject( hDc, hOld );
	DeleteObject( hTitle );
	DeleteObject( hLight );
	PaintPreview( hDc );
	EndPaint( m_hWnd, &Paint );
}

void SEMainWindow::LoadIcons()
{
	const HINSTANCE hInstance = GetModuleHandleW( nullptr );
	m_hSmallIcon = static_cast<HICON>( LoadImageW( hInstance, MAKEINTRESOURCEW( 1 ), IMAGE_ICON, GetSystemMetrics( SM_CXSMICON ), GetSystemMetrics( SM_CYSMICON ), LR_SHARED ) );
	const HANDLE hLarge = LoadImageW( hInstance, MAKEINTRESOURCEW( 1 ), IMAGE_ICON, GetSystemMetrics( SM_CXICON ), GetSystemMetrics( SM_CYICON ), LR_SHARED );
	if ( m_hBannerIcon != nullptr )
	{
		DestroyIcon( m_hBannerIcon );
		m_hBannerIcon = nullptr;
	}
	LoadIconWithScaleDown( hInstance, MAKEINTRESOURCEW( 1 ), Scaled( 48 ), Scaled( 48 ), &m_hBannerIcon );
	SendMessageW( m_hWnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>( hLarge ) );
	SendMessageW( m_hWnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>( m_hSmallIcon ) );
}

NOTIFYICONDATAW SEMainWindow::GetTrayIcon() const
{
	NOTIFYICONDATAW Icon = {};
	Icon.cbSize = sizeof( Icon );
	Icon.hWnd = m_hWnd;
	Icon.uID = 1;
	Icon.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
	Icon.uCallbackMessage = s_uiTrayMessage;
	Icon.hIcon = m_hSmallIcon;
	wcscpy_s( Icon.szTip, s_wszTitleAndVersion );
	return Icon;
}

void SEMainWindow::AddTrayIcon()
{
	NOTIFYICONDATAW Icon = GetTrayIcon();
	Shell_NotifyIconW( NIM_ADD, &Icon );
}

void SEMainWindow::ShowTrayMenu()
{
	const HMENU hMenu = CreatePopupMenu();
	AppendMenuW( hMenu, MF_STRING | MF_GRAYED, 0, s_wszTitleAndVersion );
	AppendMenuW( hMenu, MF_SEPARATOR, 0, nullptr );
	AppendMenuW( hMenu, MF_STRING, eSEControl_Open, L"Open" );
	AppendMenuW( hMenu, MF_STRING, eSEControl_Toggle, m_Settings.m_bBugs ? L"Stop the bugs" : L"Start the bugs" );
	AppendMenuW( hMenu, MF_STRING | ( m_Settings.m_Material.m_bOn ? MF_CHECKED : MF_UNCHECKED ), eSEControl_SwitchMaterial, L"Material on the desktop" );
	AppendMenuW( hMenu, MF_STRING, eSEControl_Hammer, L"Grab the hammer (Esc puts it away)" );
	AppendMenuW( hMenu, MF_STRING, eSEControl_Drill, L"Grab the drill (Esc puts it away)" );
	AppendMenuW( hMenu, MF_STRING, eSEControl_Racket, L"Grab the fly racket (Esc puts it away)" );
	if ( GetCreature() != nullptr )
	{
		AppendMenuW( hMenu, MF_STRING, eSEControl_More, SECreatureTexts::Get( m_Settings.m_iMode )->m_wszMore );
		AppendMenuW( hMenu, MF_STRING, eSEControl_Fewer, SECreatureTexts::Get( m_Settings.m_iMode )->m_wszFewer );
	}
	AppendMenuW( hMenu, MF_SEPARATOR, 0, nullptr );
	AppendMenuW( hMenu, MF_STRING, eSEControl_Quit, L"Quit" );
	POINT At = {};
	GetCursorPos( &At );
	// so that the menu closes when clicking elsewhere
	SetForegroundWindow( m_hWnd );
	TrackPopupMenu( hMenu, TPM_RIGHTBUTTON, At.x, At.y, 0, m_hWnd, nullptr );
	DestroyMenu( hMenu );
}

void SEMainWindow::ShowWindowNow()
{
	ShowWindow( m_hWnd, SW_SHOWNORMAL );
	SetForegroundWindow( m_hWnd );
}
