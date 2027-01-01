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

void SEBugs::UpdatePool( const SEBugsSettings* _pSettings, float _fDeltaTime )
{
	if ( !_pSettings->m_Material.IsWater() )
	{
		m_Desktop.SetWater( nullptr, nullptr );
		m_pPool.reset();
		return;
	}
	if ( m_pPool == nullptr )
	{
		m_pPool = std::make_unique<SEPool>();
		m_pPool->Initialize( SEBugsTools::GetSeed() );
	}
	SEUpdatePoolDesc Update;
	Update.m_iWidth = m_Desktop.GetCanvas()->GetWidth();
	Update.m_iHeight = m_Desktop.GetCanvas()->GetHeight();
	Update.m_fDpiScale = m_Desktop.GetDpiScale();
	Update.m_fDeltaTime = _fDeltaTime;
	Update.m_vCursor = m_Desktop.GetCursor();
	Update.m_bButtonDown = SEDesktop::IsButtonDown();
	Update.m_bToys = _pSettings->m_Material.m_iMaterial == eSEDesktopMaterial_WaterToys;
	Update.m_ActiveWindow = m_Desktop.GetActiveWindow();
	if ( m_pPool->Update( &Update ) )
	{
		const SEPlaySoundDesc Sound = { .m_iSound = eSESound_Drip, .m_fVolume = 0.5f, .m_fPitch = 0.9f, .m_fPan = 2.0f * Update.m_vCursor.x / Update.m_iWidth - 1.0f };
		m_pSounds->Play( &Sound );
	}
	m_Desktop.SetWater( m_pPool->GetWater(), m_pPool->GetPoses() );
}

void SEBugs::ClearDesktop()
{
	m_bBugs = false;
	m_pMode.reset();
	m_iMode = -1;
	m_pToolbox = std::make_unique<SEToolbox>();
	m_pToolbox->Initialize( SEBugsTools::GetSeed() );
	m_iWantedTool = eSETool_Count;
	m_Desktop.SetGrabbing( false );
	if ( m_iTool != eSETool_None )
	{
		m_iTool = eSETool_None;
		m_fnToolTaken( eSETool_None );
	}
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
	m_Desktop.SetWater( nullptr, nullptr );
	m_pPool.reset();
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
		if ( !Settings.m_bBugs && m_bBugs )
		{
			ClearDesktop();
		}
		m_bBugs = Settings.m_bBugs;
		if ( m_bBugs && Settings.m_iMode != m_iMode )
		{
			m_iMode = Settings.m_iMode;
			m_pMode = SETogether::MakeMode( m_iMode, SEBugsTools::GetSeed() );
		}

		m_Desktop.SetMaterial( &Settings.m_Material );

		const std::chrono::steady_clock::time_point Now = std::chrono::steady_clock::now();
		const float fDelta = std::chrono::duration<float>( Now - Previous ).count();
		Previous = Now;

		m_Desktop.BeginFrame();
		if ( !m_bBugs )
		{
			// blood and cracks stay on the canvas until it hears that they are gone
			const std::vector<const SECanvas*> NoLayers;
			m_Desktop.GetCanvas()->ShowLayers( &NoLayers );
			UpdatePool( &Settings, (std::min)( fDelta, 0.05f ) );
			// also lets what is still to be heard die away
			m_pSounds->SetVolume( Settings.m_iVolume );
			m_pSounds->Update( (std::min)( fDelta, 0.05f ) );
			bOpen = m_Desktop.EndFrame();
			continue;
		}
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
		UpdatePool( &Settings, Context.m_fDeltaTime );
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
