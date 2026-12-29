// Copyright Split-E, LLC. All Rights Reserved.
#pragma once

// RECT, SIZE and what goes with them. Windows brings its own; elsewhere these do the same.
#ifdef _WIN32
#include <windows.h>
#else
#include <algorithm>

struct RECT
{
	int left;
	int top;
	int right;
	int bottom;
};

struct SIZE
{
	int cx;
	int cy;
};

inline bool IsRectEmpty( const RECT* _pRect )
{
	return _pRect->right <= _pRect->left || _pRect->bottom <= _pRect->top;
}

inline bool EqualRect( const RECT* _pA, const RECT* _pB )
{
	return _pA->left == _pB->left && _pA->top == _pB->top && _pA->right == _pB->right && _pA->bottom == _pB->bottom;
}

inline void OffsetRect( RECT* _pRect, int _iX, int _iY )
{
	_pRect->left += _iX;
	_pRect->top += _iY;
	_pRect->right += _iX;
	_pRect->bottom += _iY;
}

/// false, and an empty result, when they have nothing in common; the result may be one of the two
inline bool IntersectRect( RECT* _pResult, const RECT* _pA, const RECT* _pB )
{
	const RECT Common = { (std::max)( _pA->left, _pB->left ), (std::max)( _pA->top, _pB->top ),
		(std::min)( _pA->right, _pB->right ), (std::min)( _pA->bottom, _pB->bottom ) };
	const bool bCommon = !IsRectEmpty( &Common );
	*_pResult = bCommon ? Common : RECT();
	return bCommon;
}

/// the smallest one around both, where empty ones do not count; the result may be one of the two
inline bool UnionRect( RECT* _pResult, const RECT* _pA, const RECT* _pB )
{
	const bool bA = !IsRectEmpty( _pA );
	const bool bB = !IsRectEmpty( _pB );
	const RECT Both = { (std::min)( _pA->left, _pB->left ), (std::min)( _pA->top, _pB->top ),
		(std::max)( _pA->right, _pB->right ), (std::max)( _pA->bottom, _pB->bottom ) };
	*_pResult = bA && bB ? Both : bA ? *_pA : bB ? *_pB : RECT();
	return bA || bB;
}
#endif
