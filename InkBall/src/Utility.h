//
// Utility.h - Utility and math function declarations
//
#pragma once
#include "stdafx.h"

// Math helpers
double   sind(double angleDeg);
double   cosd(double angleDeg);
int      GetRandomNumber(int maxVal);
__int64  Round(double val);

// Geometry helpers
void     NormalizeRect(RECT* r);
BOOL     PointInRect(LONG x, LONG y, RECT* r);
