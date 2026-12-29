// Copyright Split-E, LLC. All Rights Reserved.
#include <algorithm>
#include <cmath>
#include <Desktop/SECanvas.h>
#include <Desktop/SEShading.h>
#include <Desktop/SESolid.h>

namespace SESolidTools
{
	static constexpr float s_fPi = 3.14159265f;
	/// how far a shadow falls for each pixel that its part is away from the screen; a steeper lamp than SEShading's keeps it near
	static constexpr float s_fShadowX = 0.30f;
	static constexpr float s_fShadowY = 0.42f;
	/// units away from the screen where the next band of softness begins
	static constexpr float s_fBandHeight = 42.0f;

	static SEVec3 AddTimes( const SEVec3* _pA, const SEVec3* _pB, float _fTimes )
	{
		return { _pA->x + _pB->x * _fTimes, _pA->y + _pB->y * _fTimes, _pA->z + _pB->z * _fTimes };
	}

	static float Dot( const SEVec3* _pA, const SEVec3* _pB )
	{
		return _pA->x * _pB->x + _pA->y * _pB->y + _pA->z * _pB->z;
	}

	static SEVec3 Cross( const SEVec3* _pA, const SEVec3* _pB )
	{
		return { _pA->y * _pB->z - _pA->z * _pB->y, _pA->z * _pB->x - _pA->x * _pB->z, _pA->x * _pB->y - _pA->y * _pB->x };
	}

	static SEVec3 Normalize( const SEVec3* _pV )
	{
		const float fInvLength = 1.0f / std::sqrt( Dot( _pV, _pV ) + 1e-12f );
		return { _pV->x * fInvLength, _pV->y * fInvLength, _pV->z * fInvLength };
	}

	static SEVec3 GetRingPoint( const SESolidRing* _pRing, float _fAngle )
	{
		const float fCos = std::cos( _fAngle );
		const float fSin = std::sin( _fAngle );
		const float fPower = 2.0f / _pRing->m_fSquare;
		const float fAcross = std::sin( _fAngle - _pRing->m_fTwist );
		const float fReach = 1.0f - _pRing->m_fGroove * fAcross * fAcross;
		const SEVec3 vPoint = AddTimes( &_pRing->m_vCenter, &_pRing->m_vHalfU, fReach * std::copysign( std::pow( std::fabs( fCos ), fPower ), fCos ) );
		return AddTimes( &vPoint, &_pRing->m_vHalfV, fReach * std::copysign( std::pow( std::fabs( fSin ), fPower ), fSin ) );
	}

	/// a triangle on the canvas, and how much each corner counts at a place in it
	struct SEEdges
	{
		SEVec2 m_vA;
		SEVec2 m_vB;
		SEVec2 m_vC;
		float m_fInvArea = 0.0f;

		bool Initialize( const SEVec2* _pA, const SEVec2* _pB, const SEVec2* _pC )
		{
			m_vA = *_pA;
			m_vB = *_pB;
			m_vC = *_pC;
			const float fArea = ( m_vB.x - m_vA.x ) * ( m_vC.y - m_vA.y ) - ( m_vB.y - m_vA.y ) * ( m_vC.x - m_vA.x );
			m_fInvArea = std::fabs( fArea ) > 1e-6f ? 1.0f / fArea : 0.0f;
			return m_fInvArea != 0.0f;
		}

		/// false outside
		bool GetWeights( float _fX, float _fY, SEVec3* _pWeights ) const
		{
			_pWeights->y = ( ( _fX - m_vA.x ) * ( m_vC.y - m_vA.y ) - ( _fY - m_vA.y ) * ( m_vC.x - m_vA.x ) ) * m_fInvArea;
			_pWeights->z = ( ( m_vB.x - m_vA.x ) * ( _fY - m_vA.y ) - ( m_vB.y - m_vA.y ) * ( _fX - m_vA.x ) ) * m_fInvArea;
			_pWeights->x = 1.0f - _pWeights->y - _pWeights->z;
			// a little over the edge, so that no gap stays between two triangles
			return _pWeights->x >= -1e-4f && _pWeights->y >= -1e-4f && _pWeights->z >= -1e-4f;
		}

		/// brings both ends of a row closer to the triangle; a thin one that lies at a slant fills little of its box
		void Narrow( float _fY, int* _pLeft, int* _pRight ) const
		{
			const float fLeft = static_cast<float>( *_pLeft );
			const float fRight = static_cast<float>( *_pRight );
			SEVec3 vWeights;
			GetWeights( fLeft, _fY, &vWeights );
			const float fSlopeY = ( m_vC.y - m_vA.y ) * m_fInvArea;
			const float fSlopeZ = ( m_vA.y - m_vB.y ) * m_fInvArea;
			const float fEdges[ 3 ][ 2 ] = { { vWeights.x, -fSlopeY - fSlopeZ }, { vWeights.y, fSlopeY }, { vWeights.z, fSlopeZ } };
			for ( const auto& fEdge : fEdges )
			{
				if ( std::fabs( fEdge[ 1 ] ) < 1e-7f )
				{
					continue;
				}
				// one more on each side, and GetWeights decides
				const float fCross = std::clamp( fLeft - ( fEdge[ 0 ] + 1e-4f ) / fEdge[ 1 ], fLeft - 4.0f, fRight + 4.0f );
				if ( fEdge[ 1 ] > 0.0f )
				{
					*_pLeft = (std::max)( *_pLeft, static_cast<int>( std::floor( fCross ) ) - 1 );
				}
				else
				{
					*_pRight = (std::min)( *_pRight, static_cast<int>( std::ceil( fCross ) ) + 1 );
				}
			}
		}
	};

	static SEVec3 Blend( const SEVec3* _pA, const SEVec3* _pB, const SEVec3* _pC, const SEVec3* _pWeights )
	{
		return { _pA->x * _pWeights->x + _pB->x * _pWeights->y + _pC->x * _pWeights->z, _pA->y * _pWeights->x + _pB->y * _pWeights->y + _pC->y * _pWeights->z,
			_pA->z * _pWeights->x + _pB->z * _pWeights->y + _pC->z * _pWeights->z };
	}
}

using namespace SESolidTools;

void SESolid::AddTriangle( int _iA, int _iB, int _iC )
{
	m_Indices.push_back( _iA );
	m_Indices.push_back( _iB );
	m_Indices.push_back( _iC );
}

void SESolid::Add( const SEAddSolidDesc* _pDesc )
{
	const int iFirst = static_cast<int>( m_Vertices.size() );
	const int iSides = _pDesc->m_iSides;
	for ( int iRing = 0; iRing < _pDesc->m_iRings; ++iRing )
	{
		for ( int i = 0; i < iSides; ++i )
		{
			SEVertex Vertex;
			Vertex.m_vPosition = GetRingPoint( &_pDesc->m_pRings[ iRing ], 2.0f * s_fPi * i / iSides );
			Vertex.m_uiMaterial = static_cast<byte>( _pDesc->m_iMaterial );
			Vertex.m_bTurns = _pDesc->m_bTurns;
			m_Vertices.push_back( Vertex );
		}
	}
	for ( int iRing = 0; iRing + 1 < _pDesc->m_iRings; ++iRing )
	{
		const SEVec3* pCenter = &_pDesc->m_pRings[ iRing ].m_vCenter;
		for ( int i = 0; i < iSides; ++i )
		{
			const int iNext = ( i + 1 ) % iSides;
			const int iCorners[ 4 ] = { iFirst + iRing * iSides + i, iFirst + iRing * iSides + iNext, iFirst + ( iRing + 1 ) * iSides + i, iFirst + ( iRing + 1 ) * iSides + iNext };
			AddTriangle( iCorners[ 0 ], iCorners[ 1 ], iCorners[ 2 ] );
			AddTriangle( iCorners[ 1 ], iCorners[ 3 ], iCorners[ 2 ] );
			// each corner's normal comes from all that meets there
			const SEVec3 vAlong = AddTimes( &m_Vertices[ iCorners[ 3 ] ].m_vPosition, &m_Vertices[ iCorners[ 0 ] ].m_vPosition, -1.0f );
			const SEVec3 vAcross = AddTimes( &m_Vertices[ iCorners[ 2 ] ].m_vPosition, &m_Vertices[ iCorners[ 1 ] ].m_vPosition, -1.0f );
			const SEVec3 vNormal = Cross( &vAlong, &vAcross );
			const SEVec3 vOut = AddTimes( &m_Vertices[ iCorners[ 0 ] ].m_vPosition, pCenter, -1.0f );
			const float fSide = Dot( &vNormal, &vOut ) < 0.0f ? -1.0f : 1.0f;
			for ( const int iCorner : iCorners )
			{
				m_Vertices[ iCorner ].m_vNormal = AddTimes( &m_Vertices[ iCorner ].m_vNormal, &vNormal, fSide );
			}
		}
	}
	for ( size_t i = static_cast<size_t>( iFirst ); i < m_Vertices.size(); ++i )
	{
		m_Vertices[ i ].m_vNormal = Normalize( &m_Vertices[ i ].m_vNormal );
	}

	const int iLast = _pDesc->m_iRings - 1;
	const SEVec3 vStart = AddTimes( &_pDesc->m_pRings[ 0 ].m_vCenter, &_pDesc->m_pRings[ 1 ].m_vCenter, -1.0f );
	const SEVec3 vEnd = AddTimes( &_pDesc->m_pRings[ iLast ].m_vCenter, &_pDesc->m_pRings[ iLast - 1 ].m_vCenter, -1.0f );
	AddEnd( iFirst, iSides, &_pDesc->m_pRings[ 0 ].m_vCenter, &vStart );
	AddEnd( iFirst + iLast * iSides, iSides, &_pDesc->m_pRings[ iLast ].m_vCenter, &vEnd );
}

void SESolid::AddEnd( int _iFirst, int _iSides, const SEVec3* _pCenter, const SEVec3* _pOut )
{
	// corners of its own, or the edge would look round
	const int iMiddle = static_cast<int>( m_Vertices.size() );
	SEVertex Vertex = m_Vertices[ _iFirst ];
	Vertex.m_vPosition = *_pCenter;
	Vertex.m_vNormal = Normalize( _pOut );
	m_Vertices.push_back( Vertex );
	for ( int i = 0; i < _iSides; ++i )
	{
		Vertex.m_vPosition = m_Vertices[ _iFirst + i ].m_vPosition;
		m_Vertices.push_back( Vertex );
		AddTriangle( iMiddle, iMiddle + 1 + i, iMiddle + 1 + ( i + 1 ) % _iSides );
	}
}

void SESolidPainter::Place( const SEDrawSolidDesc* _pDesc )
{
	m_Desc = *_pDesc;
	const SESolidPose* pPose = &m_Desc.m_Pose;
	const float fCos = std::cos( pPose->m_fTurn );
	const float fSin = std::sin( pPose->m_fTurn );
	m_Points.resize( m_Desc.m_pSolid->m_Vertices.size() );
	for ( size_t i = 0; i < m_Points.size(); ++i )
	{
		const SESolid::SEVertex* pVertex = &m_Desc.m_pSolid->m_Vertices[ i ];
		const auto Turn = [ pPose, pVertex, fCos, fSin ]( const SEVec3* _pV ) -> SEVec3
		{
			const SEVec3 vOwn = pVertex->m_bTurns ? SEVec3{ _pV->x * fCos - _pV->y * fSin, _pV->x * fSin + _pV->y * fCos, _pV->z } : *_pV;
			return { vOwn.x * pPose->m_vX.x + vOwn.y * pPose->m_vY.x + vOwn.z * pPose->m_vZ.x, vOwn.x * pPose->m_vX.y + vOwn.y * pPose->m_vY.y + vOwn.z * pPose->m_vZ.y,
				vOwn.x * pPose->m_vX.z + vOwn.y * pPose->m_vY.z + vOwn.z * pPose->m_vZ.z };
		};
		const SEVec3 vOffset = Turn( &pVertex->m_vPosition );
		SEPoint* pPoint = &m_Points[ i ];
		pPoint->m_vWorld = AddTimes( &pPose->m_vPosition, &vOffset, pPose->m_fScale );
		pPoint->m_vNormal = Turn( &pVertex->m_vNormal );
		// never through the eye
		const float fLarger = m_Desc.m_vEye.z / (std::max)( 0.1f * m_Desc.m_vEye.z, m_Desc.m_vEye.z - pPoint->m_vWorld.z );
		pPoint->m_vShown = { m_Desc.m_vEye.x + ( pPoint->m_vWorld.x - m_Desc.m_vEye.x ) * fLarger, m_Desc.m_vEye.y + ( pPoint->m_vWorld.y - m_Desc.m_vEye.y ) * fLarger, fLarger };
	}
}

void SESolidPainter::FillTriangle( const int* _pIndices )
{
	const SEPoint* pPoints[ 3 ] = { &m_Points[ _pIndices[ 0 ] ], &m_Points[ _pIndices[ 1 ] ], &m_Points[ _pIndices[ 2 ] ] };
	const SESolid::SEVertex* pVertices[ 3 ] = { &m_Desc.m_pSolid->m_Vertices[ _pIndices[ 0 ] ], &m_Desc.m_pSolid->m_Vertices[ _pIndices[ 1 ] ], &m_Desc.m_pSolid->m_Vertices[ _pIndices[ 2 ] ] };
	SEVec2 vCorners[ 3 ];
	for ( int i = 0; i < 3; ++i )
	{
		vCorners[ i ] = { ( pPoints[ i ]->m_vShown.x - m_iLeft ) * m_iFine - 0.5f, ( pPoints[ i ]->m_vShown.y - m_iTop ) * m_iFine - 0.5f };
	}
	SEEdges Edges;
	if ( !Edges.Initialize( &vCorners[ 0 ], &vCorners[ 1 ], &vCorners[ 2 ] ) )
	{
		return;
	}
	const float fRight = static_cast<float>( m_iWidth * m_iFine - 1 );
	const float fBottom = static_cast<float>( m_iHeight * m_iFine - 1 );
	const int iLeft = static_cast<int>( std::ceil( std::clamp( (std::min)( { vCorners[ 0 ].x, vCorners[ 1 ].x, vCorners[ 2 ].x } ), 0.0f, fRight + 1.0f ) ) );
	const int iTop = static_cast<int>( std::ceil( std::clamp( (std::min)( { vCorners[ 0 ].y, vCorners[ 1 ].y, vCorners[ 2 ].y } ), 0.0f, fBottom + 1.0f ) ) );
	const int iRight = static_cast<int>( std::floor( std::clamp( (std::max)( { vCorners[ 0 ].x, vCorners[ 1 ].x, vCorners[ 2 ].x } ), -1.0f, fRight ) ) );
	const int iBottom = static_cast<int>( std::floor( std::clamp( (std::max)( { vCorners[ 0 ].y, vCorners[ 1 ].y, vCorners[ 2 ].y } ), -1.0f, fBottom ) ) );
	for ( int iY = iTop; iY <= iBottom; ++iY )
	{
		const size_t uiRow = static_cast<size_t>( iY ) * m_iWidth * m_iFine;
		int iFrom = iLeft;
		int iTo = iRight;
		Edges.Narrow( static_cast<float>( iY ), &iFrom, &iTo );
		for ( int iX = iFrom; iX <= iTo; ++iX )
		{
			SEVec3 vWeights;
			if ( !Edges.GetWeights( static_cast<float>( iX ), static_cast<float>( iY ), &vWeights ) )
			{
				continue;
			}
			// this goes evenly across the canvas even in perspective; below 1 is behind the screen
			const float fDepth = pPoints[ 0 ]->m_vShown.z * vWeights.x + pPoints[ 1 ]->m_vShown.z * vWeights.y + pPoints[ 2 ]->m_vShown.z * vWeights.z;
			if ( fDepth < 0.99999f || fDepth <= m_Depths[ uiRow + iX ] )
			{
				continue;
			}
			m_Depths[ uiRow + iX ] = fDepth;
			SESample* pSample = &m_Samples[ uiRow + iX ];
			pSample->m_vPosition = Blend( &pVertices[ 0 ]->m_vPosition, &pVertices[ 1 ]->m_vPosition, &pVertices[ 2 ]->m_vPosition, &vWeights );
			pSample->m_vNormal = Blend( &pPoints[ 0 ]->m_vNormal, &pPoints[ 1 ]->m_vNormal, &pPoints[ 2 ]->m_vNormal, &vWeights );
			pSample->m_iMaterial = pVertices[ 0 ]->m_uiMaterial;
		}
	}
}

SEColor SESolidPainter::Shade( const SESample* _pSample ) const
{
	const SESolidPaint Paint = m_Desc.m_pPaint( _pSample->m_iMaterial, &_pSample->m_vPosition );
	const SEVec3 vNormal = Normalize( &_pSample->m_vNormal );
	return SEShading::Light( &Paint.m_Color, &vNormal, Paint.m_fGloss );
}

void SESolidPainter::DrawPixel( SECanvas* _pCanvas, int _iX, int _iY )
{
	// samples of one material are painted together, which is all of them except along the edges
	SESample Groups[ 9 ];
	int iCounts[ 9 ];
	int iGroups = 0;
	for ( int iY = 0; iY < m_iFine; ++iY )
	{
		const size_t uiRow = static_cast<size_t>( _iY * m_iFine + iY ) * m_iWidth * m_iFine + static_cast<size_t>( _iX ) * m_iFine;
		for ( int iX = 0; iX < m_iFine; ++iX )
		{
			if ( m_Depths[ uiRow + iX ] <= 0.0f )
			{
				continue;
			}
			const SESample* pSample = &m_Samples[ uiRow + iX ];
			int iGroup = 0;
			while ( iGroup < iGroups && Groups[ iGroup ].m_iMaterial != pSample->m_iMaterial )
			{
				++iGroup;
			}
			if ( iGroup == iGroups )
			{
				Groups[ iGroups ] = *pSample;
				iCounts[ iGroups ] = 1;
				++iGroups;
				continue;
			}
			Groups[ iGroup ].m_vPosition = AddTimes( &Groups[ iGroup ].m_vPosition, &pSample->m_vPosition, 1.0f );
			Groups[ iGroup ].m_vNormal = AddTimes( &Groups[ iGroup ].m_vNormal, &pSample->m_vNormal, 1.0f );
			++iCounts[ iGroup ];
		}
	}
	if ( iGroups == 0 )
	{
		return;
	}
	SEColor Sum = { 0.0f, 0.0f, 0.0f, 1.0f };
	int iSamples = 0;
	for ( int i = 0; i < iGroups; ++i )
	{
		const float fShare = 1.0f / iCounts[ i ];
		Groups[ i ].m_vPosition = { Groups[ i ].m_vPosition.x * fShare, Groups[ i ].m_vPosition.y * fShare, Groups[ i ].m_vPosition.z * fShare };
		const SEColor Color = Shade( &Groups[ i ] );
		Sum.r += Color.r * iCounts[ i ];
		Sum.g += Color.g * iCounts[ i ];
		Sum.b += Color.b * iCounts[ i ];
		iSamples += iCounts[ i ];
	}
	const float fShare = 1.0f / iSamples;
	Sum = { Sum.r * fShare, Sum.g * fShare, Sum.b * fShare, 1.0f };
	_pCanvas->BlendPixel( m_iLeft + _iX, m_iTop + _iY, &Sum, static_cast<float>( iSamples ) / ( m_iFine * m_iFine ) );
}

void SESolidPainter::Draw( SECanvas* _pCanvas )
{
	SEVec2 vLow = { 1e9f, 1e9f };
	SEVec2 vHigh = { -1e9f, -1e9f };
	for ( const SEPoint& Point : m_Points )
	{
		vLow = { (std::min)( vLow.x, Point.m_vShown.x ), (std::min)( vLow.y, Point.m_vShown.y ) };
		vHigh = { (std::max)( vHigh.x, Point.m_vShown.x ), (std::max)( vHigh.y, Point.m_vShown.y ) };
	}
	const float fWidth = static_cast<float>( _pCanvas->GetWidth() );
	const float fHeight = static_cast<float>( _pCanvas->GetHeight() );
	m_iLeft = static_cast<int>( std::floor( std::clamp( vLow.x, 0.0f, fWidth ) ) );
	m_iTop = static_cast<int>( std::floor( std::clamp( vLow.y, 0.0f, fHeight ) ) );
	m_iWidth = static_cast<int>( std::ceil( std::clamp( vHigh.x, 0.0f, fWidth ) ) ) - m_iLeft;
	m_iHeight = static_cast<int>( std::ceil( std::clamp( vHigh.y, 0.0f, fHeight ) ) ) - m_iTop;
	if ( m_iWidth <= 0 || m_iHeight <= 0 )
	{
		return;
	}
	// large pixels need smoother edges
	m_iFine = m_Desc.m_Pose.m_fScale < 1.9f ? 3 : 2;
	const size_t uiSamples = static_cast<size_t>( m_iWidth ) * m_iHeight * m_iFine * m_iFine;
	m_Depths.assign( uiSamples, 0.0f );
	if ( m_Samples.size() < uiSamples )
	{
		m_Samples.resize( uiSamples );
	}
	const std::vector<int>* pIndices = &m_Desc.m_pSolid->m_Indices;
	for ( size_t i = 0; i < pIndices->size(); i += 3 )
	{
		FillTriangle( &( *pIndices )[ i ] );
	}
	for ( int iY = 0; iY < m_iHeight; ++iY )
	{
		for ( int iX = 0; iX < m_iWidth; ++iX )
		{
			DrawPixel( _pCanvas, iX, iY );
		}
	}
}

void SESolidPainter::FillShadow( const SEShadowBox* _pBox )
{
	const std::vector<int>* pIndices = &m_Desc.m_pSolid->m_Indices;
	const float fInvBand = 1.0f / ( s_fBandHeight * m_Desc.m_Pose.m_fScale );
	for ( size_t i = 0; i < pIndices->size(); i += 3 )
	{
		SEVec2 vCorners[ 3 ];
		float fAway = 0.0f;
		for ( int iCorner = 0; iCorner < 3; ++iCorner )
		{
			const SEVec3* pWorld = &m_Points[ ( *pIndices )[ i + iCorner ] ].m_vWorld;
			const float fZ = (std::max)( 0.0f, pWorld->z );
			vCorners[ iCorner ] = { ( pWorld->x + s_fShadowX * fZ - _pBox->m_fLeft ) / _pBox->m_fCell - 0.5f, ( pWorld->y + s_fShadowY * fZ - _pBox->m_fTop ) / _pBox->m_fCell - 0.5f };
			fAway += fZ / 3.0f;
		}
		SEEdges Edges;
		if ( !Edges.Initialize( &vCorners[ 0 ], &vCorners[ 1 ], &vCorners[ 2 ] ) )
		{
			continue;
		}
		float* pMask = m_Shadows[ std::clamp( static_cast<int>( fAway * fInvBand ), 0, s_iBands - 1 ) ].data();
		const int iLeft = (std::max)( 0, static_cast<int>( std::ceil( (std::min)( { vCorners[ 0 ].x, vCorners[ 1 ].x, vCorners[ 2 ].x } ) ) ) );
		const int iTop = (std::max)( 0, static_cast<int>( std::ceil( (std::min)( { vCorners[ 0 ].y, vCorners[ 1 ].y, vCorners[ 2 ].y } ) ) ) );
		const int iRight = (std::min)( _pBox->m_iWidth - 1, static_cast<int>( std::floor( (std::max)( { vCorners[ 0 ].x, vCorners[ 1 ].x, vCorners[ 2 ].x } ) ) ) );
		const int iBottom = (std::min)( _pBox->m_iHeight - 1, static_cast<int>( std::floor( (std::max)( { vCorners[ 0 ].y, vCorners[ 1 ].y, vCorners[ 2 ].y } ) ) ) );
		for ( int iY = iTop; iY <= iBottom; ++iY )
		{
			int iFrom = iLeft;
			int iTo = iRight;
			Edges.Narrow( static_cast<float>( iY ), &iFrom, &iTo );
			for ( int iX = iFrom; iX <= iTo; ++iX )
			{
				SEVec3 vWeights;
				if ( Edges.GetWeights( static_cast<float>( iX ), static_cast<float>( iY ), &vWeights ) )
				{
					pMask[ static_cast<size_t>( iY ) * _pBox->m_iWidth + iX ] = 1.0f;
				}
			}
		}
	}
}

void SESolidPainter::Blur( std::vector<float>* _pMask, const SEShadowBox* _pBox, int _iRadius )
{
	// the average of a stretch, along the rows and then along the columns, twice
	const float fShare = 1.0f / ( 2 * _iRadius + 1 );
	for ( int iPass = 0; iPass < 4; ++iPass )
	{
		const bool bRows = iPass % 2 == 0;
		const int iLines = bRows ? _pBox->m_iHeight : _pBox->m_iWidth;
		const int iLength = bRows ? _pBox->m_iWidth : _pBox->m_iHeight;
		const int iStep = bRows ? 1 : _pBox->m_iWidth;
		m_Line.resize( static_cast<size_t>( iLength ) );
		for ( int iLine = 0; iLine < iLines; ++iLine )
		{
			float* pFirst = _pMask->data() + static_cast<size_t>( iLine ) * ( bRows ? _pBox->m_iWidth : 1 );
			float fSum = 0.0f;
			for ( int i = 0; i < iLength; ++i )
			{
				m_Line[ i ] = pFirst[ static_cast<size_t>( i ) * iStep ];
			}
			for ( int i = -_iRadius; i < iLength; ++i )
			{
				fSum += i + _iRadius < iLength ? m_Line[ i + _iRadius ] : 0.0f;
				if ( i >= 0 )
				{
					pFirst[ static_cast<size_t>( i ) * iStep ] = fSum * fShare;
					fSum -= i >= _iRadius ? m_Line[ i - _iRadius ] : 0.0f;
				}
			}
		}
	}
}

void SESolidPainter::DrawShadow( SECanvas* _pCanvas, float _fAlpha )
{
	const float fScale = m_Desc.m_Pose.m_fScale;
	SEVec2 vLow = { 1e9f, 1e9f };
	SEVec2 vHigh = { -1e9f, -1e9f };
	for ( const SEPoint& Point : m_Points )
	{
		const float fZ = (std::max)( 0.0f, Point.m_vWorld.z );
		const SEVec2 vAt = { Point.m_vWorld.x + s_fShadowX * fZ, Point.m_vWorld.y + s_fShadowY * fZ };
		vLow = { (std::min)( vLow.x, vAt.x ), (std::min)( vLow.y, vAt.y ) };
		vHigh = { (std::max)( vHigh.x, vAt.x ), (std::max)( vHigh.y, vAt.y ) };
	}
	// coarse, because it is soft anyway
	const float fCell = 1.5f * fScale;
	const float fRoom = 20.0f * fScale;
	const SEShadowBox Box = { vLow.x - fRoom, vLow.y - fRoom, fCell, static_cast<int>( ( vHigh.x - vLow.x + 2.0f * fRoom ) / fCell ) + 2, static_cast<int>( ( vHigh.y - vLow.y + 2.0f * fRoom ) / fCell ) + 2 };
	for ( std::vector<float>& Mask : m_Shadows )
	{
		Mask.assign( static_cast<size_t>( Box.m_iWidth ) * Box.m_iHeight, 0.0f );
	}
	FillShadow( &Box );
	for ( int i = 0; i < s_iBands; ++i )
	{
		Blur( &m_Shadows[ i ], &Box, 1 + 2 * i );
	}
	for ( size_t i = 0; i < m_Shadows[ 0 ].size(); ++i )
	{
		m_Shadows[ 0 ][ i ] = (std::min)( 1.0f, m_Shadows[ 0 ][ i ] + m_Shadows[ 1 ][ i ] + m_Shadows[ 2 ][ i ] );
	}

	const float fWidth = static_cast<float>( _pCanvas->GetWidth() );
	const float fHeight = static_cast<float>( _pCanvas->GetHeight() );
	const int iLeft = static_cast<int>( std::clamp( Box.m_fLeft + fCell, 0.0f, fWidth ) );
	const int iTop = static_cast<int>( std::clamp( Box.m_fTop + fCell, 0.0f, fHeight ) );
	const int iRight = static_cast<int>( std::clamp( Box.m_fLeft + ( Box.m_iWidth - 1 ) * fCell, 0.0f, fWidth ) );
	const int iBottom = static_cast<int>( std::clamp( Box.m_fTop + ( Box.m_iHeight - 1 ) * fCell, 0.0f, fHeight ) );
	const SEColor Black = { 0.0f, 0.0f, 0.0f, _fAlpha };
	for ( int iY = iTop; iY < iBottom; ++iY )
	{
		const float fV = std::clamp( ( iY + 0.5f - Box.m_fTop ) / fCell - 0.5f, 0.0f, Box.m_iHeight - 1.001f );
		const int iV = static_cast<int>( fV );
		const float* pRow = &m_Shadows[ 0 ][ static_cast<size_t>( iV ) * Box.m_iWidth ];
		for ( int iX = iLeft; iX < iRight; ++iX )
		{
			const float fU = std::clamp( ( iX + 0.5f - Box.m_fLeft ) / fCell - 0.5f, 0.0f, Box.m_iWidth - 1.001f );
			const int iU = static_cast<int>( fU );
			const float fUpper = pRow[ iU ] + ( pRow[ iU + 1 ] - pRow[ iU ] ) * ( fU - iU );
			const float fLower = pRow[ iU + Box.m_iWidth ] + ( pRow[ iU + Box.m_iWidth + 1 ] - pRow[ iU + Box.m_iWidth ] ) * ( fU - iU );
			const float fShadow = fUpper + ( fLower - fUpper ) * ( fV - iV );
			if ( fShadow > 0.004f )
			{
				_pCanvas->BlendPixel( iX, iY, &Black, fShadow );
			}
		}
	}
}
