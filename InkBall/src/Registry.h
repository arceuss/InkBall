//
// Registry.h - CRegistryManager for HKCU\SOFTWARE\Microsoft\Inkball
//
#pragma once
#include "stdafx.h"

// Raw registry helpers
BOOL ReadRegValueDWORD(HKEY hRoot, const WCHAR* pszSubKey, const WCHAR* pszValue, BYTE* pData);
BOOL WriteRegValueDWORD(HKEY hRoot, const WCHAR* pszSubKey, const WCHAR* pszValue, int nData);
BOOL CreateInkballKey();

class CRegistryManager {
public:
    void WriteHiScore(int nScore);
    void WriteDifficulty(int nDiff);
};

extern CRegistryManager g_CRegistryManager;
