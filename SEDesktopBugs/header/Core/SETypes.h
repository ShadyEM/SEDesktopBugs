// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <cstdint>

typedef uint8_t byte;
typedef uint32_t uint32;
typedef uint64_t uint64;

struct SEVec2
{
	float x = 0.0f;
	float y = 0.0f;
};

struct SEVec3
{
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
};

struct SEColor
{
	float r = 0.0f;
	float g = 0.0f;
	float b = 0.0f;
	float a = 1.0f;
};
