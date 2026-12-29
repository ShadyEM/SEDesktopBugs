// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <App/SECreatureTexts.h>
#include <App/SEPreview.h>
#include <Modes/SETogether.h>

namespace SEPreviewConstants
{
	/// 0xRRGGBB behind the creatures
	static constexpr uint32 s_uiBackground = 0xECE6DA;
}

using namespace SEPreviewConstants;

void SEPreview::Resize( int _iWidth, int _iHeight )
{
	m_Canvas.Resize( _iWidth, _iHeight );
}

void SEPreview::Step( const SEStepPreviewDesc* _pDesc )
{
	const std::chrono::steady_clock::time_point Now = std::chrono::steady_clock::now();
	const float fDelta = (std::min)( std::chrono::duration<float>( Now - m_LastStep ).count(), 0.05f );
	m_LastStep = Now;

	if ( m_iMode != _pDesc->m_pSettings->m_iMode )
	{
		m_iMode = _pDesc->m_pSettings->m_iMode;
		m_pMode = SETogether::MakeMode( m_iMode, 7 );
	}

	const bool bTogether = m_iMode == eSEBugsMode_Together;
	SEBugsSettings Settings = *_pDesc->m_pSettings;
	for ( int i = 0; i < eSECreature_Count; ++i )
	{
		const int iCount = SECreatureTexts::Get( i )->m_iPreviewCount;
		Settings.m_Creatures[ i ].m_iCount = bTogether ? ( iCount + 1 ) / 2 : iCount;
	}

	SEModeContext Context;
	Context.m_pAllSettings = &Settings;
	Context.m_pSettings = &Settings.m_Creatures[ m_iMode % eSECreature_Count ];
	Context.m_vCursor = _pDesc->m_vCursor;
	Context.m_bButtonDown = _pDesc->m_bButtonDown;
	Context.m_fWidth = static_cast<float>( m_Canvas.GetWidth() );
	Context.m_fHeight = static_cast<float>( m_Canvas.GetHeight() );
	Context.m_fDpiScale = _pDesc->m_fDpiScale * SECreatureTexts::Get( bTogether ? static_cast<int>( eSECreature_Spiders ) : m_iMode )->m_fPreviewScale;
	Context.m_fDeltaTime = fDelta;
	m_pMode->Update( &Context );
	m_Canvas.BeginFrame();
	std::vector<const SECanvas*> Layers;
	if ( m_pMode->GetLayer() != nullptr )
	{
		Layers.push_back( m_pMode->GetLayer() );
	}
	m_Canvas.ShowLayers( &Layers );
	m_pMode->Draw( &m_Canvas );
}

void SEPreview::CopyPixels( uint32* _pPixels ) const
{
	const uint32* pSource = m_Canvas.GetPixels();
	const int iPixels = m_Canvas.GetWidth() * m_Canvas.GetHeight();
	for ( int i = 0; i < iPixels; ++i )
	{
		const uint32 uiKeep = 255 - ( pSource[ i ] >> 24 );
		const uint32 uiR = ( ( pSource[ i ] >> 16 ) & 0xFF ) + ( ( s_uiBackground >> 16 ) & 0xFF ) * uiKeep / 255;
		const uint32 uiG = ( ( pSource[ i ] >> 8 ) & 0xFF ) + ( ( s_uiBackground >> 8 ) & 0xFF ) * uiKeep / 255;
		const uint32 uiB = ( pSource[ i ] & 0xFF ) + ( s_uiBackground & 0xFF ) * uiKeep / 255;
		_pPixels[ i ] = 0xFF000000u | (std::min)( uiR, 255u ) << 16 | (std::min)( uiG, 255u ) << 8 | (std::min)( uiB, 255u );
	}
}
