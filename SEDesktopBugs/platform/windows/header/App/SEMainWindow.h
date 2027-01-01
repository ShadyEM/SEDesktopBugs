// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <windows.h>
#include <shellapi.h>
#include <App/SEBugs.h>
#include <App/SEPreview.h>

struct SEControlDesc
{
	const wchar_t* m_wszType = nullptr;
	const wchar_t* m_wszText = nullptr;
	DWORD m_uiStyle = 0;
	int m_iId = 0;
	/// at 96 DPI
	RECT m_Area = {};
};

/// The settings window and tray icon. Closing the window leaves the app in the tray; only Quit ends it.
class SEMainWindow
{
public:
	static constexpr const wchar_t* s_wszWindowClass = L"SEDesktopBugs";

	/// returns when the user quits
	int Run( bool _bInTray );

private:
	static constexpr int s_iWidth = 440;
	static constexpr int s_iHeight = 694;
	static constexpr int s_iMaxControls = 64;

	static LRESULT CALLBACK Procedure( HWND _hWnd, UINT _uiMessage, WPARAM _wParam, LPARAM _lParam );
	LRESULT Handle( UINT _uiMessage, WPARAM _wParam, LPARAM _lParam );

	HWND AddControl( const SEControlDesc* _pDesc );
	/// _iId is the control that the label belongs to
	void AddLabel( int _iId, const wchar_t* _wszText, int _iY );
	void AddSlider( int _iId, const wchar_t* _wszText, int _iY );
	void AddChoice( int _iId, const wchar_t* _wszText, int _iY );
	void AddCheck( int _iId, const wchar_t* _wszText, const RECT* _pArea );
	void CreateControls();
	void LayOut();
	void Destroy();

	/// names the controls for what the mode can do
	void ShowMode();
	/// puts m_Settings on the controls
	void ShowSettings();
	/// takes m_Settings from the controls
	void ReadSettings();
	/// saves m_Settings and hands them to the bugs
	void ApplySettings();
	void ShowValues();
	void ResetToDefaults();
	void ChangeCount( int _iDirection );
	void Command( int _iId, int _iNotification );
	void PickColor();
	/// lets the bugs out or takes them in; the material stays as it is
	void SetRunning( bool _bRunning );
	void SwitchMaterial();
	/// draws on the desktop only while there is something to draw
	void UpdateBugs();
	/// an eSETool
	void GrabTool( int _iTool );
	void ShowState( const wchar_t* _wszDetail );

	void PaintBanner();
	void StepPreview();
	void PaintPreview( HDC _hDc );

	void LoadIcons();
	NOTIFYICONDATAW GetTrayIcon() const;
	void AddTrayIcon();
	void ShowTrayMenu();
	void ShowWindowNow();

	int Scaled( int _iSize ) const
	{
		return MulDiv( _iSize, GetDpiForWindow( m_hWnd ), 96 );
	}

	HFONT MakeFont( int _iSize, int _iWeight ) const;
	RECT GetPreviewArea() const;
	/// the settings that the controls change; null when all kinds are out together
	SECreatureSettings* GetCreature();
	int GetSlider( int _iId ) const;
	int GetChoice( int _iId ) const;
	bool IsChecked( int _iId ) const;

	SEBugs m_Bugs;
	SEBugsSettings m_Settings;
	/// the mode that the controls are named for
	int m_iShownMode = -1;
	SEPreview m_Preview;

	HWND m_hWnd = nullptr;
	HWND m_Controls[ s_iMaxControls ] = {};
	RECT m_ControlAreas[ s_iMaxControls ] = {};
	int m_iControls = 0;
	HFONT m_hNormalFont = nullptr;
	HFONT m_hLargeFont = nullptr;
	HICON m_hSmallIcon = nullptr;
	HICON m_hBannerIcon = nullptr;
	UINT m_uiTaskbarCreated = 0;
};
