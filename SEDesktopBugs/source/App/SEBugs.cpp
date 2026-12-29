// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <chrono>
#include <App/SEBugs.h>
#include <App/SEBugsThread.h>
#include <Modes/SETogether.h>

namespace SEBugsTools
{
	/// a different one each time
	static uint32 GetSeed()
	{
		return static_cast<uint32>( std::chrono::duration_cast<std::chrono::milliseconds>( std::chrono::steady_clock::now().time_since_epoch() ).count() );
	}
}

SEBugs::~SEBugs()
{
	Stop();
}

void SEBugs::Initialize( std::function<void( bool )> _fnOnScreen, std::function<void( int )> _fnToolTaken )
{
	m_fnToolTaken = std::move( _fnToolTaken );
	m_fnOnScreen = std::move( _fnOnScreen );
}

void SEBugs::Start()
{
	if ( !IsRunning() )
	{
		m_bStop = false;
		m_Thread = std::thread( &SEBugs::ThreadMain, this );
	}
}

void SEBugs::Stop()
{
	if ( !IsRunning() )
	{
		return;
	}
	m_bStop = true;
	SEBugsThread::Join( &m_Thread );
}

void SEBugs::SetSettings( const SEBugsSettings* _pSettings )
{
	const std::lock_guard<std::mutex> Lock( m_SettingsMutex );
	m_Settings = *_pSettings;
}

void SEBugs::TakeTool( int _iTool )
{
	m_iWantedTool = _iTool;
}

void SEBugs::UpdateTool( const SEModeContext* _pContext )
{
	const SEMouseInput Input = m_Desktop.TakeMouseInput();
	int iTool = m_iTool;
	if ( iTool != eSETool_None && Input.m_iWheel != 0 )
	{
		// round and round, without the empty hand
		static constexpr int s_iTools = eSETool_Count - 1;
		iTool = 1 + ( ( iTool - 1 + Input.m_iWheel ) % s_iTools + s_iTools ) % s_iTools;
	}
	const int iWanted = m_iWantedTool.exchange( eSETool_Count );
	iTool = iWanted != eSETool_Count ? iWanted : iTool;
	iTool = Input.m_bLetGo ? static_cast<int>( eSETool_None ) : iTool;
	if ( iTool != m_iTool )
	{
		m_iTool = iTool;
		m_pToolbox->Take( _pContext, iTool );
		m_fnToolTaken( iTool );
	}
	// also after the overlay was made anew
	m_Desktop.SetGrabbing( iTool != eSETool_None );
	m_pToolbox->Update( _pContext, &Input );
}

void SEBugs::ThreadMain()
{
	m_pToolbox = std::make_unique<SEToolbox>();
	m_pToolbox->Initialize( SEBugsTools::GetSeed() );
	m_iTool = eSETool_None;
	SEBugsThread::Open();
	m_pSounds = std::make_unique<SESounds>();
	m_pSounds->Initialize();
	while ( !m_bStop && OpenDesktop() )
	{
		RunFrames();
		m_Desktop.Shutdown();
	}
	m_Desktop.Shutdown();
	m_pMode.reset();
	m_iMode = -1;
	m_pSounds.reset();
	m_pToolbox.reset();
	m_iWantedTool = eSETool_Count;
	if ( m_iTool != eSETool_None )
	{
		m_fnToolTaken( eSETool_None );
	}
	SEBugsThread::Close();
}

bool SEBugs::OpenDesktop()
{
	bool bTold = false;
	while ( !m_Desktop.Initialize() )
	{
		m_Desktop.Shutdown();
		if ( !bTold )
		{
			bTold = true;
			m_fnOnScreen( false );
		}
		for ( int i = 0; i < 10; ++i )
		{
			if ( m_bStop )
			{
				return false;
			}
			std::this_thread::sleep_for( std::chrono::milliseconds( 50 ) );
		}
	}
	m_fnOnScreen( true );
	return true;
}

void SEBugs::RunFrames()
{
	std::chrono::steady_clock::time_point Previous = std::chrono::steady_clock::now();
	bool bShownInScreenshots = false;
	m_Desktop.SetRecordable( bShownInScreenshots );

	bool bOpen = true;
	while ( bOpen && !m_bStop )
	{
		SEBugsThread::PumpMessages();
		SEBugsSettings Settings;
		{
			const std::lock_guard<std::mutex> Lock( m_SettingsMutex );
			Settings = m_Settings;
		}
		if ( Settings.m_bShowInScreenshots != bShownInScreenshots )
		{
			bShownInScreenshots = Settings.m_bShowInScreenshots;
			m_Desktop.SetRecordable( bShownInScreenshots );
		}
		if ( Settings.m_iMode != m_iMode )
		{
			m_iMode = Settings.m_iMode;
			m_pMode = SETogether::MakeMode( m_iMode, SEBugsTools::GetSeed() );
		}

		const std::chrono::steady_clock::time_point Now = std::chrono::steady_clock::now();
		const float fDelta = std::chrono::duration<float>( Now - Previous ).count();
		Previous = Now;

		m_Desktop.BeginFrame();
		SECanvas* pCanvas = m_Desktop.GetCanvas();
		SEModeContext Context;
		Context.m_pAllSettings = &Settings;
		// SETogether goes through all of them itself
		Context.m_pSettings = &Settings.m_Creatures[ Settings.m_iMode % eSECreature_Count ];
		Context.m_pCapture = m_Desktop.GetCapture();
		Context.m_vCursor = m_Desktop.GetCursor();
		Context.m_bButtonDown = SEDesktop::IsButtonDown();
		Context.m_ActiveWindow = m_Desktop.GetActiveWindow();
		Context.m_fWidth = static_cast<float>( pCanvas->GetWidth() );
		Context.m_fHeight = static_cast<float>( pCanvas->GetHeight() );
		Context.m_fDpiScale = m_Desktop.GetDpiScale();
		Context.m_fDeltaTime = (std::min)( fDelta, 0.05f );
		Context.m_pSounds = m_pSounds.get();
		m_pSounds->SetVolume( Settings.m_iVolume );
		Context.m_pHunt = m_pToolbox->GetHunt();
		UpdateTool( &Context );
		m_pMode->Update( &Context );
		m_pToolbox->DoDamage( &Context );
		m_pSounds->Update( Context.m_fDeltaTime );
		std::vector<const SECanvas*> Layers;
		if ( m_pMode->GetLayer() != nullptr )
		{
			Layers.push_back( m_pMode->GetLayer() );
		}
		m_pToolbox->AddLayers( &Layers );
		pCanvas->ShowLayers( &Layers );
		m_pMode->Draw( pCanvas );
		m_pToolbox->Draw( pCanvas );
		// false after a resolution change, driver reset or similar: start over on whatever is there now
		bOpen = m_Desktop.EndFrame();
	}
}
