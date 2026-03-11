//
// Utility.cpp - Mathematical and geometric utility functions
//
#include "stdafx.h"
#include "resource.h"
#include "Globals.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ---------------------------------------------------------------------------
// sind - sine of angle in degrees
// ---------------------------------------------------------------------------
double sind(double angleDeg)
{
    return sin(angleDeg * M_PI / 180.0);
}

// ---------------------------------------------------------------------------
// cosd - cosine of angle in degrees
// ---------------------------------------------------------------------------
double cosd(double angleDeg)
{
    return cos(angleDeg * M_PI / 180.0);
}

// ---------------------------------------------------------------------------
// GetRandomNumber - return a random int in [0, maxVal)
// ---------------------------------------------------------------------------
int GetRandomNumber(int maxVal)
{
    if (maxVal <= 0) return 0;
    return rand() % maxVal;
}

// ---------------------------------------------------------------------------
// Round - round a double to the nearest integer (__int64)
// ---------------------------------------------------------------------------
__int64 Round(double val)
{
    if (val >= 0.0)
        return (__int64)(val + 0.5);
    else
        return (__int64)(val - 0.5);
}

// ---------------------------------------------------------------------------
// NormalizeRect - ensure left <= right and top <= bottom
// ---------------------------------------------------------------------------
void NormalizeRect(RECT* r)
{
    if (!r) return;
    if (r->left > r->right) {
        LONG tmp = r->left;
        r->left = r->right;
        r->right = tmp;
    }
    if (r->top > r->bottom) {
        LONG tmp = r->top;
        r->top = r->bottom;
        r->bottom = tmp;
    }
}

// ---------------------------------------------------------------------------
// PointInRect - test if (x, y) is inside the given rectangle
// ---------------------------------------------------------------------------
BOOL PointInRect(LONG x, LONG y, RECT* r)
{
    if (!r) return FALSE;
    return (x >= r->left && x < r->right && y >= r->top && y < r->bottom);
}
