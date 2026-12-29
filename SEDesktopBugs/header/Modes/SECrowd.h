// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <vector>
#include <Core/SERandom.h>
#include <Modes/SEMode.h>

/// Keeps creatures from standing on each other, and gives them a place to gather that moves now and then.
class SECrowd
{
public:
	void Initialize( uint32 _uiSeed );
	/// forgets the members, and moves the gathering place when it is time
	void BeginFrame( const SEModeContext* _pContext );
	/// _fRadius is the room it wants for itself
	void Add( const SEVec2* _pPosition, float _fRadius );
	/// how far to move a member, counted in the order of Add, so that it stands free
	SEVec2 GetPush( size_t _uiMember ) const;

	SEVec2 GetGathering() const
	{
		return m_vGathering;
	}

private:
	struct SEMember
	{
		SEVec2 m_vPosition;
		float m_fRadius = 0.0f;
	};

	std::vector<SEMember> m_Members;
	SERandom m_Random;
	SEVec2 m_vGathering;
	float m_fGatheringTimer = 0.0f;
};
