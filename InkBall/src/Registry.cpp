//
// Registry.cpp - Registry helper functions for InkBall settings
// Reads/writes to HKCU\SOFTWARE\Microsoft\Inkball
//
#include "stdafx.h"
#include "resource.h"
#include "Globals.h"
#include "Registry.h"

static const WCHAR g_szRegKey[] = L"SOFTWARE\\Microsoft\\Inkball";

// ---------------------------------------------------------------------------
// CreateInkballKey - ensure the registry key exists
// ---------------------------------------------------------------------------
BOOL CreateInkballKey()
{
    HKEY hKey;
    LONG result = RegCreateKeyExW(HKEY_CURRENT_USER, g_szRegKey,
                                   0, nullptr, REG_OPTION_NON_VOLATILE,
                                   KEY_WRITE, nullptr, &hKey, nullptr);
    if (result == ERROR_SUCCESS) {
        RegCloseKey(hKey);
        return TRUE;
    }
    return FALSE;
}

// ---------------------------------------------------------------------------
// ReadRegValueDWORD - read a DWORD value from the registry
// ---------------------------------------------------------------------------
BOOL ReadRegValueDWORD(HKEY hRoot, const WCHAR* pszSubKey, const WCHAR* pszValue, BYTE* pData)
{
    HKEY hKey;
    LONG result = RegOpenKeyExW(hRoot, pszSubKey, 0, KEY_READ, &hKey);
    if (result != ERROR_SUCCESS)
        return FALSE;

    DWORD dwType = REG_DWORD;
    DWORD cbData = sizeof(DWORD);
    result = RegQueryValueExW(hKey, pszValue, nullptr, &dwType, pData, &cbData);
    RegCloseKey(hKey);

    return (result == ERROR_SUCCESS && dwType == REG_DWORD);
}

// ---------------------------------------------------------------------------
// WriteRegValueDWORD - write a DWORD value to the registry
// ---------------------------------------------------------------------------
BOOL WriteRegValueDWORD(HKEY hRoot, const WCHAR* pszSubKey, const WCHAR* pszValue, int nData)
{
    HKEY hKey;
    LONG result = RegOpenKeyExW(hRoot, pszSubKey, 0, KEY_WRITE, &hKey);
    if (result != ERROR_SUCCESS)
        return FALSE;

    DWORD dwData = (DWORD)nData;
    result = RegSetValueExW(hKey, pszValue, 0, REG_DWORD, (const BYTE*)&dwData, sizeof(DWORD));
    RegCloseKey(hKey);

    return (result == ERROR_SUCCESS);
}

// ---------------------------------------------------------------------------
// CRegistryManager methods
// ---------------------------------------------------------------------------

void CRegistryManager::WriteHiScore(int nScore)
{
    CreateInkballKey();
    WriteRegValueDWORD(HKEY_CURRENT_USER, g_szRegKey, L"HiScore", nScore);
}

void CRegistryManager::WriteDifficulty(int nDiff)
{
    CreateInkballKey();
    WriteRegValueDWORD(HKEY_CURRENT_USER, g_szRegKey, L"Difficulty", nDiff);
}
