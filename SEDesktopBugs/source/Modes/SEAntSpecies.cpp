// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Modes/SEAntSpecies.h>
#include <Modes/SECreatureTools.h>

using namespace SECreatureTools;

const SEAntSpecies* SEAntSpecies::Get( int _iType )
{
	static const SEAntSpecies s_Species[ eSEAntType_Count ] = {
		{ .m_wszName = L"Garden ant", .m_fFur = 0.35f,
			.m_HeadColor = { 0.17f, 0.095f, 0.06f }, .m_ChestColor = { 0.21f, 0.12f, 0.07f }, .m_AbdomenColor = { 0.12f, 0.07f, 0.05f }, .m_BandColor = { 0.34f, 0.22f, 0.13f },
			.m_LegColor = { 0.31f, 0.17f, 0.09f }, .m_PaleColor = { 0.95f, 0.60f, 0.32f } },
		{ .m_wszName = L"Fire ant", .m_fSize = 0.78f, .m_fSpeed = 1.35f, .m_fRestless = 1.9f, .m_fAbdomen = 0.44f, .m_fAbdomenLength = 1.25f, .m_fGloss = 0.85f, .m_fFur = 0.1f,
			.m_HeadColor = { 0.62f, 0.19f, 0.06f }, .m_ChestColor = { 0.66f, 0.22f, 0.07f }, .m_AbdomenColor = { 0.23f, 0.07f, 0.04f }, .m_BandColor = { 0.55f, 0.20f, 0.08f },
			.m_LegColor = { 0.64f, 0.24f, 0.09f }, .m_PaleColor = { 1.0f, 0.42f, 0.22f } },
		{ .m_wszName = L"Carpenter ant", .m_fSize = 1.45f, .m_fSpeed = 0.8f, .m_fRestless = 0.7f, .m_fHead = 0.40f, .m_fChest = 0.28f, .m_fAbdomen = 0.58f, .m_fAbdomenLength = 1.75f, .m_fFur = 0.7f,
			.m_HeadColor = { 0.06f, 0.055f, 0.06f }, .m_ChestColor = { 0.075f, 0.06f, 0.06f }, .m_AbdomenColor = { 0.06f, 0.05f, 0.05f }, .m_BandColor = { 0.36f, 0.27f, 0.15f },
			.m_LegColor = { 0.13f, 0.075f, 0.055f }, .m_PaleColor = { 0.78f, 0.80f, 0.90f } },
		{ .m_wszName = L"Soldier", .m_fSize = 1.35f, .m_fSpeed = 0.9f, .m_fRestless = 0.6f, .m_fHead = 0.56f, .m_fAbdomen = 0.44f, .m_fAbdomenLength = 1.3f, .m_fGloss = 0.8f, .m_fFur = 0.1f, .m_bJaws = true,
			.m_HeadColor = { 0.58f, 0.27f, 0.09f }, .m_ChestColor = { 0.40f, 0.17f, 0.06f }, .m_AbdomenColor = { 0.21f, 0.09f, 0.04f }, .m_BandColor = { 0.44f, 0.23f, 0.10f },
			.m_LegColor = { 0.44f, 0.20f, 0.07f }, .m_PaleColor = { 1.0f, 0.68f, 0.34f } },
		{ .m_wszName = L"Leafcutter", .m_fSize = 1.05f, .m_fHead = 0.45f, .m_fChest = 0.24f, .m_fAbdomen = 0.41f, .m_fAbdomenLength = 1.05f, .m_fLegs = 1.25f, .m_fGloss = 0.15f, .m_fFur = 0.5f, .m_bSpines = true,
			.m_HeadColor = { 0.43f, 0.21f, 0.09f }, .m_ChestColor = { 0.40f, 0.19f, 0.08f }, .m_AbdomenColor = { 0.34f, 0.16f, 0.07f }, .m_BandColor = { 0.48f, 0.27f, 0.12f },
			.m_LegColor = { 0.45f, 0.23f, 0.10f }, .m_PaleColor = { 0.95f, 0.75f, 0.42f } },
		{ .m_wszName = L"Queen", .m_fSize = 1.7f, .m_fSpeed = 0.55f, .m_fRestless = 0.5f, .m_fHead = 0.37f, .m_fChest = 0.42f, .m_fAbdomen = 0.66f, .m_fAbdomenLength = 2.4f, .m_fFur = 0.4f, .m_bWings = true,
			.m_HeadColor = { 0.21f, 0.10f, 0.055f }, .m_ChestColor = { 0.24f, 0.12f, 0.06f }, .m_AbdomenColor = { 0.21f, 0.105f, 0.05f }, .m_BandColor = { 0.56f, 0.36f, 0.17f },
			.m_LegColor = { 0.38f, 0.20f, 0.09f }, .m_PaleColor = { 1.0f, 0.74f, 0.38f } },
	};
	return &s_Species[ _iType ];
}

const SEWing* SEAntSpecies::GetWing()
{
	static const SEWing s_Wing = { .m_fLength = 3.9f, .m_fWidth = 1.25f, .m_Membrane = { 0.86f, 0.82f, 0.72f, 0.30f }, .m_Vein = { 0.42f, 0.27f, 0.12f, 0.8f } };
	return &s_Wing;
}

SEBodyPoint SEAntSpecies::GetSurface( const void* _pSpecies, float _fX, float _fY )
{
	const SEAntSpecies* pSpecies = static_cast<const SEAntSpecies*>( _pSpecies );
	SEBodyPoint Point;
	pSpecies->AddChest( &Point, _fX, _fY );
	pSpecies->AddAbdomen( &Point, _fX, _fY );
	pSpecies->AddHead( &Point, _fX, _fY );
	return Point;
}

void SEAntSpecies::AddAbdomen( SEBodyPoint* _pPoint, float _fX, float _fY ) const
{
	const float fHalf = 0.5f * m_fAbdomenLength;
	const float fX = ( _fX + 0.70f + fHalf ) / fHalf;
	// a drop: round in front and pointed at the tail
	const float fY = _fY / ( m_fAbdomen * ( 1.0f - 0.24f * SmoothStep( 0.1f, -1.0f, fX ) ) );
	const float fRim = std::pow( std::fabs( fX ), 2.2f ) + fY * fY;
	if ( fRim >= 1.0f )
	{
		return;
	}

	// four plates, each sliding under the one in front of it
	const float fPlate = ( 1.0f - fX + 0.16f * fY * fY ) * 1.9f;
	const float fAcross = fPlate - std::floor( fPlate );
	const float fStrand = GetNoise( _fX * 9.0f, _fY * 30.0f );
	const bool bFirst = fPlate < 1.0f;
	_pPoint->m_fHeight = 0.92f * m_fAbdomen * std::sqrt( 1.0f - fRim ) + m_fAbdomen * ( 0.05f * SmoothStep( 1.0f, 0.86f, fAcross ) + 0.02f * m_fFur * fStrand );
	const float fBand = bFirst ? 0.0f : 0.75f * SmoothStep( 0.16f, 0.03f, fAcross );
	const SEColor Skin = MixColors( &m_AbdomenColor, &m_BandColor, (std::max)( fBand, 0.45f * m_fFur * SmoothStep( 0.62f, 0.95f, fStrand ) ) );
	const float fShade = 0.86f + 0.28f * GetNoise( _fX * 5.0f, _fY * 5.0f );
	_pPoint->m_Color = { Skin.r * fShade, Skin.g * fShade, Skin.b * fShade, 1.0f };
	_pPoint->m_fGloss = m_fGloss;
}

void SEAntSpecies::AddChest( SEBodyPoint* _pPoint, float _fX, float _fY ) const
{
	// collar, back and rear of the chest, then the little node of the waist
	const float fParts[ 4 ][ 4 ] = {
		{ 0.46f, 0.31f, 1.00f, 1.00f }, { 0.09f, 0.27f, 0.80f, 0.92f }, { -0.24f, 0.27f, 0.72f, 0.80f }, { -0.60f, 0.11f, 0.45f, 0.75f },
	};
	for ( const auto& fPart : fParts )
	{
		const float fX = ( _fX - fPart[ 0 ] ) / fPart[ 1 ];
		const float fY = _fY / ( m_fChest * fPart[ 2 ] );
		const float fRim = fX * fX + fY * fY;
		if ( fRim >= 1.0f )
		{
			continue;
		}
		const float fHeight = m_fChest * fPart[ 3 ] * std::sqrt( 1.0f - fRim );
		if ( fHeight > _pPoint->m_fHeight )
		{
			_pPoint->m_fHeight = fHeight;
			const float fShade = ( 0.78f + 0.22f * SmoothStep( 0.0f, 0.35f, 1.0f - fRim ) ) * ( 0.88f + 0.24f * GetNoise( _fX * 12.0f, _fY * 12.0f ) );
			_pPoint->m_Color = { m_ChestColor.r * fShade, m_ChestColor.g * fShade, m_ChestColor.b * fShade, 1.0f };
			_pPoint->m_fGloss = 0.8f * m_fGloss;
		}
	}
}

void SEAntSpecies::AddHead( SEBodyPoint* _pPoint, float _fX, float _fY ) const
{
	const float fX = ( _fX - GetHeadMiddle() ) / ( 1.05f * m_fHead );
	const float fSide = std::fabs( _fY ) / m_fHead;
	if ( !m_bJaws )
	{
		// closed jaws, meeting in a blunt triangle
		const float fJaw = ( _fX - GetHeadFront() + 0.14f * m_fHead ) / ( 0.50f * m_fHead );
		const float fWide = 0.52f * ( 1.0f - 0.65f * fJaw );
		if ( fJaw > 0.0f && fJaw < 1.0f && fSide < fWide )
		{
			_pPoint->m_fHeight = 0.30f * m_fHead * std::sqrt( 1.0f - fSide / fWide ) * SmoothStep( 0.0f, 0.10f, fSide );
			_pPoint->m_Color = { 0.8f * m_LegColor.r, 0.7f * m_LegColor.g, 0.7f * m_LegColor.b, 1.0f };
			_pPoint->m_fGloss = m_fGloss;
		}
	}

	// broad and slightly heart shaped behind, narrower at the mouth
	const float fY = fSide / ( 1.0f - 0.26f * SmoothStep( -0.1f, 1.0f, fX ) );
	const float fNotch = 0.16f * SmoothStep( 0.45f, 0.0f, fSide ) * SmoothStep( -0.5f, -1.0f, fX );
	const float fRim = std::pow( std::fabs( fX ), 2.5f ) + std::pow( fY, 2.5f ) + fNotch;
	if ( fRim < 1.0f )
	{
		const float fRidge = std::exp( -( fSide - 0.24f ) * ( fSide - 0.24f ) / 0.004f ) * SmoothStep( 0.1f, 0.4f, fX ) * SmoothStep( 0.95f, 0.7f, fX );
		_pPoint->m_fHeight = m_fHead * ( 0.80f * std::sqrt( 1.0f - fRim ) + 0.05f * fRidge );
		const float fShade = 0.90f + 0.20f * GetNoise( _fX * 14.0f / m_fHead * 0.36f, _fY * 14.0f );
		_pPoint->m_Color = { m_HeadColor.r * fShade, m_HeadColor.g * fShade, m_HeadColor.b * fShade, 1.0f };
		_pPoint->m_fGloss = m_fGloss;
	}
	const float fEyeSize = m_bJaws ? 0.11f : 0.19f;
	const float fEyeX = ( fX - 0.12f ) / ( 1.25f * fEyeSize );
	const float fEyeY = ( fSide - 0.80f ) / fEyeSize;
	const float fEye = fEyeX * fEyeX + fEyeY * fEyeY;
	if ( fEye < 1.0f )
	{
		_pPoint->m_fHeight = m_fHead * ( 0.36f + 0.24f * std::sqrt( 1.0f - fEye ) );
		_pPoint->m_Color = { 0.025f, 0.02f, 0.02f, 1.0f };
		_pPoint->m_fGloss = 1.2f;
	}
}
