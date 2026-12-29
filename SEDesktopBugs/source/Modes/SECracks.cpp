// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Desktop/SEDesktopPixels.h>
#include <Modes/SECracks.h>
#include <Modes/SECreatureTools.h>

using namespace SECreatureTools;

namespace SECracksTools
{
	static constexpr float s_fRestTime = 7.0f;
	static constexpr int s_iMendSteps = 12;
	static constexpr float s_fMendStepTime = 0.12f;
	static constexpr size_t s_uiMostPieces = 40;
	static constexpr float s_fGravity = 1500.0f;

	struct SECrackSpecies
	{
		const wchar_t* m_wszName;
		int m_iFewestRays;
		int m_iMostRays;
		int m_iRings;
		/// at 96 DPI
		float m_fFirstRing;
		float m_fGrowth;
		/// share of the rings that are there
		float m_fJoined;
		/// how far a crack strays, in radians for each step
		float m_fStray;
	};

	/// in the order of eSECrackType
	static constexpr SECrackSpecies s_Species[ eSECrackType_Count ] = {
		{ L"Shattered glass", 9, 13, 7, 22.0f, 1.55f, 0.92f, 0.045f },
		{ L"Long cracks", 7, 9, 8, 26.0f, 1.56f, 0.70f, 0.110f },
		{ L"Bullet holes", 13, 18, 5, 7.0f, 1.70f, 0.75f, 0.030f },
	};

	/// calls _Paint( x, y ) for each pixel whose middle is inside
	template<class TPaint>
	static void FillOutline( const std::vector<SEVec2>* _pOutline, const RECT* _pBounds, TPaint _Paint )
	{
		std::vector<float> Crossings;
		for ( int iY = _pBounds->top; iY < _pBounds->bottom; ++iY )
		{
			const float fY = iY + 0.5f;
			Crossings.clear();
			for ( size_t i = 0; i < _pOutline->size(); ++i )
			{
				const SEVec2 vA = ( *_pOutline )[ i ];
				const SEVec2 vB = ( *_pOutline )[ ( i + 1 ) % _pOutline->size() ];
				if ( ( vA.y <= fY ) != ( vB.y <= fY ) )
				{
					Crossings.push_back( vA.x + ( vB.x - vA.x ) * ( fY - vA.y ) / ( vB.y - vA.y ) );
				}
			}
			std::sort( Crossings.begin(), Crossings.end() );
			for ( size_t i = 0; i + 1 < Crossings.size(); i += 2 )
			{
				const float fLeft = std::clamp( std::ceil( Crossings[ i ] - 0.5f ), static_cast<float>( _pBounds->left ), static_cast<float>( _pBounds->right ) );
				const float fRight = std::clamp( std::ceil( Crossings[ i + 1 ] - 0.5f ), static_cast<float>( _pBounds->left ), static_cast<float>( _pBounds->right ) );
				for ( int iX = static_cast<int>( fLeft ); iX < static_cast<int>( fRight ); ++iX )
				{
					_Paint( iX, iY );
				}
			}
		}
	}

	static RECT GetBounds( const std::vector<SEVec2>* _pOutline, const SECanvas* _pCanvas )
	{
		SEVec2 vMin = _pOutline->front();
		SEVec2 vMax = vMin;
		for ( const SEVec2& vPoint : *_pOutline )
		{
			vMin.x = (std::min)( vMin.x, vPoint.x );
			vMin.y = (std::min)( vMin.y, vPoint.y );
			vMax.x = (std::max)( vMax.x, vPoint.x );
			vMax.y = (std::max)( vMax.y, vPoint.y );
		}
		const float fWidth = static_cast<float>( _pCanvas->GetWidth() );
		const float fHeight = static_cast<float>( _pCanvas->GetHeight() );
		RECT Bounds = {};
		Bounds.left = static_cast<int>( std::clamp( vMin.x, 0.0f, fWidth ) );
		Bounds.top = static_cast<int>( std::clamp( vMin.y, 0.0f, fHeight ) );
		Bounds.right = static_cast<int>( std::clamp( vMax.x + 1.0f, 0.0f, fWidth ) );
		Bounds.bottom = static_cast<int>( std::clamp( vMax.y + 1.0f, 0.0f, fHeight ) );
		return Bounds;
	}
}

using namespace SECracksTools;

const wchar_t* SECracks::GetTypeName( int _iType )
{
	return s_Species[ _iType ].m_wszName;
}

void SECracks::Initialize( uint32 _uiSeed )
{
	m_Random.Seed( _uiSeed );
}

void SECracks::StartOver( const SEModeContext* _pContext )
{
	m_Layer.Resize( static_cast<int>( _pContext->m_fWidth ), static_cast<int>( _pContext->m_fHeight ) );
	m_Blows.clear();
	m_Pieces.clear();
	m_Splinters.clear();
	m_iStrikes = 0;
	m_iMended = 0;
	m_fDoneTime = 0.0f;
	m_fStrikeTimer = 0.4f;
}

void SECracks::Update( const SEModeContext* _pContext )
{
	if ( m_Layer.GetWidth() != static_cast<int>( _pContext->m_fWidth ) || m_Layer.GetHeight() != static_cast<int>( _pContext->m_fHeight ) )
	{
		StartOver( _pContext );
	}
	else
	{
		m_Layer.KeepFrame();
	}

	if ( m_iMended == 0 )
	{
		UpdateStrikes( _pContext );
	}
	for ( SEBlow& Blow : m_Blows )
	{
		Grow( _pContext, &Blow );
		UpdateCells( _pContext, &Blow );
	}
	// nothing more will come of these
	std::erase_if( m_Blows, []( const SEBlow& _Blow )
	{
		return _Blow.m_iStep >= _Blow.m_iRings * s_iSteps && std::all_of( _Blow.m_Cells.begin(), _Blow.m_Cells.end(), []( const SECell& _Cell )
		{
			return _Cell.m_bGone || _Cell.m_fFallTimer < 0.0f;
		} );
	} );
	UpdateFalling( _pContext );
	Mend( _pContext );
}

void SECracks::UpdateStrikes( const SEModeContext* _pContext )
{
	const SECreatureSettings* pSettings = _pContext->m_pSettings;
	const bool bPressed = _pContext->m_bButtonDown;
	const SEVec2 vCursor = _pContext->m_vCursor;
	const bool bOnScreen = vCursor.x >= 0.0f && vCursor.y >= 0.0f && vCursor.x < _pContext->m_fWidth && vCursor.y < _pContext->m_fHeight;
	if ( bPressed && !m_bWasPressed && bOnScreen && pSettings->m_iMouse == eSECrackMouse_Click && pSettings->m_iCount > 0 && !_pContext->IsArmed() )
	{
		Strike( _pContext, &vCursor );
	}
	m_bWasPressed = bPressed;

	m_fStrikeTimer -= _pContext->m_fDeltaTime;
	if ( m_fStrikeTimer <= 0.0f && m_iStrikes < pSettings->m_iCount )
	{
		m_fStrikeTimer = Mix( 14.0f, 0.8f, pSettings->m_iActivity / 100.0f ) * m_Random.Range( 0.6f, 1.4f );
		const SEVec2 vPlace = pSettings->m_iMouse == eSECrackMouse_Pointer && bOnScreen ? vCursor : PickPlace( _pContext );
		Strike( _pContext, &vPlace );
	}
}

SEVec2 SECracks::PickPlace( const SEModeContext* _pContext )
{
	const int iMovement = _pContext->m_pSettings->m_iMovement;
	const float fWidth = _pContext->m_fWidth;
	const float fHeight = _pContext->m_fHeight;
	SEVec2 vPlace;
	// not into a hole, if there is anything else left
	for ( int iTry = 0; iTry < 12; ++iTry )
	{
		vPlace.x = m_Random.Range( 0.04f, 0.96f ) * fWidth;
		vPlace.y = m_Random.Range( 0.04f, 0.96f ) * fHeight;
		if ( iMovement == eSECrackMovement_Edges )
		{
			const float fSide = m_Random.Range( 0.0f, 2.0f * ( fWidth + fHeight ) );
			if ( fSide < 2.0f * fWidth )
			{
				vPlace.y = fSide < fWidth ? 1.0f : fHeight - 1.0f;
			}
			else
			{
				vPlace.x = fSide < 2.0f * fWidth + fHeight ? 1.0f : fWidth - 1.0f;
			}
		}
		else if ( iMovement == eSECrackMovement_Spread && m_iStrikes > 0 )
		{
			const float fReach = 0.16f * fHeight * std::sqrt( static_cast<float>( m_iStrikes ) + iTry );
			const float fAngle = m_Random.Range( -s_fPi, s_fPi );
			vPlace.x = std::clamp( m_vFirst.x + fReach * std::cos( fAngle ), 0.0f, fWidth - 1.0f );
			vPlace.y = std::clamp( m_vFirst.y + fReach * std::sin( fAngle ), 0.0f, fHeight - 1.0f );
		}
		if ( !IsHole( static_cast<int>( vPlace.x ), static_cast<int>( vPlace.y ) ) )
		{
			break;
		}
	}
	return vPlace;
}

void SECracks::Strike( const SEModeContext* _pContext, const SEVec2* _pCenter )
{
	SEBreakDesc Desc;
	Desc.m_vCenter = *_pCenter;
	Desc.m_iType = PickType( _pContext->m_pSettings->m_iTypes, static_cast<int>( m_Random.Next() % 1000u ) ) % eSECrackType_Count;
	Break( _pContext, &Desc );
}

void SECracks::Cut( const SEModeContext* _pContext, const SEDrawCapsuleDesc* _pDesc )
{
	m_iStrikes = (std::max)( 1, m_iStrikes );
	m_iMended = 0;
	m_fDoneTime = 0.0f;
	SEDrawCapsuleDesc Rim = *_pDesc;
	Rim.m_Color = { 0.85f, 0.93f, 0.96f, 0.45f };
	Rim.m_fStartRadius += 1.2f * _pContext->m_fDpiScale;
	Rim.m_fEndRadius = Rim.m_fStartRadius;
	DrawLine( _pContext, &Rim );

	const float fReach = 1.2f * _pDesc->m_fStartRadius;
	const float fAxisX = _pDesc->m_vEnd.x - _pDesc->m_vStart.x;
	const float fAxisY = _pDesc->m_vEnd.y - _pDesc->m_vStart.y;
	const float fInvLengthSq = 1.0f / (std::max)( 0.0001f, fAxisX * fAxisX + fAxisY * fAxisY );
	m_Outline = { { (std::min)( _pDesc->m_vStart.x, _pDesc->m_vEnd.x ) - fReach, (std::min)( _pDesc->m_vStart.y, _pDesc->m_vEnd.y ) - fReach },
		{ (std::max)( _pDesc->m_vStart.x, _pDesc->m_vEnd.x ) + fReach, (std::max)( _pDesc->m_vStart.y, _pDesc->m_vEnd.y ) + fReach } };
	const RECT Bounds = GetBounds( &m_Outline, &m_Layer );
	for ( int iY = Bounds.top; iY < Bounds.bottom; ++iY )
	{
		for ( int iX = Bounds.left; iX < Bounds.right; ++iX )
		{
			const float fX = iX + 0.5f - _pDesc->m_vStart.x;
			const float fY = iY + 0.5f - _pDesc->m_vStart.y;
			const float fAt = std::clamp( ( fX * fAxisX + fY * fAxisY ) * fInvLengthSq, 0.0f, 1.0f );
			const float fOff = std::hypot( fX - fAxisX * fAt, fY - fAxisY * fAt );
			// a ragged edge
			if ( fOff < _pDesc->m_fStartRadius * ( 0.82f + 0.36f * GetNoise( iX * 0.35f, iY * 0.35f ) ) && !IsHole( iX, iY ) )
			{
				const SEColor Hole = GetHoleColor( _pContext, iX, iY );
				m_Layer.BlendPixel( iX, iY, &Hole, 1.0f );
			}
		}
	}
	AddSplinters( &_pDesc->m_vEnd, 2, 0.8f * _pContext->m_fDpiScale );
}

void SECracks::AddSplinters( const SEVec2* _pFrom, int _iCount, float _fScale )
{
	for ( int i = 0; i < _iCount; ++i )
	{
		SESplinter Splinter;
		const float fAngle = m_Random.Range( -s_fPi, s_fPi );
		const float fSpeed = m_Random.Range( 90.0f, 420.0f ) * _fScale;
		Splinter.m_vPosition = *_pFrom;
		Splinter.m_vVelocity = { fSpeed * std::cos( fAngle ), fSpeed * std::sin( fAngle ) - 160.0f * _fScale };
		Splinter.m_fSize = m_Random.Range( 0.8f, 2.6f ) * _fScale;
		Splinter.m_fLife = m_Random.Range( 0.5f, 1.3f );
		m_Splinters.push_back( Splinter );
	}
}

void SECracks::Break( const SEModeContext* _pContext, const SEBreakDesc* _pDesc )
{
	const SECreatureSettings* pSettings = _pContext->m_pSettings;
	const SECrackSpecies* pSpecies = &s_Species[ _pDesc->m_iType ];
	const SEVec2* pCenter = &_pDesc->m_vCenter;
	const float fScale = _pDesc->m_fSize * _pContext->m_fDpiScale * pSettings->m_iSize / 100.0f;
	// a new blow interrupts the mending
	m_iMended = 0;
	m_vFirst = m_iStrikes == 0 ? *pCenter : m_vFirst;
	++m_iStrikes;
	m_fDoneTime = 0.0f;

	m_Blows.emplace_back();
	SEBlow* pBlow = &m_Blows.back();
	pBlow->m_iRays = pSpecies->m_iFewestRays + static_cast<int>( m_Random.Next() % static_cast<uint32>( pSpecies->m_iMostRays - pSpecies->m_iFewestRays + 1 ) );
	pBlow->m_iRings = pSpecies->m_iRings;
	pBlow->m_fWidth = 1.1f * std::sqrt( fScale );
	const int iPoints = pBlow->m_iRings * s_iSteps + 1;
	const float fSpacing = 2.0f * s_fPi / pBlow->m_iRays;
	const float fTurn = m_Random.Range( 0.0f, fSpacing );
	const float fSize = fScale * m_Random.Range( 0.75f, 1.25f );
	for ( int iRay = 0; iRay < pBlow->m_iRays; ++iRay )
	{
		const float fAngle = fTurn + fSpacing * ( iRay + m_Random.Range( -0.27f, 0.27f ) );
		const float fLong = fSize * m_Random.Range( 0.85f, 1.18f );
		float fStray = 0.0f;
		for ( int i = 0; i < iPoints; ++i )
		{
			// neighbours must not cross, or the pieces between them make no sense
			fStray = std::clamp( fStray + m_Random.Range( -pSpecies->m_fStray, pSpecies->m_fStray ), -0.2f * fSpacing, 0.2f * fSpacing );
			const float fRing = static_cast<float>( i ) / s_iSteps;
			const float fInner = fRing < 1.0f ? fRing : std::pow( pSpecies->m_fGrowth, fRing - 1.0f );
			const float fRadius = i == 0 ? 0.0f : pSpecies->m_fFirstRing * fInner * fLong * m_Random.Range( 0.95f, 1.05f );
			pBlow->m_Points.push_back( { pCenter->x + fRadius * std::cos( fAngle + fStray ), pCenter->y + fRadius * std::sin( fAngle + fStray ) } );
		}
	}
	pBlow->m_Cells.resize( static_cast<size_t>( pBlow->m_iRays ) * pBlow->m_iRings );
	for ( int iRay = 0; iRay < pBlow->m_iRays; ++iRay )
	{
		const int iNext = ( iRay + 1 ) % pBlow->m_iRays;
		for ( int iRing = 0; iRing <= pBlow->m_iRings; ++iRing )
		{
			const SEVec2 vA = pBlow->m_Points[ static_cast<size_t>( iRay ) * iPoints + iRing * s_iSteps ];
			const SEVec2 vB = pBlow->m_Points[ static_cast<size_t>( iNext ) * iPoints + iRing * s_iSteps ];
			for ( int i = 0; i < s_iKinks; ++i )
			{
				// near the straight line between the rays, pushed out or in a little
				const float fAt = ( i + m_Random.Range( 0.7f, 1.3f ) ) / ( s_iKinks + 1 );
				const float fOut = m_Random.Range( -0.07f, 0.12f );
				const SEVec2 vMiddle = { vA.x + ( vB.x - vA.x ) * fAt, vA.y + ( vB.y - vA.y ) * fAt };
				pBlow->m_Kinks.push_back( { vMiddle.x + ( vMiddle.x - pCenter->x ) * fOut, vMiddle.y + ( vMiddle.y - pCenter->y ) * fOut } );
			}
			pBlow->m_Joined.push_back( m_Random.Range( 0.0f, 1.0f ) < pSpecies->m_fJoined );
		}
	}
	pBlow->m_iGoal = 2 * s_iSteps;
	const SEPlayAtDesc Sound = { .m_iSound = eSESound_Crack, .m_vPosition = *pCenter, .m_fVolume = 0.8f, .m_fPitch = 0.9f };
	PlayAt( _pContext, &Sound );

	AddSplinters( pCenter, 16, fScale );
}

void SECracks::Grow( const SEModeContext* _pContext, SEBlow* _pBlow )
{
	const int iLast = _pBlow->m_iRings * s_iSteps;
	if ( _pBlow->m_iStep >= iLast )
	{
		return;
	}
	if ( _pBlow->m_iStep >= _pBlow->m_iGoal )
	{
		// glass gives way in jerks: nothing for a while, then a stretch at once
		_pBlow->m_fPauseTimer -= _pContext->m_fDeltaTime;
		if ( _pBlow->m_fPauseTimer <= 0.0f )
		{
			_pBlow->m_fPauseTimer = Mix( 4.5f, 0.25f, _pContext->m_pSettings->m_iActivity / 100.0f ) * m_Random.Range( 0.4f, 1.6f );
			_pBlow->m_iGoal += 1 + static_cast<int>( m_Random.Next() % static_cast<uint32>( s_iSteps + 1 ) );
			const SEPlayAtDesc Sound = { .m_iSound = eSESound_Crack, .m_vPosition = _pBlow->m_Points[ 0 ], .m_fVolume = 0.22f, .m_fPitch = 1.5f };
			PlayAt( _pContext, &Sound );
		}
		return;
	}
	_pBlow->m_fStepTimer -= _pContext->m_fDeltaTime;
	while ( _pBlow->m_fStepTimer <= 0.0f && _pBlow->m_iStep < (std::min)( iLast, _pBlow->m_iGoal ) )
	{
		_pBlow->m_fStepTimer += 0.02f;
		ShowStep( _pContext, _pBlow );
	}
}

void SECracks::ShowStep( const SEModeContext* _pContext, SEBlow* _pBlow )
{
	const int iPoints = _pBlow->m_iRings * s_iSteps + 1;
	const int iFrom = _pBlow->m_iStep;
	const int iTo = ++_pBlow->m_iStep;
	SEDrawCapsuleDesc Crack;
	for ( int iRay = 0; iRay < _pBlow->m_iRays; ++iRay )
	{
		Crack.m_vStart = _pBlow->m_Points[ static_cast<size_t>( iRay ) * iPoints + iFrom ];
		Crack.m_vEnd = _pBlow->m_Points[ static_cast<size_t>( iRay ) * iPoints + iTo ];
		// thinner the further it gets
		Crack.m_fStartRadius = _pBlow->m_fWidth * ( 1.0f - 0.55f * iFrom / iPoints );
		Crack.m_fEndRadius = _pBlow->m_fWidth * ( 1.0f - 0.55f * iTo / iPoints );
		DrawCrack( _pContext, &Crack );

		if ( m_Random.Range( 0.0f, 1.0f ) < 0.35f )
		{
			// a hair that leads nowhere
			const float fX = Crack.m_vEnd.x - Crack.m_vStart.x;
			const float fY = Crack.m_vEnd.y - Crack.m_vStart.y;
			const float fTurn = m_Random.Range( 0.4f, 0.9f ) * ( m_Random.Next() % 2u == 0u ? 1.0f : -1.0f );
			const float fLong = m_Random.Range( 0.3f, 0.7f );
			SEDrawCapsuleDesc Hair;
			Hair.m_vStart = Crack.m_vEnd;
			Hair.m_vEnd.x = Hair.m_vStart.x + ( fX * std::cos( fTurn ) - fY * std::sin( fTurn ) ) * fLong;
			Hair.m_vEnd.y = Hair.m_vStart.y + ( fX * std::sin( fTurn ) + fY * std::cos( fTurn ) ) * fLong;
			Hair.m_fStartRadius = 0.5f * _pBlow->m_fWidth;
			Hair.m_fEndRadius = 0.15f * _pBlow->m_fWidth;
			DrawCrack( _pContext, &Hair );
		}
	}
	if ( iTo % s_iSteps != 0 )
	{
		return;
	}

	// a ring is complete, and with it the pieces inside
	const int iRing = iTo / s_iSteps;
	const float fFalling = _pContext->m_pSettings->m_iHabit / 100.0f;
	const float fHurry = Mix( 2.2f, 0.35f, _pContext->m_pSettings->m_iActivity / 100.0f );
	for ( int iRay = 0; iRay < _pBlow->m_iRays; ++iRay )
	{
		const int iNext = ( iRay + 1 ) % _pBlow->m_iRays;
		const size_t uiRing = static_cast<size_t>( iRay ) * ( _pBlow->m_iRings + 1 ) + iRing;
		if ( _pBlow->m_Joined[ uiRing ] )
		{
			Crack.m_fStartRadius = 0.7f * _pBlow->m_fWidth;
			Crack.m_fEndRadius = Crack.m_fStartRadius;
			Crack.m_vStart = _pBlow->m_Points[ static_cast<size_t>( iRay ) * iPoints + iTo ];
			for ( int i = 0; i < s_iKinks; ++i )
			{
				Crack.m_vEnd = _pBlow->m_Kinks[ uiRing * s_iKinks + i ];
				DrawCrack( _pContext, &Crack );
				Crack.m_vStart = Crack.m_vEnd;
			}
			Crack.m_vEnd = _pBlow->m_Points[ static_cast<size_t>( iNext ) * iPoints + iTo ];
			DrawCrack( _pContext, &Crack );
		}

		const int iCell = iRay * _pBlow->m_iRings + iRing - 1;
		SECell* pCell = &_pBlow->m_Cells[ iCell ];
		pCell->m_bCracked = true;
		// without a crack between them, two pieces are one and shine alike
		const bool bOwn = iRing == 1 || _pBlow->m_Joined[ uiRing - 1 ];
		pCell->m_fGlint = bOwn ? m_Random.Range( -1.0f, 1.0f ) : _pBlow->m_Cells[ iCell - 1 ].m_fGlint;
		if ( m_Random.Range( 0.0f, 1.0f ) < 1.4f * fFalling )
		{
			pCell->m_fFallTimer = m_Random.Range( 0.6f, 5.0f + 3.0f * iRing ) * fHurry;
		}
		GetOutline( _pBlow, iCell );
		const float fLight = pCell->m_fGlint > 0.0f ? 1.0f : 0.0f;
		const SEColor Glint = { fLight, fLight, fLight, 0.11f * std::fabs( pCell->m_fGlint ) };
		const RECT Bounds = GetBounds( &m_Outline, &m_Layer );
		FillOutline( &m_Outline, &Bounds, [ this, &Glint ]( int _iX, int _iY )
		{
			if ( !IsHole( _iX, _iY ) )
			{
				m_Layer.BlendPixel( _iX, _iY, &Glint, 1.0f );
			}
		} );
	}
}

void SECracks::UpdateCells( const SEModeContext* _pContext, SEBlow* _pBlow )
{
	for ( size_t i = 0; i < _pBlow->m_Cells.size(); ++i )
	{
		SECell* pCell = &_pBlow->m_Cells[ i ];
		if ( !pCell->m_bCracked || pCell->m_bGone || pCell->m_fFallTimer < 0.0f )
		{
			continue;
		}
		pCell->m_fFallTimer = (std::max)( 0.0f, pCell->m_fFallTimer - _pContext->m_fDeltaTime );
		if ( pCell->m_fFallTimer <= 0.0f && m_Pieces.size() < s_uiMostPieces )
		{
			pCell->m_bGone = true;
			BreakOut( _pContext, _pBlow, static_cast<int>( i ) );
		}
	}
}

void SECracks::GetOutline( const SEBlow* _pBlow, int _iCell )
{
	const int iRay = _iCell / _pBlow->m_iRings;
	const int iRing = _iCell % _pBlow->m_iRings;
	const size_t uiPoints = static_cast<size_t>( _pBlow->m_iRings ) * s_iSteps + 1;
	const size_t uiA = iRay * uiPoints + iRing * s_iSteps;
	const size_t uiB = ( iRay + 1 ) % _pBlow->m_iRays * uiPoints + iRing * s_iSteps;
	const size_t uiKink = static_cast<size_t>( iRay ) * ( _pBlow->m_iRings + 1 ) + iRing;
	m_Outline.clear();
	for ( int i = 0; i <= s_iSteps; ++i )
	{
		m_Outline.push_back( _pBlow->m_Points[ uiA + i ] );
	}
	for ( int i = 0; i < s_iKinks; ++i )
	{
		m_Outline.push_back( _pBlow->m_Kinks[ ( uiKink + 1 ) * s_iKinks + i ] );
	}
	for ( int i = s_iSteps; i >= 0; --i )
	{
		m_Outline.push_back( _pBlow->m_Points[ uiB + i ] );
	}
	for ( int i = s_iKinks - 1; i >= 0 && iRing > 0; --i )
	{
		m_Outline.push_back( _pBlow->m_Kinks[ uiKink * s_iKinks + i ] );
	}
}

void SECracks::BreakOut( const SEModeContext* _pContext, SEBlow* _pBlow, int _iCell )
{
	GetOutline( _pBlow, _iCell );
	const RECT Bounds = GetBounds( &m_Outline, &m_Layer );
	SEPiece Piece;
	Piece.m_iWidth = Bounds.right - Bounds.left;
	Piece.m_iHeight = Bounds.bottom - Bounds.top;
	if ( Piece.m_iWidth <= 0 || Piece.m_iHeight <= 0 )
	{
		return;
	}
	Piece.m_Pixels.assign( static_cast<size_t>( Piece.m_iWidth ) * Piece.m_iHeight, 0u );

	const bool bReady = _pContext->m_pCapture != nullptr && _pContext->m_pCapture->IsReady();
	bool bAnything = false;
	FillOutline( &m_Outline, &Bounds, [ & ]( int _iX, int _iY )
	{
		// another blow may have taken part of it already
		if ( IsHole( _iX, _iY ) )
		{
			return;
		}
		bAnything = true;
		// the preview has no desktop behind it
		const uint32 uiDesktop = bReady ? _pContext->m_pCapture->GetPixel( _iX, _iY ) : 0xFFE4DCCEu;
		Piece.m_Pixels[ static_cast<size_t>( _iY - Bounds.top ) * Piece.m_iWidth + _iX - Bounds.left ] = uiDesktop | 0xFF000000u;
		const SEColor Hole = GetHoleColor( _pContext, _iX, _iY );
		m_Layer.BlendPixel( _iX, _iY, &Hole, 1.0f );
	} );
	if ( !bAnything )
	{
		return;
	}

	// a pixel that hangs on to nothing goes too
	const int iWidth = m_Layer.GetWidth();
	for ( int iY = (std::max)( 1, static_cast<int>( Bounds.top ) - 1 ); iY < (std::min)( m_Layer.GetHeight() - 1, static_cast<int>( Bounds.bottom ) + 1 ); ++iY )
	{
		for ( int iX = (std::max)( 1, static_cast<int>( Bounds.left ) - 1 ); iX < (std::min)( iWidth - 1, static_cast<int>( Bounds.right ) + 1 ); ++iX )
		{
			int iAround = 0;
			for ( int i = 0; i < 9 && !IsHole( iX, iY ); ++i )
			{
				iAround += IsHole( iX + i % 3 - 1, iY + i / 3 - 1 ) ? 1 : 0;
			}
			if ( iAround >= 6 )
			{
				const SEColor Hole = GetHoleColor( _pContext, iX, iY );
				m_Layer.BlendPixel( iX, iY, &Hole, 1.0f );
			}
		}
	}

	// the thickness of the glass that is still there; what is already a hole takes no line
	SEDrawCapsuleDesc Rim;
	Rim.m_Color = { 0.85f, 0.93f, 0.96f, 0.6f };
	Rim.m_fStartRadius = 1.1f * _pContext->m_fDpiScale;
	Rim.m_fEndRadius = Rim.m_fStartRadius;
	for ( size_t i = 0; i < m_Outline.size(); ++i )
	{
		Rim.m_vStart = m_Outline[ i ];
		Rim.m_vEnd = m_Outline[ ( i + 1 ) % m_Outline.size() ];
		DrawLine( _pContext, &Rim );
	}

	Piece.m_vPosition = { 0.5f * ( Bounds.left + Bounds.right ), 0.5f * ( Bounds.top + Bounds.bottom ) };
	const float fSmall = 1.0f / ( 1.0f + 0.004f * (std::max)( Piece.m_iWidth, Piece.m_iHeight ) );
	Piece.m_vVelocity.x = m_Random.Range( -60.0f, 60.0f ) * _pContext->m_fDpiScale;
	Piece.m_fSpin = m_Random.Range( -2.6f, 2.6f ) * fSmall;
	Piece.m_fTumbleSpeed = m_Random.Range( -4.0f, 4.0f ) * fSmall;
	// large pieces are louder and lower
	const SEPlayAtDesc Sound = { .m_iSound = eSESound_Shatter, .m_vPosition = Piece.m_vPosition, .m_fVolume = 0.15f + 0.8f * ( 1.0f - fSmall ), .m_fPitch = 0.75f + 0.6f * fSmall };
	PlayAt( _pContext, &Sound );
	m_Pieces.push_back( std::move( Piece ) );
}

void SECracks::UpdateFalling( const SEModeContext* _pContext )
{
	const float fDelta = _pContext->m_fDeltaTime;
	const float fFall = s_fGravity * _pContext->m_fDpiScale * fDelta;
	for ( SEPiece& Piece : m_Pieces )
	{
		Piece.m_vVelocity.y += fFall;
		Piece.m_vPosition.x += Piece.m_vVelocity.x * fDelta;
		Piece.m_vPosition.y += Piece.m_vVelocity.y * fDelta;
		Piece.m_fAngle += Piece.m_fSpin * fDelta;
		Piece.m_fTumble += Piece.m_fTumbleSpeed * fDelta;
	}
	std::erase_if( m_Pieces, [ _pContext ]( const SEPiece& _Piece )
	{
		return _Piece.m_vPosition.y - 0.5f * ( _Piece.m_iWidth + _Piece.m_iHeight ) > _pContext->m_fHeight;
	} );
	for ( SESplinter& Splinter : m_Splinters )
	{
		Splinter.m_vVelocity.y += fFall;
		Splinter.m_vPosition.x += Splinter.m_vVelocity.x * fDelta;
		Splinter.m_vPosition.y += Splinter.m_vVelocity.y * fDelta;
		Splinter.m_fLife -= fDelta;
	}
	std::erase_if( m_Splinters, []( const SESplinter& _Splinter )
	{
		return _Splinter.m_fLife <= 0.0f;
	} );
}

void SECracks::Mend( const SEModeContext* _pContext )
{
	if ( m_iMended == 0 )
	{
		bool bDone = m_iStrikes > 0 && !_pContext->IsArmed() && m_iStrikes >= _pContext->m_pSettings->m_iCount && m_Pieces.empty();
		for ( const SEBlow& Blow : m_Blows )
		{
			bDone = bDone && Blow.m_iStep >= Blow.m_iRings * s_iSteps;
			for ( const SECell& Cell : Blow.m_Cells )
			{
				bDone = bDone && ( Cell.m_bGone || Cell.m_fFallTimer < 0.0f );
			}
		}
		if ( !bDone )
		{
			m_fDoneTime = 0.0f;
			return;
		}
	}

	m_fDoneTime += _pContext->m_fDeltaTime;
	if ( m_fDoneTime < s_fRestTime + m_iMended * s_fMendStepTime )
	{
		return;
	}
	m_Blows.clear();
	++m_iMended;
	if ( m_iMended > s_iMendSteps )
	{
		StartOver( _pContext );
		m_fStrikeTimer = 3.0f;
		return;
	}
	m_Layer.Fade( 0.72f );
}

bool SECracks::IsHole( int _iX, int _iY ) const
{
	return m_Layer.GetPixels()[ static_cast<size_t>( _iY ) * m_Layer.GetWidth() + _iX ] >> 24 == 0xFF;
}

SEColor SECracks::GetHoleColor( const SEModeContext* _pContext, int _iX, int _iY ) const
{
	const float fScale = 1.0f / _pContext->m_fDpiScale;
	const float fRough = GetNoise( _iX * 0.018f * fScale, _iY * 0.018f * fScale );
	const float fFine = GetNoise( _iX * 0.07f * fScale + 40.0f, _iY * 0.07f * fScale + 40.0f );
	if ( _pContext->m_pSettings->m_iColors == eSECrackColors_Lava )
	{
		// dark crust with fire between
		// veins along a line of a noise that is bent by another, so that no grid shows
		const float fBendX = _iX * fScale + 90.0f * fRough;
		const float fBendY = _iY * fScale + 90.0f * GetNoise( _iX * 0.018f * fScale + 80.0f, _iY * 0.018f * fScale + 20.0f );
		const float fVein = GetNoise( ( 0.8f * fBendX - 0.6f * fBendY ) * 0.022f, ( 0.6f * fBendX + 0.8f * fBendY ) * 0.022f );
		const float fHeat = SmoothStep( 0.34f, 0.0f, std::fabs( 0.85f * fVein + 0.15f * fFine - 0.5f ) * 2.4f );
		return { 0.10f + 0.90f * fHeat, 0.02f + 0.50f * fHeat * fHeat, 0.02f + 0.10f * fHeat * fHeat * fHeat, 1.0f };
	}
	const float fDust = 0.010f + 0.030f * fRough * fFine;
	return { fDust, fDust, 1.25f * fDust, 1.0f };
}

SEColor SECracks::GetCrackColor( const SEModeContext* _pContext, const SEVec2* _pPoint ) const
{
	switch ( _pContext->m_pSettings->m_iColors )
	{
	case eSECrackColors_Lava:
		return { 1.0f, 0.62f, 0.16f, 0.95f };
	case eSECrackColors_Rainbow:
	{
		SEColor Rainbow = GetHueColor( ( _pPoint->x + _pPoint->y ) / _pContext->m_fHeight );
		Rainbow.a = 0.9f;
		return Rainbow;
	}
	case eSECrackColors_Custom:
	{
		SEColor Custom = GetCustomColor( _pContext->m_pSettings );
		Custom.a = 0.9f;
		return Custom;
	}
	case eSECrackColors_Stone:
		return { 0.03f, 0.025f, 0.02f, 0.92f };
	default:
		return { 0.05f, 0.07f, 0.08f, 0.70f };
	}
}

void SECracks::DrawLine( const SEModeContext* _pContext, const SEDrawCapsuleDesc* _pDesc )
{
	const SEVec2 vA = _pDesc->m_vStart;
	const SEVec2 vB = _pDesc->m_vEnd;
	const float fReach = (std::max)( _pDesc->m_fStartRadius, _pDesc->m_fEndRadius ) + 0.5f * _pDesc->m_fSoftness + 0.5f;
	const int iLeft = static_cast<int>( std::clamp( (std::min)( vA.x, vB.x ) - fReach, 0.0f, _pContext->m_fWidth ) );
	const int iTop = static_cast<int>( std::clamp( (std::min)( vA.y, vB.y ) - fReach, 0.0f, _pContext->m_fHeight ) );
	const int iRight = static_cast<int>( std::clamp( (std::max)( vA.x, vB.x ) + fReach + 1.0f, 0.0f, static_cast<float>( m_Layer.GetWidth() ) ) );
	const int iBottom = static_cast<int>( std::clamp( (std::max)( vA.y, vB.y ) + fReach + 1.0f, 0.0f, static_cast<float>( m_Layer.GetHeight() ) ) );
	const float fAxisX = vB.x - vA.x;
	const float fAxisY = vB.y - vA.y;
	const float fInvLengthSq = 1.0f / (std::max)( fAxisX * fAxisX + fAxisY * fAxisY, 0.0001f );
	for ( int iY = iTop; iY < iBottom; ++iY )
	{
		for ( int iX = iLeft; iX < iRight; ++iX )
		{
			const float fX = iX + 0.5f - vA.x;
			const float fY = iY + 0.5f - vA.y;
			const float fT = std::clamp( ( fX * fAxisX + fY * fAxisY ) * fInvLengthSq, 0.0f, 1.0f );
			const float fOffX = fX - fAxisX * fT;
			const float fOffY = fY - fAxisY * fT;
			const float fRadius = Mix( _pDesc->m_fStartRadius, _pDesc->m_fEndRadius, fT );
			const float fCoverage = std::clamp( ( fRadius - std::sqrt( fOffX * fOffX + fOffY * fOffY ) ) / _pDesc->m_fSoftness + 0.5f, 0.0f, 1.0f );
			// a crack ends where there is no glass
			if ( fCoverage > 0.0f && !IsHole( iX, iY ) )
			{
				m_Layer.BlendPixel( iX, iY, &_pDesc->m_Color, fCoverage );
			}
		}
	}
}

void SECracks::DrawCrack( const SEModeContext* _pContext, const SEDrawCapsuleDesc* _pDesc )
{
	const int iColors = _pContext->m_pSettings->m_iColors;
	SEDrawCapsuleDesc Line = *_pDesc;
	Line.m_Color = GetCrackColor( _pContext, &_pDesc->m_vStart );
	if ( iColors >= eSECrackColors_Lava )
	{
		// a glow around it
		SEDrawCapsuleDesc Glow = Line;
		Glow.m_Color = { Line.m_Color.r, 0.5f * Line.m_Color.g, 0.5f * Line.m_Color.b, 0.30f };
		Glow.m_fSoftness = 1.0f + 9.0f * _pDesc->m_fStartRadius;
		DrawLine( _pContext, &Glow );
	}
	else
	{
		// the far wall of the crack catches the light, which also shows it on a dark desktop
		SEDrawCapsuleDesc Wall = Line;
		const float fOff = 0.9f * _pDesc->m_fStartRadius + 0.3f;
		Wall.m_vStart = { Line.m_vStart.x + fOff, Line.m_vStart.y + fOff };
		Wall.m_vEnd = { Line.m_vEnd.x + fOff, Line.m_vEnd.y + fOff };
		Wall.m_Color = { 1.0f, 1.0f, 1.0f, iColors == eSECrackColors_Stone ? 0.28f : 0.75f };
		DrawLine( _pContext, &Wall );
	}
	DrawLine( _pContext, &Line );
}

void SECracks::Draw( SECanvas* _pCanvas ) const
{
	for ( const SEPiece& Piece : m_Pieces )
	{
		DrawPiece( _pCanvas, &Piece );
	}
	SEDrawCapsuleDesc Shape;
	for ( const SESplinter& Splinter : m_Splinters )
	{
		Shape.m_vStart = Splinter.m_vPosition;
		Shape.m_vEnd.x = Splinter.m_vPosition.x + 1.5f * Splinter.m_fSize * std::cos( Splinter.m_fLife * 14.0f );
		Shape.m_vEnd.y = Splinter.m_vPosition.y + 1.5f * Splinter.m_fSize * std::sin( Splinter.m_fLife * 14.0f );
		Shape.m_fStartRadius = 0.6f * Splinter.m_fSize;
		Shape.m_fEndRadius = 0.2f * Splinter.m_fSize;
		const float fFlash = 0.55f + 0.45f * std::sin( Splinter.m_fLife * 23.0f );
		Shape.m_Color = { fFlash, fFlash, fFlash, (std::min)( 0.9f, 3.0f * Splinter.m_fLife ) };
		_pCanvas->DrawCapsule( &Shape );
	}
}

void SECracks::DrawPiece( SECanvas* _pCanvas, const SEPiece* _pPiece ) const
{
	const float fCos = std::cos( _pPiece->m_fAngle );
	const float fSin = std::sin( _pPiece->m_fAngle );
	// seen from the side it is thin, but never nothing
	const float fTilt = std::cos( _pPiece->m_fTumble );
	const float fSquash = (std::max)( 0.06f, std::fabs( fTilt ) );
	const float fInvSquash = 1.0f / fSquash;
	const float fHalfWidth = 0.5f * _pPiece->m_iWidth * fSquash;
	const float fHalfHeight = 0.5f * _pPiece->m_iHeight;
	const float fReachX = std::fabs( fCos ) * fHalfWidth + std::fabs( fSin ) * fHalfHeight + 1.0f;
	const float fReachY = std::fabs( fSin ) * fHalfWidth + std::fabs( fCos ) * fHalfHeight + 1.0f;
	const int iLeft = (std::max)( 0, static_cast<int>( _pPiece->m_vPosition.x - fReachX ) );
	const int iTop = (std::max)( 0, static_cast<int>( _pPiece->m_vPosition.y - fReachY ) );
	const int iRight = (std::min)( _pCanvas->GetWidth(), static_cast<int>( _pPiece->m_vPosition.x + fReachX ) + 1 );
	const int iBottom = (std::min)( _pCanvas->GetHeight(), static_cast<int>( _pPiece->m_vPosition.y + fReachY ) + 1 );
	// darker as it turns away, with a flash when it faces the lamp
	const float fShade = 0.45f + 0.55f * fSquash;
	const float fFlash = 0.35f * SmoothStep( 0.12f, 0.0f, std::fabs( std::sin( _pPiece->m_fTumble + 0.7f ) ) ) * SmoothStep( 0.0f, 0.3f, std::fabs( _pPiece->m_fTumble ) );
	const auto GetTexel = [ _pPiece ]( int _iU, int _iV ) -> uint32
	{
		const bool bInside = _iU >= 0 && _iV >= 0 && _iU < _pPiece->m_iWidth && _iV < _pPiece->m_iHeight;
		return bInside ? _pPiece->m_Pixels[ static_cast<size_t>( _iV ) * _pPiece->m_iWidth + _iU ] : 0u;
	};
	for ( int iY = iTop; iY < iBottom; ++iY )
	{
		for ( int iX = iLeft; iX < iRight; ++iX )
		{
			const float fX = iX + 0.5f - _pPiece->m_vPosition.x;
			const float fY = iY + 0.5f - _pPiece->m_vPosition.y;
			const int iU = static_cast<int>( std::floor( ( fX * fCos + fY * fSin ) * fInvSquash + 0.5f * _pPiece->m_iWidth ) );
			const int iV = static_cast<int>( std::floor( fY * fCos - fX * fSin + fHalfHeight ) );
			const uint32 uiPixel = GetTexel( iU, iV );
			if ( uiPixel == 0 )
			{
				continue;
			}
			// the broken edge is bright on the side of the lamp and dark on the other
			float fEdge = 0.0f;
			fEdge = GetTexel( iU - 2, iV - 2 ) == 0 ? 0.45f : fEdge;
			fEdge = GetTexel( iU + 2, iV + 2 ) == 0 ? -0.30f : fEdge;
			const float fAdd = fFlash + fEdge;
			SEColor Color;
			Color.r = std::clamp( ( ( uiPixel >> 16 ) & 0xFF ) / 255.0f * fShade + fAdd, 0.0f, 1.0f );
			Color.g = std::clamp( ( ( uiPixel >> 8 ) & 0xFF ) / 255.0f * fShade + fAdd, 0.0f, 1.0f );
			Color.b = std::clamp( ( uiPixel & 0xFF ) / 255.0f * fShade + fAdd, 0.0f, 1.0f );
			_pCanvas->BlendPixel( iX, iY, &Color, 1.0f );
		}
	}
}
