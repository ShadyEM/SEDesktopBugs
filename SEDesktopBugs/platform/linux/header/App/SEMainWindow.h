// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <functional>
#include <string>
#include <vector>
#include <gtk/gtk.h>
#include <App/SEBugs.h>
#include <App/SEPreview.h>
#include <App/SETray.h>

/// The settings window and tray icon. Closing the window leaves the app in the tray; only Quit ends it.
/// Starting the app a second time brings up the window of the first.
class SEMainWindow
{
public:
	/// returns when the user quits
	int Run( bool _bInTray );

private:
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

	void Activate();
	void Open();
	void Quit();

	void CreateMenu();
	GtkWidget* AddItem( const char* _szText, std::function<void()> _fnClicked );
	void CreateWindow();
	GtkWidget* CreateBanner();
	GtkWidget* AddLabel( const char* _szText, int _iRow );
	GtkWidget* AddSlider( int _iSlider, int _iMin, int _iMax );
	void AddChoice( int _iChoice, const char* _szText, int _iRow );
	GtkWidget* MakeButton( const char* _szText, std::function<void()> _fnClicked );
	/// _szSignal has no arguments of its own; the function lives as long as the widget
	void Connect( gpointer _pObject, const char* _szSignal, std::function<void()> _fnCalled );

	/// names the controls for what the mode can do
	void ShowMode();
	/// puts m_Settings on the controls
	void ShowSettings();
	/// takes m_Settings from the controls
	void ReadSettings();
	/// saves m_Settings and hands them to the bugs
	void ApplySettings();
	void ResetToDefaults();
	void ChangeCount( int _iDirection );
	void ChangeSignIn();
	void PickColor();
	void SetRunning( bool _bRunning );
	/// an eSETool
	void GrabTool( int _iTool );
	void ShowDetail( const char* _szDetail );
	void ShowState();
	void PaintPreview( cairo_t* _pCairo );

	/// the settings that the controls change; null when all kinds are out together
	SECreatureSettings* GetCreature();

	SEBugsSettings m_Settings;
	SEPreview m_Preview;
	std::vector<uint32> m_PreviewPixels;
	SETray m_Tray;
	/// the mode that the controls are named for
	int m_iShownMode = -1;
	bool m_bInTray = false;
	bool m_bHasTray = false;
	/// the controls change because of us, not because of the user
	bool m_bShowing = false;
	/// says more than on or off
	std::string m_Detail;

	GtkApplication* m_pApplication = nullptr;
	GtkWidget* m_pWindow = nullptr;
	GtkWidget* m_pGrid = nullptr;
	GtkWidget* m_pPreviewArea = nullptr;
	GtkWidget* m_pStatus = nullptr;
	GtkWidget* m_pToggle = nullptr;
	GtkWidget* m_pTypesLabel = nullptr;
	GtkWidget* m_pTypesStack = nullptr;
	GtkWidget* m_pTypes[ SECreatureSettings::s_iMaxTypes ] = {};
	GtkWidget* m_pSliders[ eSESlider_Total ] = {};
	GtkWidget* m_pSliderLabels[ eSESlider_Total ] = {};
	GtkWidget* m_pValues[ eSESlider_Total ] = {};
	GtkWidget* m_pChoices[ eSEChoice_Total ] = {};
	GtkWidget* m_pChoiceLabels[ eSEChoice_Total ] = {};
	GtkWidget* m_pPickColor = nullptr;
	GtkWidget* m_pSignIn = nullptr;
	GtkWidget* m_pMenu = nullptr;
	GtkWidget* m_pToggleItem = nullptr;
	GtkWidget* m_pMoreItem = nullptr;
	GtkWidget* m_pFewerItem = nullptr;

	/// last, so that its thread is gone before anything that it calls
	SEBugs m_Bugs;
};
