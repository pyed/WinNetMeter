#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstddef>
#include <string>

// Notification-area icon size the shell uses at a DPI (SM_CXSMICON): 16 px at
// 100%, 48 px at 300%. An icon of any other size is rescaled and blurs.
int GetTrayIconSizeForDpi(UINT dpi);

// Two-line speed icon (top line over bottom line) on a transparent background,
// using the largest bold font that fits. Caller owns the HICON; nullptr on failure.
HICON CreateMeterIcon(int size, const wchar_t* topText, const wchar_t* bottomText,
                      COLORREF topColor, COLORREF bottomColor);

// A font, and what the lines it was fitted to measure in it.
struct FittedFont {
    HFONT font = nullptr;
    int lineHeight = 0;
    int textWidth = 0;   // of the widest line
    int inkTop = 0;      // the letters only reach these rows of a line: from inkTop
    int inkBottom = 0;   // to just above inkBottom
};

// The largest version of base (its lfHeight is the upper limit), down to
// minHeight px, at which every line fits in width and its letters in inkHeight
// (0: any height); the minHeight one if none does. Caller owns the font, which
// is nullptr on failure.
FittedFont CreateFittingFont(const LOGFONTW& base, int minHeight, const std::wstring* lines, std::size_t count,
                             int width, int inkHeight = 0);
