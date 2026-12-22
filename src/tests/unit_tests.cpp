#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2ipdef.h>
#include <windows.h>
#include <iphlpapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <limits.h>
#include <string.h>
#include <math.h>
#include <initializer_list>
#include <string>
#include "../network.h"
#include "../overlay.h"
#include "../render.h"
#include "../settings.h"

static void AssertSpeed(ULONGLONG bytesPerSecond, MinimumSpeedUnit minimumUnit,
                        int decimalPlaces, const wchar_t* expected) {
    wchar_t buf[64];
    FormatSpeed(bytesPerSecond, minimumUnit, decimalPlaces, buf, _countof(buf));
    assert(wcscmp(buf, expected) == 0);
}

void TestSpeedFormatting() {
    AssertSpeed(0, MinimumSpeedUnit::Auto, 2, L"0 B/s");
    AssertSpeed(1, MinimumSpeedUnit::Auto, 2, L"1 B/s");
    AssertSpeed(512, MinimumSpeedUnit::Auto, 2, L"512 B/s");
    AssertSpeed(1024, MinimumSpeedUnit::Auto, 2, L"1.00 KB/s");
    AssertSpeed(1536, MinimumSpeedUnit::Auto, 2, L"1.50 KB/s");
    AssertSpeed(1048576, MinimumSpeedUnit::Auto, 2, L"1.00 MB/s");
    AssertSpeed(1073741824ULL, MinimumSpeedUnit::Auto, 2, L"1.00 GB/s");
    printf("PASS: TestSpeedFormattingAuto\n");

    AssertSpeed(0, MinimumSpeedUnit::Kilobytes, 2, L"0.00 KB/s");
    AssertSpeed(512, MinimumSpeedUnit::Kilobytes, 2, L"0.50 KB/s");
    AssertSpeed(10 * 1024, MinimumSpeedUnit::Kilobytes, 2, L"10.00 KB/s");
    printf("PASS: TestSpeedFormattingKilobyteFloor\n");

    AssertSpeed(0, MinimumSpeedUnit::Megabytes, 2, L"0.00 MB/s");
    AssertSpeed(512 * 1024, MinimumSpeedUnit::Megabytes, 2, L"0.50 MB/s");
    AssertSpeed(5 * 1024 * 1024, MinimumSpeedUnit::Megabytes, 2, L"5.00 MB/s");
    printf("PASS: TestSpeedFormattingMegabyteFloor\n");

    AssertSpeed(0, MinimumSpeedUnit::Gigabytes, 2, L"0.00 GB/s");
    AssertSpeed(100 * 1024 * 1024, MinimumSpeedUnit::Gigabytes, 2, L"0.10 GB/s");
    printf("PASS: TestSpeedFormattingGigabyteFloor\n");

    AssertSpeed(2 * 1024 * 1024, MinimumSpeedUnit::Kilobytes, 2, L"2.00 MB/s");
    AssertSpeed(2ULL * 1024 * 1024 * 1024, MinimumSpeedUnit::Megabytes, 2, L"2.00 GB/s");
    printf("PASS: TestSpeedFormattingUpwardScaling\n");

    constexpr ULONGLONG approximatelyOnePointFourSevenSixMb = 1547698;
    AssertSpeed(approximatelyOnePointFourSevenSixMb, MinimumSpeedUnit::Auto, 0, L"1 MB/s");
    AssertSpeed(1677722, MinimumSpeedUnit::Auto, 0, L"2 MB/s");
    AssertSpeed(512 * 1024, MinimumSpeedUnit::Megabytes, 0, L"1 MB/s");
    printf("PASS: TestSpeedFormattingZeroDecimals\n");
    AssertSpeed(approximatelyOnePointFourSevenSixMb, MinimumSpeedUnit::Auto, 1, L"1.5 MB/s");
    AssertSpeed(1280 * 1024, MinimumSpeedUnit::Auto, 1, L"1.3 MB/s");
    printf("PASS: TestSpeedFormattingOneDecimal\n");
    AssertSpeed(approximatelyOnePointFourSevenSixMb, MinimumSpeedUnit::Auto, 2, L"1.48 MB/s");
    AssertSpeed(1152 * 1024, MinimumSpeedUnit::Auto, 2, L"1.13 MB/s");
    printf("PASS: TestSpeedFormattingTwoDecimals\n");

    AssertSpeed(1023, MinimumSpeedUnit::Auto, 2, L"1023 B/s");
    AssertSpeed(1024, MinimumSpeedUnit::Auto, 2, L"1.00 KB/s");
    AssertSpeed(1048575, MinimumSpeedUnit::Auto, 2, L"1024.00 KB/s");
    AssertSpeed(1048576, MinimumSpeedUnit::Auto, 2, L"1.00 MB/s");
    AssertSpeed(1048577, MinimumSpeedUnit::Auto, 2, L"1.00 MB/s");
    AssertSpeed(1073741823, MinimumSpeedUnit::Auto, 2, L"1024.00 MB/s");
    AssertSpeed(1073741824, MinimumSpeedUnit::Auto, 2, L"1.00 GB/s");
    AssertSpeed(1073741825, MinimumSpeedUnit::Auto, 2, L"1.00 GB/s");
    printf("PASS: TestSpeedFormattingBoundaries\n");

    AssertSpeed(ULLONG_MAX, MinimumSpeedUnit::Auto, 2, L"17179869184.00 GB/s");
    printf("PASS: TestSpeedFormattingLargestValue\n");
}

void TestUnchangedIndependentFormatting() {
    wchar_t buf[64];

    // Bytes formatting
    FormatBytes(0, buf, 64);
    assert(wcscmp(buf, L"0 B") == 0);

    FormatBytes(1024, buf, 64);
    assert(wcscmp(buf, L"1.00 KB") == 0);

    FormatBytes(8545894, buf, 64);
    assert(wcscmp(buf, L"8.15 MB") == 0);

    FormatBytes(302858, buf, 64);
    assert(wcscmp(buf, L"295.76 KB") == 0);

    // Compact speed formatting
    FormatCompact(0, buf, 64);
    assert(wcscmp(buf, L"0B") == 0);

    FormatCompact(500, buf, 64);
    assert(wcscmp(buf, L"500B") == 0);

    FormatCompact(1024, buf, 64);
    assert(wcscmp(buf, L"1K") == 0);

    FormatCompact(1048576, buf, 64);
    assert(wcscmp(buf, L"1M") == 0);

    FormatCompact(1073741824ULL, buf, 64);
    assert(wcscmp(buf, L"1G") == 0);

    printf("PASS: TestUnchangedIndependentFormatting\n");
}

void TestPrefixesAndLifetimeTotals() {
    wchar_t text[128] = {};
    FormatPrefixedSpeed(L"\u2193", L"1.50 MB/s", text, _countof(text));
    assert(wcscmp(text, L"\u2193  1.50 MB/s") == 0);
    FormatPrefixedSpeed(L"Down:", L"1.50 MB/s", text, _countof(text));
    assert(wcscmp(text, L"Down:  1.50 MB/s") == 0);
    FormatPrefixedSpeed(L"", L"1.50 MB/s", text, _countof(text));
    assert(wcscmp(text, L"1.50 MB/s") == 0);

    const wchar_t* path = L".\\test_prefix_totals.ini";
    DeleteFileW(path);
    AppSettings saved;
    wcscpy_s(saved.downPrefix, _countof(saved.downPrefix), L"");
    wcscpy_s(saved.upPrefix, _countof(saved.upPrefix), L"\u2191 Up:");
    saved.lifetimeDownloaded = 18446744073709551600ULL;
    saved.lifetimeUploaded = 1234567890123456789ULL;
    wcscpy_s(saved.lifetimeSince, _countof(saved.lifetimeSince), L"2024-02-29");
    SaveSettingsCustom(&saved, path);

    AppSettings loaded;
    LoadSettingsCustom(&loaded, path);
    assert(wcscmp(loaded.downPrefix, L"") == 0);
    assert(wcscmp(loaded.upPrefix, L"\u2191 Up:") == 0);
    assert(loaded.lifetimeDownloaded == saved.lifetimeDownloaded);
    assert(loaded.lifetimeUploaded == saved.lifetimeUploaded);
    assert(wcscmp(loaded.lifetimeSince, L"2024-02-29") == 0);
    assert(FormatLifetimeSinceDate(loaded.lifetimeSince, text, _countof(text), L"en-GB"));
    assert(wcscmp(text, L"29/02/2024") == 0);
    assert(!FormatLifetimeSinceDate(L"2023-02-29", text, _countof(text)));

    AddLifetimeTraffic(&loaded, 100, ULLONG_MAX);
    assert(loaded.lifetimeDownloaded == ULLONG_MAX);
    assert(loaded.lifetimeUploaded == ULLONG_MAX);
    ResetLifetimeTotals(&loaded);
    assert(loaded.lifetimeDownloaded == 0 && loaded.lifetimeUploaded == 0);
    assert(FormatLifetimeSinceDate(loaded.lifetimeSince, text, _countof(text)));

    WritePrivateProfileStringW(L"Overlay", L"DownloadPrefix", L"xZZZZ", path);
    WritePrivateProfileStringW(L"Totals", L"Uploaded", L"-1", path);
    WritePrivateProfileStringW(L"Totals", L"Since", L"not-a-date", path);
    LoadSettingsCustom(&loaded, path);
    assert(wcscmp(loaded.downPrefix, L"\u2193") == 0);
    assert(loaded.lifetimeUploaded == 0);
    assert(wcscmp(loaded.lifetimeSince, L"not-a-date") != 0);
    assert(FormatLifetimeSinceDate(loaded.lifetimeSince, text, _countof(text)));
    DeleteFileW(path);
    printf("PASS: TestPrefixesAndLifetimeTotals\n");
}

// Test 2: NetSampler with mock updates (64-bit counters, monotonic timing, counter reset, wrap)
void TestNetSamplerMock() {
    NetSampler s;
    NET_LUID mockLuid;
    mockLuid.Value = 0x123456789ABCDEF0ULL;
    s.Reset(mockLuid);
    assert(!s.valid);
    assert(s.totalIn == 0);
    assert(s.totalOut == 0);
    assert(s.trackedLuid.Value == mockLuid.Value);

    // Mock first sample: 10,000,000,000 bytes (test 64-bit range)
    ULONGLONG down = 0, up = 0;
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);

    LARGE_INTEGER t0;
    t0.QuadPart = 1000000;
    s.UpdateMock(10000000000ULL, 5000000000ULL, t0, freq, IfOperStatusUp, &down, &up);
    assert(s.valid);
    assert(down == 0);
    assert(up == 0);
    assert(s.totalIn == 0); // Total starts at 0, accumulating deltas
    assert(s.totalOut == 0);

    // Second sample: 1 second later, +1048576 bytes down (1 MB/s), +524288 bytes up (512 KB/s)
    LARGE_INTEGER t1;
    t1.QuadPart = t0.QuadPart + freq.QuadPart; // exactly 1.0 second
    s.UpdateMock(10000000000ULL + 1048576ULL, 5000000000ULL + 524288ULL, t1, freq, IfOperStatusUp, &down, &up);
    assert(down == 1048576ULL);
    assert(up == 524288ULL);
    assert(s.totalIn == 1048576ULL);
    assert(s.totalOut == 524288ULL);

    // Third sample: 0.5 seconds later (+0.5s), +2097152 bytes down (4 MB/s)
    LARGE_INTEGER t2;
    t2.QuadPart = t1.QuadPart + (freq.QuadPart / 2); // 0.5 seconds
    s.UpdateMock(10000000000ULL + 1048576ULL + 2097152ULL, 5000000000ULL + 524288ULL, t2, freq, IfOperStatusUp, &down, &up);
    assert(down == 4194304ULL); // 2MB / 0.5s = 4 MB/s
    assert(up == 0);
    assert(s.totalIn == 1048576ULL + 2097152ULL);

    // Test counter reset / wrap (cur < prev) -> delta treated as 0, no negative spike, no crash
    LARGE_INTEGER t3;
    t3.QuadPart = t2.QuadPart + freq.QuadPart;
    s.UpdateMock(500ULL, 100ULL, t3, freq, IfOperStatusUp, &down, &up);
    assert(down == 0);
    assert(up == 0);

    // Test adapter down -> speed 0, totals unchanged
    LARGE_INTEGER t4;
    t4.QuadPart = t3.QuadPart + freq.QuadPart;
    s.UpdateMock(600ULL, 200ULL, t4, freq, IfOperStatusDown, &down, &up);
    assert(down == 0);
    assert(up == 0);

    printf("PASS: TestNetSamplerMock\n");
}

// Test 3: Settings INI roundtrip
void TestSettings() {
    AppSettings s1;
    s1.down = RGB(10, 200, 100);
    s1.up = RGB(220, 150, 30);
    wcscpy_s(s1.fontFamily, L"Arial");
    s1.fontSize = 11.5;
    s1.fontStyle = 15; // Bold(1) | Italic(2) | Underline(4) | Strikeout(8)
    s1.showWidget = 0;
    s1.showTrayIcon = 0;
    s1.minimumSpeedUnit = MinimumSpeedUnit::Megabytes;
    s1.decimalPlaces = 0;

    // Save to test file
    SaveSettingsCustom(&s1, L".\\test_settings.ini");

    AppSettings s2;
    LoadSettingsCustom(&s2, L".\\test_settings.ini");

    assert(s2.down == s1.down);
    assert(s2.up == s1.up);
    assert(wcscmp(s2.fontFamily, s1.fontFamily) == 0);
    assert(fabs(s2.fontSize - s1.fontSize) < 0.01);
    assert(s2.fontStyle == s1.fontStyle);
    assert(s2.showWidget == s1.showWidget);
    assert(s2.showTrayIcon == s1.showTrayIcon);
    assert(s2.minimumSpeedUnit == s1.minimumSpeedUnit);
    assert(s2.decimalPlaces == s1.decimalPlaces);

    DeleteFileW(L".\\test_settings.ini");

    // Verify default settings path resolves to WinNetMeter\settings.ini
    wchar_t defaultPath[MAX_PATH] = {};
    GetSettingsPath(defaultPath, _countof(defaultPath));
    assert(wcsstr(defaultPath, L"\\WinNetMeter\\settings.ini") != nullptr);

    AppSettings reachable;
    assert(HasUiEntryPoint(reachable));
    reachable.showTrayIcon = 0;
    assert(HasUiEntryPoint(reachable));
    reachable.showWidget = 0;
    assert(!HasUiEntryPoint(reachable));

    printf("PASS: TestSettings\n");
}

void TestSpeedFormattingSettings() {
    const wchar_t* path = L".\\test_speed_formatting.ini";
    DeleteFileW(path);

    AppSettings defaults;
    assert(defaults.minimumSpeedUnit == MinimumSpeedUnit::Auto);
    assert(defaults.decimalPlaces == 2);
    printf("PASS: TestSpeedFormattingSettingsDefaults\n");
    // Fresh installs follow the taskbar theme; on a dark taskbar that is still white.
    assert(defaults.down == METER_COLOR_AUTO);
    assert(defaults.up == METER_COLOR_AUTO);
    assert(ResolveMeterColor(defaults.down, false) == RGB(255, 255, 255));
    printf("PASS: TestFreshColorDefaults\n");

    const MinimumSpeedUnit units[] = {
        MinimumSpeedUnit::Megabytes,
        MinimumSpeedUnit::Kilobytes,
        MinimumSpeedUnit::Auto,
    };
    const int decimals[] = { 0, 1, 2 };
    for (size_t i = 0; i < _countof(units); ++i) {
        AppSettings saved;
        saved.minimumSpeedUnit = units[i];
        saved.decimalPlaces = decimals[i];
        SaveSettingsCustom(&saved, path);
        AppSettings loaded;
        LoadSettingsCustom(&loaded, path);
        assert(loaded.minimumSpeedUnit == units[i]);
        assert(loaded.decimalPlaces == decimals[i]);
    }
    printf("PASS: TestSpeedFormattingSettingsRoundTrip\n");

    WritePrivateProfileStringW(L"Overlay", L"MinimumSpeedUnit", L"unknown", path);
    AppSettings loaded;
    LoadSettingsCustom(&loaded, path);
    assert(loaded.minimumSpeedUnit == MinimumSpeedUnit::Auto);
    printf("PASS: TestUnknownSpeedUnitFallback\n");

    WritePrivateProfileStringW(L"Overlay", L"DecimalPlaces", L"not-a-number", path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.decimalPlaces == 2);
    WritePrivateProfileStringW(L"Overlay", L"DecimalPlaces", nullptr, path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.decimalPlaces == 2);
    printf("PASS: TestMalformedDecimalPlacesFallback\n");

    WritePrivateProfileStringW(L"Overlay", L"DecimalPlaces", L"99", path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.decimalPlaces == 2);
    WritePrivateProfileStringW(L"Overlay", L"DecimalPlaces", L"-99", path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.decimalPlaces == 0);
    printf("PASS: TestDecimalPlacesClamping\n");

    AppSettings canonical;
    canonical.minimumSpeedUnit = MinimumSpeedUnit::Gigabytes;
    canonical.decimalPlaces = 1;
    SaveSettingsCustom(&canonical, path);
    wchar_t text[32] = {};
    GetPrivateProfileStringW(L"Overlay", L"MinimumSpeedUnit", L"", text, _countof(text), path);
    assert(wcscmp(text, L"GB/s") == 0);
    GetPrivateProfileStringW(L"Overlay", L"DecimalPlaces", L"", text, _countof(text), path);
    assert(wcscmp(text, L"1") == 0);
    printf("PASS: TestCanonicalSpeedFormattingSettings\n");

    DeleteFileW(path);
    WritePrivateProfileStringW(L"Overlay", L"DownloadColor", L"6613770", path);
    WritePrivateProfileStringW(L"Overlay", L"UploadColor", L"2005720", path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.minimumSpeedUnit == MinimumSpeedUnit::Auto);
    assert(loaded.decimalPlaces == 2);
    assert(loaded.down == static_cast<COLORREF>(6613770));
    assert(loaded.up == static_cast<COLORREF>(2005720));
    printf("PASS: TestLegacySettingsCompatibility\n");

    DeleteFileW(path);
}

void TestTaskbarOffsetSettings() {
    const wchar_t* path = L".\\test_taskbar_offset.ini";
    DeleteFileW(path);

    AppSettings loaded;
    LoadSettingsCustom(&loaded, path);
    assert(loaded.taskbarOffset == 0);

    AppSettings saved;
    saved.taskbarOffset = 321;
    SaveSettingsCustom(&saved, path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.taskbarOffset == 321);

    saved.taskbarOffset = -456;
    SaveSettingsCustom(&saved, path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.taskbarOffset == -456);

    WritePrivateProfileStringW(L"Overlay", L"TaskbarOffset", L"not-a-number", path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.taskbarOffset == 0);

    WritePrivateProfileStringW(L"Overlay", L"TaskbarOffset", L"999999", path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.taskbarOffset == TASKBAR_METER_OFFSET_MAX);

    WritePrivateProfileStringW(L"Overlay", L"TaskbarOffset", L"-999999", path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.taskbarOffset == TASKBAR_METER_OFFSET_MIN);

    int parsed = 0;
    assert(ParseTaskbarMeterOffset(L" -120 ", &parsed) && parsed == -120);
    assert(!ParseTaskbarMeterOffset(L"12px", &parsed));

    DeleteFileW(path);
    printf("PASS: TestTaskbarOffsetSettings\n");
}

// Test 4: Live adapter enumeration with LUID stability
void TestLiveAdapters() {
    AdapterInfo list[64];
    int count = GetAdapters(list, 64);
    NET_LUID route = {};
    GetDefaultRouteLuid(&route);
    printf("INFO: Found %d physical/VPN adapter(s)\n", count);
    for (int i = 0; i < count; ++i) {
        wprintf(L"  [%d] LUID: 0x%llx, IfIndex: %lu, Type: %lu, Name: %s%s\n",
                i, list[i].luid.Value, list[i].ifIndex, list[i].type, list[i].name, list[i].hidden ? L" (hidden)" : L"");
        assert(list[i].luid.Value != 0);
        assert(wcslen(list[i].name) > 0);
        assert(!list[i].hidden || list[i].luid.Value != route.Value);   // the one in use is always listed
    }
    printf("PASS: TestLiveAdapters\n");
}

void TestHiddenAdapters() {
    // Names and states from Windows 11, where this rule hides exactly what
    // Get-NetAdapter marks as hidden (13 of 16 adapters).
    assert(IsHiddenAdapter(L"Local Area Connection* 3", IfOperStatusDown, 0));      // WAN Miniport (L2TP)
    assert(IsHiddenAdapter(L"Local Area Connection* 6", IfOperStatusUp, 0));        // WAN Miniport (IP)
    assert(IsHiddenAdapter(L"LAN-Verbindung* 1", IfOperStatusDown, 0));             // the same, in German
    assert(IsHiddenAdapter(L"Teredo Tunneling Pseudo-Interface", IfOperStatusNotPresent, 0));
    // A choice even while disconnected or idle.
    assert(!IsHiddenAdapter(L"Ethernet", IfOperStatusUp, 0));
    assert(!IsHiddenAdapter(L"Wi-Fi", IfOperStatusDown, 0));
    assert(!IsHiddenAdapter(L"vEthernet (WSL)", IfOperStatusUp, 0));
    // Whatever has carried traffic is worth metering, hidden by Windows or not.
    assert(!IsHiddenAdapter(L"Local Area Connection* 10", IfOperStatusUp, 4096));   // a mobile hotspot
    assert(!IsHiddenAdapter(L"Dock Ethernet", IfOperStatusNotPresent, 1));
    assert(!IsHiddenAdapter(nullptr, IfOperStatusUp, 0));
    // Hyper-V, as named on CI's machines: the inside of a switch is hidden, the
    // adapter it gives this computer is not.
    assert(IsHiddenAdapter(L"vSwitch (Default Switch)", IfOperStatusUp, 0));
    assert(IsHiddenAdapter(L"vSwitch (nat)", IfOperStatusUp, 0));
    assert(!IsHiddenAdapter(L"vSwitch (nat)", IfOperStatusUp, 123456));
    assert(!IsHiddenAdapter(L"vEthernet (Default Switch)", IfOperStatusUp, 0));
    assert(!IsHiddenAdapter(L"vSwitch lab", IfOperStatusUp, 0));   // someone's own name
    printf("PASS: TestHiddenAdapters\n");
}

// Helper to simulate one icon lifecycle
static void SimulateIconCycle() {
    const int w = 16, h = 16;
    HDC hdcScreen = GetDC(nullptr);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* pBits = nullptr;
    HBITMAP hbmpColor = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, &pBits, nullptr, 0);
    HBITMAP hbmpOld = static_cast<HBITMAP>(SelectObject(hdcMem, hbmpColor));

    RECT rc = { 0, 0, w, h };
    HBRUSH hbg = CreateSolidBrush(RGB(30, 30, 30));
    FillRect(hdcMem, &rc, hbg);
    DeleteObject(hbg);

    BYTE maskBits[16 * 2] = { 0 };
    HBITMAP hbmpMask = CreateBitmap(w, h, 1, 1, maskBits);

    ICONINFO ii = {};
    ii.fIcon = TRUE;
    ii.hbmMask = hbmpMask;
    ii.hbmColor = hbmpColor;

    HICON hIcon = CreateIconIndirect(&ii);

    SelectObject(hdcMem, hbmpOld);
    DeleteObject(hbmpColor);
    DeleteObject(hbmpMask);
    DeleteDC(hdcMem);
    ReleaseDC(nullptr, hdcScreen);

    DestroyIcon(hIcon);
}

// Test 5: GDI Object Allocation & Cleanup Verification (Zero Leaks)
void TestGdiResourceLeakCheck() {
    HANDLE hProc = GetCurrentProcess();

    // Warmup process-level GDI/User table and rasterizer caches
    for (int i = 0; i < 5; ++i) {
        SimulateIconCycle();
        HFONT hf = CreateFontW(16, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        DeleteObject(hf);
    }

    DWORD gdiStart = GetGuiResources(hProc, GR_GDIOBJECTS);
    DWORD userStart = GetGuiResources(hProc, GR_USEROBJECTS);

    // Simulate 200 tray icon updates
    for (int i = 0; i < 200; ++i) {
        SimulateIconCycle();
    }

    // Simulate 200 font creations and deletions
    for (int i = 0; i < 200; ++i) {
        HFONT hf = CreateFontW(16, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        DeleteObject(hf);
    }

    DWORD gdiEnd = GetGuiResources(hProc, GR_GDIOBJECTS);
    DWORD userEnd = GetGuiResources(hProc, GR_USEROBJECTS);

    printf("INFO: GDI Objects Start=%lu, End=%lu | User Objects Start=%lu, End=%lu\n",
           gdiStart, gdiEnd, userStart, userEnd);
    fflush(stdout);
    assert(gdiEnd == gdiStart);
    assert(userEnd == userStart);
    printf("PASS: TestGdiResourceLeakCheck (Zero Leaks)\n");
}

// Test 6: Deterministic Adapter Rebind and No-Silent-Fallback Verification
void TestAdapterRebindAndNoFallback() {
    NetSampler s;
    NET_LUID luid1, luid2;
    luid1.Value = 0x1111111122222222ULL;
    luid2.Value = 0x3333333344444444ULL;

    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    LARGE_INTEGER t0;
    t0.QuadPart = 1000000;

    // 1. Initial tracking on luid1
    s.Reset(luid1);
    ULONGLONG down = 0, up = 0;
    s.UpdateMock(5000000000ULL, 2000000000ULL, t0, freq, IfOperStatusUp, &down, &up);
    assert(down == 0 && up == 0 && s.totalIn == 0);

    // 2. Transfer 10MB down
    LARGE_INTEGER t1;
    t1.QuadPart = t0.QuadPart + freq.QuadPart;
    s.UpdateMock(5000000000ULL + 10485760ULL, 2000000000ULL, t1, freq, IfOperStatusUp, &down, &up);
    assert(down == 10485760ULL);
    assert(s.totalIn == 10485760ULL);

    // 3. Adapter reconnects with NEW LUID (e.g. WireGuard tunnel recreated with initial counter 2000 bytes)
    s.Rebind(luid2);
    assert(!s.valid);
    assert(s.totalIn == 10485760ULL); // Totals preserved across reconnect!

    // 4. First sample on new LUID must establish a zero-speed baseline, NEVER subtract old 5GB counter from new 2KB counter!
    LARGE_INTEGER t2;
    t2.QuadPart = t1.QuadPart + freq.QuadPart;
    s.UpdateMock(2000ULL, 1000ULL, t2, freq, IfOperStatusUp, &down, &up);
    assert(down == 0 && up == 0);
    assert(s.totalIn == 10485760ULL); // Totals not corrupted

    // 5. Subsequent sample on new LUID accurately measures new delta (+1MB)
    LARGE_INTEGER t3;
    t3.QuadPart = t2.QuadPart + freq.QuadPart;
    s.UpdateMock(2000ULL + 1048576ULL, 1000ULL + 524288ULL, t3, freq, IfOperStatusUp, &down, &up);
    assert(down == 1048576ULL);
    assert(up == 524288ULL);
    assert(s.totalIn == 10485760ULL + 1048576ULL);
    assert(s.totalOut == 524288ULL);

    // 6. Test unambiguous vs ambiguous match logic:
    // Simulation: adapter list has 2 adapters: "Ethernet" and "Wi-Fi"
    AdapterInfo mockList[2];
    mockList[0].luid.Value = 0xAAA;
    wcscpy_s(mockList[0].name, L"Ethernet");
    mockList[0].status = IfOperStatusUp;

    mockList[1].luid.Value = 0xBBB;
    wcscpy_s(mockList[1].name, L"Wi-Fi");
    mockList[1].status = IfOperStatusUp;

    // Suppose previous selection was "VPN" with LUID 0xCCC. It disappeared, so the
    // real selection logic must NOT fall back to "Ethernet" (index 0).
    NET_LUID none = {};
    NET_LUID selectedLuid;
    selectedLuid.Value = 0xCCC;
    assert(ChooseAdapter(mockList, 2, false, none, selectedLuid, L"VPN") == -1);

    printf("PASS: TestAdapterRebindAndNoFallback\n");
}

static void AssertBits(ULONGLONG bytesPerSecond, MinimumSpeedUnit minimumUnit,
                       int decimalPlaces, const wchar_t* expected) {
    wchar_t buf[64];
    FormatSpeed(bytesPerSecond, minimumUnit, decimalPlaces, buf, _countof(buf), true);
    if (wcscmp(buf, expected) != 0) printf("FAIL: bits %llu -> '%ls', expected '%ls'\n", bytesPerSecond, buf, expected);
    assert(wcscmp(buf, expected) == 0);
}

void TestBitRateFormatting() {
    // Decimal multiples: 125 B/s = 1000 bit/s = 1 Kbps.
    AssertBits(0, MinimumSpeedUnit::Auto, 2, L"0 bps");
    AssertBits(100, MinimumSpeedUnit::Auto, 2, L"800 bps");
    AssertBits(124, MinimumSpeedUnit::Auto, 2, L"992 bps");
    AssertBits(125, MinimumSpeedUnit::Auto, 2, L"1.00 Kbps");
    AssertBits(1250000, MinimumSpeedUnit::Auto, 2, L"10.00 Mbps");
    AssertBits(12500000, MinimumSpeedUnit::Auto, 1, L"100.0 Mbps");
    AssertBits(125000000, MinimumSpeedUnit::Auto, 0, L"1 Gbps");
    AssertBits(0, MinimumSpeedUnit::Kilobytes, 2, L"0.00 Kbps");
    AssertBits(125, MinimumSpeedUnit::Megabytes, 2, L"0.00 Mbps");
    AssertBits(62500, MinimumSpeedUnit::Megabytes, 1, L"0.5 Mbps");
    AssertBits(250000000, MinimumSpeedUnit::Kilobytes, 2, L"2.00 Gbps");
    wchar_t buf[64];
    FormatSpeed(ULLONG_MAX, MinimumSpeedUnit::Auto, 2, buf, _countof(buf), true);
    assert(wcsstr(buf, L" Gbps") != nullptr);
    // The byte path is untouched by the flag's default.
    FormatSpeed(1048576, MinimumSpeedUnit::Auto, 2, buf, _countof(buf));
    assert(wcscmp(buf, L"1.00 MB/s") == 0);
    printf("PASS: TestBitRateFormatting\n");

    FormatCompact(100, buf, _countof(buf), true);
    assert(wcscmp(buf, L"800b") == 0);
    FormatCompact(125, buf, _countof(buf), true);
    assert(wcscmp(buf, L"1K") == 0);
    FormatCompact(12500000, buf, _countof(buf), true);
    assert(wcscmp(buf, L"100M") == 0);
    FormatCompact(125000000, buf, _countof(buf), true);
    assert(wcscmp(buf, L"1G") == 0);
    FormatCompact(ULLONG_MAX, buf, _countof(buf), true);   // saturates, no wraparound
    assert(wcscmp(buf, L"18446744073G") == 0);
    printf("PASS: TestCompactBitRateFormatting\n");
}

void TestSpeedUnitsSetting() {
    const wchar_t* path = L".\\test_speed_units.ini";
    DeleteFileW(path);
    AppSettings s;
    assert(s.speedBits == 0);
    s.speedBits = 1;
    assert(SaveSettingsCustom(&s, path));
    AppSettings loaded;
    LoadSettingsCustom(&loaded, path);
    assert(loaded.speedBits == 1);
    for (const wchar_t* value : { static_cast<const wchar_t*>(nullptr), L"bytes", L"nonsense" }) {
        WritePrivateProfileStringW(L"Overlay", L"SpeedUnits", value, path);
        LoadSettingsCustom(&loaded, path);
        assert(loaded.speedBits == 0);
    }
    DeleteFileW(path);
    printf("PASS: TestSpeedUnitsSetting\n");
}

void TestLocalizedSinceDate() {
    wchar_t text[80] = {};
    assert(FormatLifetimeSinceDate(L"2024-02-29", text, _countof(text), L"en-GB"));
    assert(wcscmp(text, L"29/02/2024") == 0);
    assert(FormatLifetimeSinceDate(L"2024-02-29", text, _countof(text), L"en-US"));
    assert(wcscmp(text, L"2/29/2024") == 0);
    assert(FormatLifetimeSinceDate(L"2024-02-29", text, _countof(text), L"de-DE"));
    assert(wcscmp(text, L"29.02.2024") == 0);
    assert(FormatLifetimeSinceDate(L"2024-02-29", text, _countof(text)));   // user's locale
    assert(text[0] != L'\0');
    assert(!FormatLifetimeSinceDate(L"2023-02-29", text, _countof(text), L"en-US"));
    assert(!FormatLifetimeSinceDate(L"2024-02-29", text, 3, L"en-US"));    // too small: fails cleanly
    printf("PASS: TestLocalizedSinceDate\n");
}

void TestIconAlpha() {
    // Synthetic white-on-black render: full, half and no coverage.
    BYTE pixels[3 * 4] = { 255, 255, 255, 0,   128, 128, 128, 0,   0, 0, 0, 0 };
    ApplyIconAlpha(pixels, 3, 1, 12, 1, RGB(10, 20, 30), RGB(0, 0, 0));
    // Straight alpha: colour stays at full strength, alpha carries coverage (BGRA order).
    assert(pixels[0] == 30 && pixels[1] == 20 && pixels[2] == 10 && pixels[3] == 255);
    assert(pixels[4] == 30 && pixels[5] == 20 && pixels[6] == 10 && pixels[7] == 128);
    assert(pixels[8] == 0 && pixels[9] == 0 && pixels[10] == 0 && pixels[11] == 0);
    printf("PASS: TestIconAlpha\n");
}

void TestMeterIcon() {
    assert(GetTrayIconSizeForDpi(96) == GetSystemMetricsForDpi(SM_CXSMICON, 96));
    assert(GetTrayIconSizeForDpi(288) == GetSystemMetricsForDpi(SM_CXSMICON, 288));
    assert(GetTrayIconSizeForDpi(288) > GetTrayIconSizeForDpi(96));

    // The first icon allocates a few objects for the process's GDI and font
    // caches (5 here, constant afterwards); measure from after that.
    DestroyIcon(CreateMeterIcon(16, L"0B", L"0B", 0, 0));
    DWORD gdiBefore = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    for (int size : { 16, 20, 24, 32, 48, 64 }) {
        for (int round = 0; round < 25; ++round) {
            HICON icon = CreateMeterIcon(size, L"999K", L"12M", RGB(255, 255, 255), RGB(0, 200, 255));
            assert(icon != nullptr);
            ICONINFO info = {};
            assert(GetIconInfo(icon, &info));
            BITMAP bm = {};
            assert(GetObjectW(info.hbmColor, sizeof(bm), &bm) == sizeof(bm));
            assert(bm.bmWidth == size && bm.bmHeight == size && bm.bmBitsPixel == 32);

            // Transparent background with drawn text: some pixels opaque, corners clear.
            std::string pixels(static_cast<size_t>(size) * size * 4, '\0');
            BITMAPINFO bi = {};
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = size;
            bi.bmiHeader.biHeight = -size;
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            HDC dc = GetDC(nullptr);
            assert(GetDIBits(dc, info.hbmColor, 0, size, pixels.data(), &bi, DIB_RGB_COLORS) == size);
            ReleaseDC(nullptr, dc);
            int opaque = 0;
            for (int i = 0; i < size * size; ++i) if (static_cast<BYTE>(pixels[i * 4 + 3]) > 0) ++opaque;
            assert(opaque > 0 && opaque < size * size);
            assert(static_cast<BYTE>(pixels[3]) == 0);

            DeleteObject(info.hbmColor);
            DeleteObject(info.hbmMask);
            DestroyIcon(icon);
        }
    }
    assert(CreateMeterIcon(4, L"1K", L"1K", 0, 0) == nullptr);
    DWORD gdiAfter = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    printf("INFO: icon GDI objects %lu -> %lu over 150 icons\n", gdiBefore, gdiAfter);
    assert(gdiAfter == gdiBefore);
    printf("PASS: TestMeterIcon\n");
}

void TestMeterColors() {
    assert(ResolveMeterColor(METER_COLOR_AUTO, false) == RGB(255, 255, 255));
    assert(ResolveMeterColor(METER_COLOR_AUTO, true) == RGB(28, 28, 28));
    assert(ResolveMeterColor(RGB(10, 200, 100), true) == RGB(10, 200, 100));
    assert(ResolveMeterColor(0x01123456, false) == 0x00123456);   // stray high byte ignored
    printf("INFO: taskbar theme is %s\n", IsSystemThemeLight() ? "light" : "dark");
    printf("PASS: TestMeterColorResolution\n");

    const wchar_t* path = L".\\test_meter_colors.ini";
    AppSettings loaded;

    // 0.1.x files have no SettingsVersion and always wrote their white default:
    // white becomes Automatic, any other colour stays.
    DeleteFileW(path);
    WritePrivateProfileStringW(L"Overlay", L"DownloadColor", L"16777215", path);
    WritePrivateProfileStringW(L"Overlay", L"UploadColor", L"255", path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.down == METER_COLOR_AUTO);
    assert(loaded.up == RGB(255, 0, 0));

    // From 0.2.0 on, white is an explicit choice and is kept.
    WritePrivateProfileStringW(L"General", L"SettingsVersion", L"2", path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.down == RGB(255, 255, 255));

    // "auto", garbage, and out-of-range values.
    WritePrivateProfileStringW(L"Overlay", L"DownloadColor", L"auto", path);
    WritePrivateProfileStringW(L"Overlay", L"UploadColor", L"16777216", path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.down == METER_COLOR_AUTO);
    assert(loaded.up == METER_COLOR_AUTO);
    WritePrivateProfileStringW(L"Overlay", L"UploadColor", L"blue", path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.up == METER_COLOR_AUTO);

    // Round trip writes the version, "auto", and explicit colours.
    AppSettings saved;
    saved.up = RGB(1, 2, 3);
    assert(SaveSettingsCustom(&saved, path));
    assert(GetPrivateProfileIntW(L"General", L"SettingsVersion", 0, path) == SETTINGS_VERSION);
    wchar_t value[32] = {};
    GetPrivateProfileStringW(L"Overlay", L"DownloadColor", L"", value, _countof(value), path);
    assert(wcscmp(value, L"auto") == 0);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.down == METER_COLOR_AUTO);
    assert(loaded.up == RGB(1, 2, 3));
    DeleteFileW(path);
    printf("PASS: TestMeterColorSettings\n");
}

static AdapterInfo MockAdapter(ULONGLONG luid, const wchar_t* name, IF_OPER_STATUS status, DWORD type) {
    AdapterInfo a = {};
    a.luid.Value = luid;
    wcscpy_s(a.name, name);
    a.status = status;
    a.type = type;
    return a;
}

void TestChooseAdapter() {
    NET_LUID none = {};
    // Mirrors the dev machine that exposed the bug: zero-traffic virtual adapters
    // that are Up sort ahead of Wi-Fi. 0.1.x metered the first Up adapter.
    AdapterInfo list[] = {
        MockAdapter(0x10, L"Ethernet (Kernel Debugger)", IfOperStatusDown, ADAPTER_TYPE_ETHERNET),
        MockAdapter(0x20, L"Local Area Connection* 6", IfOperStatusUp, ADAPTER_TYPE_ETHERNET),
        MockAdapter(0x30, L"vEthernet (WSL)", IfOperStatusUp, ADAPTER_TYPE_ETHERNET),
        MockAdapter(0x40, L"Wi-Fi", IfOperStatusUp, ADAPTER_TYPE_WIFI),
        MockAdapter(0x50, L"VPN", IfOperStatusUp, ADAPTER_TYPE_VIRTUAL),
        MockAdapter(0x60, L"VPN", IfOperStatusUp, ADAPTER_TYPE_VIRTUAL),
    };
    const int count = _countof(list);
    NET_LUID wifi; wifi.Value = 0x40;
    NET_LUID unlisted; unlisted.Value = 0x99;

    // Automatic follows the default route, wherever it sorts.
    assert(ChooseAdapter(list, count, true, wifi, none, nullptr) == 3);
    assert(ChooseAdapter(list, count, true, unlisted, none, nullptr) == -1);
    assert(ChooseAdapter(list, count, true, none, none, nullptr) == -1);
    printf("PASS: TestChooseAdapter (automatic)\n");

    // Manual: exact LUID wins; a renamed LUID is recovered by a unique alias;
    // an ambiguous alias or a vanished adapter selects nothing.
    NET_LUID saved; saved.Value = 0x30;
    assert(ChooseAdapter(list, count, false, wifi, saved, L"vEthernet (WSL)") == 2);
    saved.Value = 0x777;
    assert(ChooseAdapter(list, count, false, wifi, saved, L"Wi-Fi") == 3);
    assert(ChooseAdapter(list, count, false, wifi, saved, L"VPN") == -1);
    assert(ChooseAdapter(list, count, false, wifi, saved, L"Gone") == -1);
    assert(ChooseAdapter(list, count, false, wifi, none, L"") == -1);
    assert(ChooseAdapter(nullptr, 0, true, wifi, none, nullptr) == -1);
    printf("PASS: TestChooseAdapter (manual)\n");
}

void TestAdapterSettings() {
    const wchar_t* path = L".\\test_adapter_settings.ini";
    DeleteFileW(path);

    AppSettings defaults;
    assert(defaults.adapterAuto == 1);

    AppSettings manual;
    manual.adapterAuto = 0;
    manual.adapterLuid = 0x0006008002000000ULL;
    wcscpy_s(manual.adapterAlias, L"Ethernet é 下");
    assert(SaveSettingsCustom(&manual, path));
    AppSettings loaded;
    LoadSettingsCustom(&loaded, path);
    assert(loaded.adapterAuto == 0);
    assert(loaded.adapterLuid == manual.adapterLuid);
    assert(wcscmp(loaded.adapterAlias, manual.adapterAlias) == 0);

    AppSettings automatic;
    assert(SaveSettingsCustom(&automatic, path));
    LoadSettingsCustom(&loaded, path);
    assert(loaded.adapterAuto == 1);

    // Files from 0.1.x have no [Network] section; garbage values fall back to Automatic.
    for (const wchar_t* value : { static_cast<const wchar_t*>(nullptr), L"not-hex", L"0", L"12345678901234567" }) {
        assert(SaveSettingsCustom(&automatic, path));
        WritePrivateProfileStringW(L"Network", L"Adapter", value, path);
        LoadSettingsCustom(&loaded, path);
        assert(loaded.adapterAuto == 1);
    }
    DeleteFileW(path);
    printf("PASS: TestAdapterSettings\n");
}

void TestDefaultRouteLookup() {
    NET_LUID route = {};
    if (!GetDefaultRouteLuid(&route)) {
        printf("INFO: no default route on this machine; lookup returned false\n");
    } else {
        assert(route.Value != 0);
        wchar_t alias[NDIS_IF_MAX_STRING_SIZE + 1] = {};
        assert(ConvertInterfaceLuidToAlias(&route, alias, _countof(alias)) == NO_ERROR);
        printf("INFO: default route adapter is \"%ls\"\n", alias);
    }
    printf("PASS: TestDefaultRouteLookup\n");
}

static void AssertInside(const RECT& inner, const RECT& outer) {
    assert(inner.left >= outer.left);
    assert(inner.top >= outer.top);
    assert(inner.right <= outer.right);
    assert(inner.bottom <= outer.bottom);
    assert(inner.right > inner.left);
    assert(inner.bottom > inner.top);
}

void TestMeterAnchors() {
    // 1920x1080 bottom taskbar at 100%: centered apps, tray on the right.
    TaskbarLayout bottom = {};
    bottom.taskbar = { 0, 1040, 1920, 1080 };
    bottom.edge = ABE_BOTTOM;
    bottom.tray = { 1650, 1040, 1920, 1080 };
    bottom.apps = { 700, 1040, 1220, 1080 };
    RECT r = CalculateAnchoredMeterRect(bottom, 96, MeterAnchor::BesideTray, 0);
    AssertInside(r, bottom.taskbar);
    assert(r.right == 1646 && r.right - r.left == 132);        // 4 px gap before the tray
    assert(r.top == 1042 && r.bottom == 1078);                  // shrunk to fit, centred
    r = CalculateAnchoredMeterRect(bottom, 96, MeterAnchor::BesideTray, -10);
    assert(r.right == 1636);                                    // offsets are relative
    r = CalculateAnchoredMeterRect(bottom, 96, MeterAnchor::AfterApps, 0);
    assert(r.left == 1224);
    r = CalculateAnchoredMeterRect(bottom, 96, MeterAnchor::LeftEdge, 100);
    assert(r.left == 104);
    r = CalculateAnchoredMeterRect(bottom, 96, MeterAnchor::LeftEdge, TASKBAR_METER_OFFSET_MIN);
    assert(r.left == 2);                                        // clamped inside the padding
    r = CalculateAnchoredMeterRect(bottom, 96, MeterAnchor::BesideTray, TASKBAR_METER_OFFSET_MAX);
    assert(r.right == 1918);
    RECT legacy = CalculateAnchoredMeterRect(bottom, 96, MeterAnchor::Legacy, 37);
    RECT old = CalculateTaskbarOverlayRect(bottom.taskbar, ABE_BOTTOM, 96, 37);
    assert(EqualRect(&legacy, &old));
    printf("PASS: TestMeterAnchors (horizontal)\n");

    // Unknown parts fall back: no tray -> right edge, no apps -> left edge.
    TaskbarLayout bare = bottom;
    bare.tray = {};
    bare.apps = {};
    r = CalculateAnchoredMeterRect(bare, 96, MeterAnchor::BesideTray, 0);
    assert(r.right == 1916);
    r = CalculateAnchoredMeterRect(bare, 96, MeterAnchor::AfterApps, 0);
    assert(r.left == 4);
    // A part outside the taskbar is ignored, not trusted.
    bare.tray = { 5000, 0, 5100, 40 };
    r = CalculateAnchoredMeterRect(bare, 96, MeterAnchor::BesideTray, 0);
    assert(r.right == 1916);
    printf("PASS: TestMeterAnchors (fallbacks)\n");

    // 3840x2160 at 300%: everything scales by 3.
    TaskbarLayout hidpi = {};
    hidpi.taskbar = { 0, 2016, 3840, 2160 };
    hidpi.edge = ABE_BOTTOM;
    hidpi.tray = { 3069, 2016, 3840, 2160 };
    hidpi.apps = { 1326, 2016, 2382, 2160 };
    r = CalculateAnchoredMeterRect(hidpi, 288, MeterAnchor::BesideTray, 10);
    assert(r.right == 3069 - 12 + 30 && r.right - r.left == 396 && r.bottom - r.top == 120);
    r = CalculateAnchoredMeterRect(hidpi, 288, MeterAnchor::AfterApps, 0);
    assert(r.left == 2382 + 12);
    printf("PASS: TestMeterAnchors (300%%)\n");

    // Vertical (Windows 10) taskbar on the left: anchors run top to bottom.
    TaskbarLayout left = {};
    left.taskbar = { 0, 0, 62, 1080 };
    left.edge = ABE_LEFT;
    left.tray = { 0, 900, 62, 1080 };
    left.apps = { 0, 100, 62, 600 };
    r = CalculateAnchoredMeterRect(left, 96, MeterAnchor::BesideTray, 0);
    AssertInside(r, left.taskbar);
    assert(r.bottom == 896);
    r = CalculateAnchoredMeterRect(left, 96, MeterAnchor::AfterApps, 0);
    assert(r.top == 604);
    r = CalculateAnchoredMeterRect(left, 96, MeterAnchor::LeftEdge, 0);
    assert(r.top == 4);
    printf("PASS: TestMeterAnchors (vertical)\n");

    // Right-to-left display languages mirror the taskbar: tray at the left, app
    // buttons running from the right. The anchors mirror with it.
    TaskbarLayout mirrored = bottom;
    mirrored.tray = { 0, 1040, 270, 1080 };
    mirrored.apps = { 700, 1040, 1220, 1080 };
    assert(IsTrayAtStart(mirrored) && !IsTrayAtStart(bottom) && !IsTrayAtStart(left) && !IsTrayAtStart(bare));
    r = CalculateAnchoredMeterRect(mirrored, 96, MeterAnchor::BesideTray, 0);
    assert(r.left == 274 && r.right - r.left == 132);           // 4 px gap after the tray
    r = CalculateAnchoredMeterRect(mirrored, 96, MeterAnchor::AfterApps, 0);
    assert(r.right == 696);                                      // before the first button
    r = CalculateAnchoredMeterRect(mirrored, 96, MeterAnchor::LeftEdge, 0);
    assert(r.right == 1916);                                     // the start, away from the tray
    r = CalculateAnchoredMeterRect(mirrored, 96, MeterAnchor::BesideTray, 10);
    assert(r.left == 284);                                       // offsets still run left to right
    RECT overlap = {};
    for (MeterAnchor anchor : { MeterAnchor::BesideTray, MeterAnchor::AfterApps, MeterAnchor::LeftEdge }) {
        r = CalculateAnchoredMeterRect(mirrored, 96, anchor, 0);
        assert(!IntersectRect(&overlap, &r, &mirrored.tray));
    }
    printf("PASS: TestMeterAnchors (mirrored)\n");
}

void TestMeterTextWidth() {
    // Text that needs more than the 132 px box widens it, away from what the
    // meter is next to. Text that fits leaves the box alone.
    TaskbarLayout bottom = {};
    bottom.taskbar = { 0, 1032, 1920, 1080 };
    bottom.edge = ABE_BOTTOM;
    bottom.tray = { 1650, 1032, 1920, 1080 };
    bottom.apps = { 700, 1032, 1220, 1080 };
    for (MeterAnchor anchor : { MeterAnchor::Legacy, MeterAnchor::BesideTray, MeterAnchor::AfterApps, MeterAnchor::LeftEdge }) {
        const RECT box = CalculateAnchoredMeterRect(bottom, 96, anchor, 0);
        const RECT fits = CalculateAnchoredMeterRect(bottom, 96, anchor, 0, 0, 132);
        assert(EqualRect(&fits, &box));
        const RECT wide = CalculateAnchoredMeterRect(bottom, 96, anchor, 0, 0, 180);
        assert(wide.right - wide.left == 180 && wide.top == box.top && wide.bottom == box.bottom);
        const bool growsLeft = anchor == MeterAnchor::Legacy || anchor == MeterAnchor::BesideTray;
        assert(growsLeft ? wide.right == box.right : wide.left == box.left);
    }
    // On a mirrored taskbar it grows away from the tray too.
    TaskbarLayout mirrored = bottom;
    mirrored.tray = { 0, 1032, 270, 1080 };
    RECT r = CalculateAnchoredMeterRect(mirrored, 96, MeterAnchor::BesideTray, 0, 0, 180);
    assert(r.left == 274 && r.right == 454);
    // Never past the taskbar, whatever the text.
    r = CalculateAnchoredMeterRect(bottom, 96, MeterAnchor::BesideTray, 0, 0, 5000);
    assert(r.left == 2 && r.right == 1918);
    // A stacked meter is as wide as its taskbar already.
    TaskbarLayout left = {};
    left.taskbar = { 0, 0, 48, 1040 };
    left.edge = ABE_LEFT;
    r = CalculateAnchoredMeterRect(left, 96, MeterAnchor::BesideTray, 0, 64, 90);
    assert(r.left == 2 && r.right == 46 && r.bottom - r.top == 64);
    printf("PASS: TestMeterTextWidth\n");
}

void TestMoveRectInside() {
    const RECT work = { 0, 0, 1920, 1032 };   // a taskbar below
    auto moved = [&](RECT window, RECT expected) {
        const RECT result = MoveRectInside(window, work);
        return EqualRect(&result, &expected) != FALSE;
    };
    assert(moved({ 100, 200, 830, 790 }, { 100, 200, 830, 790 }));         // inside: stays
    assert(moved({ 2500, 200, 3230, 790 }, { 1190, 200, 1920, 790 }));     // left on a monitor to the right
    assert(moved({ -900, -700, -170, -110 }, { 0, 0, 730, 590 }));         // above and to the left
    assert(moved({ 595, 460, 1325, 1050 }, { 595, 442, 1325, 1032 }));     // its buttons under the taskbar
    assert(moved({ 50, 60, 2050, 1260 }, { 0, 0, 2000, 1200 }));           // too large: title bar in reach
    const RECT second = { -1920, 40, 0, 1080 };                            // left monitor, taskbar on top
    const RECT result = MoveRectInside({ -2000, 0, -1270, 590 }, second);
    assert(result.left == -1920 && result.top == 40 && result.right == -1190 && result.bottom == 630);
    printf("PASS: TestMoveRectInside\n");
}

void TestAnchorSettings() {
    const wchar_t* path = L".\\test_anchor_settings.ini";
    AppSettings defaults;
    assert(defaults.meterAnchor == METER_ANCHOR_TRAY);

    for (int anchor : { METER_ANCHOR_LEGACY, METER_ANCHOR_TRAY, METER_ANCHOR_APPS, METER_ANCHOR_LEFT }) {
        DeleteFileW(path);
        AppSettings saved;
        saved.meterAnchor = anchor;
        saved.taskbarOffset = -25;
        assert(SaveSettingsCustom(&saved, path));
        AppSettings loaded;
        LoadSettingsCustom(&loaded, path);
        assert(loaded.meterAnchor == anchor && loaded.taskbarOffset == -25);
    }

    // 0.1.x wrote TaskbarOffset (always) and no Anchor: keep the old fixed point,
    // so e.g. -796 still puts the meter where it was.
    DeleteFileW(path);
    WritePrivateProfileStringW(L"Overlay", L"TaskbarOffset", L"-796", path);
    AppSettings loaded;
    LoadSettingsCustom(&loaded, path);
    assert(loaded.meterAnchor == METER_ANCHOR_LEGACY && loaded.taskbarOffset == -796);

    // Neither key (new install, or a hand-written file): the new default.
    DeleteFileW(path);
    WritePrivateProfileStringW(L"Overlay", L"ShowWidget", L"1", path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.meterAnchor == METER_ANCHOR_TRAY);
    WritePrivateProfileStringW(L"Overlay", L"Anchor", L"sideways", path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.meterAnchor == METER_ANCHOR_TRAY);
    DeleteFileW(path);
    printf("PASS: TestAnchorSettings\n");
}

void TestEmbedSetting() {
    const wchar_t* path = L".\\test_embed_settings.ini";
    // On by default since 0.3.0, including for files without the key (0.1.x).
    AppSettings defaults;
    assert(defaults.embedInTaskbar == 1);
    DeleteFileW(path);
    WritePrivateProfileStringW(L"Overlay", L"TaskbarOffset", L"-796", path);
    AppSettings loaded;
    LoadSettingsCustom(&loaded, path);
    assert(loaded.embedInTaskbar == 1);

    // 0.2.0 wrote Embed=0 into every file while embedding was opt-in, so its
    // files get the new default...
    WritePrivateProfileStringW(L"General", L"SettingsVersion", L"2", path);
    WritePrivateProfileStringW(L"Overlay", L"Embed", L"0", path);
    loaded.embedInTaskbar = 0;
    LoadSettingsCustom(&loaded, path);
    assert(loaded.embedInTaskbar == 1);
    // ...while an explicit 0 anywhere else is respected: hand-written files...
    WritePrivateProfileStringW(L"General", L"SettingsVersion", nullptr, path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.embedInTaskbar == 0);
    // ...and files from 0.3.0 on, where unticking it is a choice.
    WritePrivateProfileStringW(L"General", L"SettingsVersion", L"3", path);
    loaded.embedInTaskbar = 1;
    LoadSettingsCustom(&loaded, path);
    assert(loaded.embedInTaskbar == 0);

    for (int embed : { 1, 0 }) {
        DeleteFileW(path);
        AppSettings saved;
        saved.embedInTaskbar = embed;
        assert(SaveSettingsCustom(&saved, path));
        wchar_t text[8] = {};
        GetPrivateProfileStringW(L"Overlay", L"Embed", L"", text, _countof(text), path);
        assert(wcscmp(text, embed ? L"1" : L"0") == 0);
        AppSettings roundTrip;
        LoadSettingsCustom(&roundTrip, path);
        assert(roundTrip.embedInTaskbar == embed);
    }

    // Any non-zero value is on, as for the other switches.
    WritePrivateProfileStringW(L"Overlay", L"Embed", L"7", path);
    LoadSettingsCustom(&loaded, path);
    assert(loaded.embedInTaskbar == 1);
    DeleteFileW(path);
    printf("PASS: TestEmbedSetting\n");
}

void TestAllTaskbarsSetting() {
    const wchar_t* path = L".\\test_all_taskbars_settings.ini";
    AppSettings defaults;
    assert(defaults.allTaskbars == 0);
    DeleteFileW(path);
    WritePrivateProfileStringW(L"Overlay", L"TaskbarOffset", L"-796", path);   // a 0.1.x file
    AppSettings loaded;
    LoadSettingsCustom(&loaded, path);
    assert(loaded.allTaskbars == 0);

    for (int all : { 1, 0 }) {
        DeleteFileW(path);
        AppSettings saved;
        saved.allTaskbars = all;
        saved.embedInTaskbar = 1 - all;   // independent switches
        assert(SaveSettingsCustom(&saved, path));
        AppSettings roundTrip;
        LoadSettingsCustom(&roundTrip, path);
        assert(roundTrip.allTaskbars == all && roundTrip.embedInTaskbar == 1 - all);
    }
    DeleteFileW(path);
    printf("PASS: TestAllTaskbarsSetting\n");
}

// Secondary taskbars: edge and auto-hide state from geometry alone, and the
// primary's notification area mirrored onto them.
void TestSecondaryTaskbarGeometry() {
    const RECT monitor = { 1920, 0, 3840, 1080 };
    assert(TaskbarEdgeOnMonitor({ 1920, 1032, 3840, 1080 }, monitor) == ABE_BOTTOM);
    assert(TaskbarEdgeOnMonitor({ 1920, 0, 3840, 48 }, monitor) == ABE_TOP);
    assert(TaskbarEdgeOnMonitor({ 1920, 0, 1968, 1080 }, monitor) == ABE_LEFT);
    assert(TaskbarEdgeOnMonitor({ 3792, 0, 3840, 1080 }, monitor) == ABE_RIGHT);
    const RECT negative = { -1920, -200, 0, 880 };
    assert(TaskbarEdgeOnMonitor({ -1920, 832, 0, 880 }, negative) == ABE_BOTTOM);

    // Auto-hide slides a taskbar off its edge, leaving a sliver: same edge, not shown.
    const RECT slidDown = { 1920, 1078, 3840, 1126 };
    assert(TaskbarEdgeOnMonitor(slidDown, monitor) == ABE_BOTTOM);
    assert(!IsTaskbarMostlyOnMonitor(slidDown, ABE_BOTTOM, monitor));
    const RECT slidUp = { 1920, -46, 3840, 2 };
    assert(TaskbarEdgeOnMonitor(slidUp, monitor) == ABE_TOP);
    assert(!IsTaskbarMostlyOnMonitor(slidUp, ABE_TOP, monitor));
    assert(IsTaskbarMostlyOnMonitor({ 1920, 1032, 3840, 1080 }, ABE_BOTTOM, monitor));
    assert(IsTaskbarMostlyOnMonitor({ 1920, 1056, 3840, 1104 }, ABE_BOTTOM, monitor));   // half shown
    assert(!IsTaskbarMostlyOnMonitor({ 0, 1032, 1920, 1080 }, ABE_BOTTOM, monitor));    // other monitor

    // The primary's notification area is 220 px at 96 DPI; a 150% secondary
    // reserves the same logical length at its far end.
    TaskbarLayout primary = {};
    primary.taskbar = { 0, 1032, 1920, 1080 };
    primary.edge = ABE_BOTTOM;
    primary.tray = { 1700, 1032, 1920, 1080 };
    const RECT secondary = { 1920, 1008, 4480, 1080 };
    TaskbarLayout layout = {};
    layout.taskbar = secondary;
    layout.edge = ABE_BOTTOM;
    layout.tray = MirrorTrayArea(primary, 96, secondary, ABE_BOTTOM, 144);
    assert(layout.tray.left == 4480 - 330 && layout.tray.right == 4480);
    assert(layout.tray.top == secondary.top && layout.tray.bottom == secondary.bottom);
    RECT meter = CalculateAnchoredMeterRect(layout, 144, MeterAnchor::BesideTray, 0);
    assert(meter.right == 4150 - 6);

    // Without a known notification area there is nothing to mirror: the anchor
    // falls back to the far end, as on any taskbar without one.
    TaskbarLayout noTray = primary;
    noTray.tray = {};
    const RECT empty = MirrorTrayArea(noTray, 96, secondary, ABE_BOTTOM, 144);
    assert(IsRectEmpty(&empty));

    // Vertical taskbars mirror along their length.
    TaskbarLayout right = {};
    right.taskbar = { 1872, 0, 1920, 1080 };
    right.edge = ABE_RIGHT;
    right.tray = { 1872, 900, 1920, 1080 };
    const RECT verticalSecondary = { 1920, 0, 1968, 1080 };
    const RECT verticalTray = MirrorTrayArea(right, 96, verticalSecondary, ABE_LEFT, 96);
    assert(verticalTray.top == 900 && verticalTray.bottom == 1080 && verticalTray.left == 1920);

    // A mirrored primary: the same length is reserved at the secondary's left
    // end (it used to reserve from the primary's tray to its right end: all of it).
    TaskbarLayout mirroredPrimary = primary;
    mirroredPrimary.tray = { 0, 1032, 220, 1080 };
    layout.tray = MirrorTrayArea(mirroredPrimary, 96, secondary, ABE_BOTTOM, 144);
    assert(layout.tray.left == 1920 && layout.tray.right == 1920 + 330);
    meter = CalculateAnchoredMeterRect(layout, 144, MeterAnchor::BesideTray, 0);
    assert(meter.left == 1920 + 330 + 6);
    // Never the whole taskbar: then there is nothing sensible to reserve.
    TaskbarLayout wide = primary;
    wide.tray = { 0, 1032, 1920, 1080 };
    const RECT whole = MirrorTrayArea(wide, 96, { 1920, 1032, 3840, 1080 }, ABE_BOTTOM, 96);
    assert(IsRectEmpty(&whole));
    printf("PASS: TestSecondaryTaskbarGeometry\n");
}

// Narrow vertical taskbars: value over unit, and a widest line that depends
// only on the prefix and decimal places, never on the current speed.
void TestStackedSpeedText() {
    std::wstring head, unit, widest;
    FormatStackedSpeed(L"↑", L"1.50 MB/s", 2, &head, &unit, &widest);
    assert(head == L"↑ 1.50" && unit == L"MB/s" && widest == L"↑ 8888.88");
    FormatStackedSpeed(L"↓", L"0 B/s", 2, &head, &unit, &widest);
    assert(head == L"↓ 0" && unit == L"B/s" && widest == L"↓ 8888.88");
    FormatStackedSpeed(L"", L"120.5 Mbps", 1, &head, &unit, &widest);
    assert(head == L"120.5" && unit == L"Mbps" && widest == L"8888.8");
    FormatStackedSpeed(L"Down:", L"12 KB/s", 0, &head, &unit, &widest);
    assert(head == L"Down: 12" && unit == L"KB/s" && widest == L"Down: 8888");
    FormatStackedSpeed(nullptr, L"odd", 2, &head, &unit, &widest);   // no unit to split off
    assert(head == L"odd" && unit.empty() && widest == L"8888.88");
    printf("PASS: TestStackedSpeedText\n");
}

void TestStackedMeterGeometry() {
    // Only narrow vertical taskbars stack; a widened one (Windows 10 allows it)
    // keeps the normal meter, and horizontal ones always do.
    assert(IsStackedMeterTaskbar({ 0, 0, 48, 1040 }, ABE_LEFT, 96));
    assert(IsStackedMeterTaskbar({ 3696, 0, 3840, 2016 }, ABE_RIGHT, 288));
    assert(!IsStackedMeterTaskbar({ 0, 0, 200, 1040 }, ABE_LEFT, 96));
    assert(!IsStackedMeterTaskbar({ 0, 1032, 1920, 1080 }, ABE_BOTTOM, 96));
    assert(!IsStackedMeterTaskbar({ 0, 0, 1920, 48 }, ABE_TOP, 96));

    // A stacked box spans the taskbar's width inside the padding and is as tall
    // as asked; the anchors work along the length as before.
    TaskbarLayout layout = {};
    layout.taskbar = { 0, 0, 48, 1040 };
    layout.edge = ABE_LEFT;
    layout.tray = { 0, 900, 48, 1040 };
    RECT r = CalculateAnchoredMeterRect(layout, 96, MeterAnchor::BesideTray, 0, 64);
    assert(r.left == 2 && r.right == 46 && r.bottom - r.top == 64);
    assert(r.bottom == 900 - 4);
    r = CalculateAnchoredMeterRect(layout, 96, MeterAnchor::LeftEdge, 0, 64);
    assert(r.top == 4 && r.left == 2 && r.right == 46);
    r = CalculateAnchoredMeterRect(layout, 96, MeterAnchor::Legacy, 0, 64);
    assert(r.left == 2 && r.right == 46 && r.bottom - r.top == 64);
    // Without a stacked height nothing changes (the two-line box, clipped to the width).
    r = CalculateAnchoredMeterRect(layout, 96, MeterAnchor::BesideTray, 0);
    assert(r.right - r.left == 44 && r.bottom - r.top == 40);
    printf("PASS: TestStackedMeterGeometry\n");
}

void TestFittingFont() {
    LOGFONTW base = {};
    base.lfHeight = -40;
    base.lfWeight = FW_BOLD;
    base.lfQuality = ANTIALIASED_QUALITY;
    wcscpy_s(base.lfFaceName, L"Segoe UI");
    const std::wstring lines[] = { L"↑ 8888.88", L"Gbps" };
    HDC dc = CreateCompatibleDC(nullptr);
    assert(dc);
    auto widest = [&](HFONT font) {
        HGDIOBJ previous = SelectObject(dc, font);
        int result = 0;
        for (const std::wstring& line : lines) {
            SIZE extent = {};
            GetTextExtentPoint32W(dc, line.c_str(), static_cast<int>(line.size()), &extent);
            if (extent.cx > result) result = extent.cx;
        }
        SelectObject(dc, previous);
        return result;
    };

    // Plenty of room: the requested size, unchanged. The width of the widest
    // line comes back with it; the meter's box is sized from that.
    FittedFont fitted = CreateFittingFont(base, 8, lines, 2, 2000);
    assert(fitted.font && fitted.lineHeight > 0);
    LOGFONTW chosen = {};
    GetObjectW(fitted.font, sizeof(chosen), &chosen);
    assert(chosen.lfHeight == -40);
    const int full = widest(fitted.font);
    assert(fitted.textWidth == full);
    DeleteObject(fitted.font);

    // Half the room: shrinks until every line fits, and not much further.
    fitted = CreateFittingFont(base, 8, lines, 2, full / 2);
    assert(fitted.font);
    assert(widest(fitted.font) <= full / 2);
    assert(fitted.textWidth == widest(fitted.font));
    GetObjectW(fitted.font, sizeof(chosen), &chosen);
    assert(chosen.lfHeight <= -16 && chosen.lfHeight > -40);
    DeleteObject(fitted.font);

    // No room at all: the minimum size rather than nothing.
    fitted = CreateFittingFont(base, 8, lines, 2, 5);
    assert(fitted.font);
    GetObjectW(fitted.font, sizeof(chosen), &chosen);
    assert(chosen.lfHeight == -8);
    DeleteObject(fitted.font);
    DeleteDC(dc);
    printf("PASS: TestFittingFont\n");
}

// The rows of a drawn line that have any ink, from the top of the line.
static void DrawnInk(HFONT font, const std::wstring& line, int* top, int* bottom) {
    const int width = 1200, height = 300, margin = 100;
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    assert(dc && bitmap && bits);
    HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
    HGDIOBJ oldFont = SelectObject(dc, font);
    memset(bits, 0, static_cast<size_t>(width) * height * 4);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    RECT rect = { 20, margin, width, height };
    DrawTextW(dc, line.c_str(), -1, &rect, DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
    GdiFlush();
    *top = height;
    *bottom = 0;
    for (int y = 0; y < height; ++y) {
        const BYTE* row = static_cast<const BYTE*>(bits) + static_cast<size_t>(y) * width * 4;
        for (int x = 0; x < width; ++x) {
            if (!row[x * 4 + 1]) continue;
            if (y - margin < *top) *top = y - margin;
            *bottom = y - margin + 1;
        }
    }
    SelectObject(dc, oldFont);
    SelectObject(dc, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(dc);
}

void TestTextInk() {
    // Two lines share the meter's box, so a font is also fitted to the height of
    // its letters, and each line placed by them. Checked against what GDI draws.
    const std::wstring line = L"â†“  Download: 8888.88 KMGB/s bps";
    LOGFONTW base = {};
    base.lfQuality = ANTIALIASED_QUALITY;
    for (const wchar_t* face : { L"Segoe UI", L"Arial", L"Verdana", L"Consolas", L"Times New Roman" }) {
        for (int weight : { FW_REGULAR, FW_BOLD }) {
            for (int row : { 18, 20, 25, 30, 40, 60 }) {   // half a meter's box at 100% to 300%
                for (int size : { 11, 16, 24, 40, 120 }) {
                    wcscpy_s(base.lfFaceName, face);
                    base.lfWeight = weight;
                    base.lfHeight = -size;
                    const FittedFont fitted = CreateFittingFont(base, 8, &line, 1, 5000, row - 2);
                    assert(fitted.font);
                    LOGFONTW chosen = {};
                    GetObjectW(fitted.font, sizeof(chosen), &chosen);
                    // Shrunk only when it has to be, and then not much: letters take
                    // up at most about the font's nominal height.
                    assert(-chosen.lfHeight <= size && -chosen.lfHeight >= min(size, row * 3 / 4));

                    int top = 0, bottom = 0;
                    DrawnInk(fitted.font, line, &top, &bottom);
                    const int y = PlaceLineInRow(row, fitted.lineHeight, fitted.inkTop, fitted.inkBottom);
                    assert(y + top >= 0 && y + bottom <= row);   // nothing is cut off
                    DeleteObject(fitted.font);
                }
            }
        }
    }
    printf("PASS: TestTextInk\n");

    // Centred when that shows every letter, even if the line is taller than the row.
    assert(PlaceLineInRow(60, 40, 8, 38) == 10);
    assert(PlaceLineInRow(60, 64, 14, 60) == -2);
    // Else moved as little as possible: up off the last pixel, or down off the first.
    assert(PlaceLineInRow(60, 80, 21, 77) == -18);
    assert(PlaceLineInRow(60, 80, 10, 60) == -9);
    printf("PASS: TestTextInk (placement)\n");
}

// Test 7: Taskbar-relative placement across edges, negative coordinates, and DPI
void TestTaskbarPlacement() {
    const RECT bottomSecondary = { -1920, 1032, 0, 1080 };
    const RECT bottom96 = CalculateTaskbarOverlayRect(bottomSecondary, ABE_BOTTOM, 96);
    AssertInside(bottom96, bottomSecondary);
    assert(bottom96.right - bottom96.left == 132);
    assert(bottom96.bottom - bottom96.top == 40);

    const RECT bottomPositive = CalculateTaskbarOverlayRect(bottomSecondary, ABE_BOTTOM, 96, 100);
    const RECT bottomNegative = CalculateTaskbarOverlayRect(bottomSecondary, ABE_BOTTOM, 96, -100);
    assert(bottomPositive.left - bottom96.left == 100);
    assert(bottomNegative.left - bottom96.left == -100);

    const RECT topSecondary = { 1920, 0, 4480, 60 };
    const RECT top120 = CalculateTaskbarOverlayRect(topSecondary, ABE_TOP, 120);
    AssertInside(top120, topSecondary);
    assert(top120.right - top120.left == 165);
    assert(top120.bottom - top120.top == 50);

    const RECT left = { -1600, -900, -1540, 0 };
    AssertInside(CalculateTaskbarOverlayRect(left, ABE_LEFT, 144), left);

    const RECT right = { 2500, -200, 2560, 1240 };
    const RECT rightBase = CalculateTaskbarOverlayRect(right, ABE_RIGHT, 192);
    const RECT rightOffset = CalculateTaskbarOverlayRect(right, ABE_RIGHT, 192, -100);
    AssertInside(rightBase, right);
    AssertInside(rightOffset, right);
    assert(rightOffset.top - rightBase.top == -200);

    const RECT wideBottom = { 0, 2080, 3840, 2160 };
    const RECT bottom168 = CalculateTaskbarOverlayRect(wideBottom, ABE_BOTTOM, 168);
    assert(bottom168.right - bottom168.left == 231);
    assert(bottom168.bottom - bottom168.top == 70);

    const RECT bottom192 = CalculateTaskbarOverlayRect(wideBottom, ABE_BOTTOM, 192);
    assert(bottom192.right - bottom192.left == 264);
    const RECT bottom192Offset = CalculateTaskbarOverlayRect(wideBottom, ABE_BOTTOM, 192, 100);
    assert(bottom192Offset.left - bottom192.left == 200);

    const RECT farLeft = CalculateTaskbarOverlayRect(wideBottom, ABE_BOTTOM, 96,
                                                     TASKBAR_METER_OFFSET_MIN);
    const RECT farRight = CalculateTaskbarOverlayRect(wideBottom, ABE_BOTTOM, 96,
                                                      TASKBAR_METER_OFFSET_MAX);
    AssertInside(farLeft, wideBottom);
    AssertInside(farRight, wideBottom);
    assert(farLeft.left == wideBottom.left + 2);
    assert(farRight.right == wideBottom.right - 2);
    printf("PASS: TestTaskbarPlacement\n");
}

// Test 8: GDI grayscale coverage becomes valid premultiplied BGRA
void TestOverlayAlphaComposition() {
    BYTE pixels[24] = {
        0, 0, 0, 0,       128, 128, 128, 0, 255, 255, 255, 0,
        0, 0, 0, 0,        64,  64,  64, 0, 255, 255, 255, 0,
    };
    const COLORREF top = RGB(10, 200, 100);
    const COLORREF bottom = RGB(220, 150, 30);
    ApplyOverlayAlpha(pixels, 3, 2, 12, 1, top, bottom);
    auto premultiply = [](BYTE channel, BYTE alpha) {
        return static_cast<BYTE>((static_cast<unsigned>(channel) * alpha) / 255U);
    };

    assert(pixels[0] == 0 && pixels[1] == 0 && pixels[2] == 0 && pixels[3] == 0);
    assert(pixels[4] == premultiply(100, 128));
    assert(pixels[5] == premultiply(200, 128));
    assert(pixels[6] == premultiply(10, 128));
    assert(pixels[7] == 128);
    assert(pixels[11] == 255);
    assert(pixels[16] == premultiply(30, 64));
    assert(pixels[17] == premultiply(150, 64));
    assert(pixels[18] == premultiply(220, 64));
    assert(pixels[19] == 64);
    assert(pixels[23] == 255);
    printf("PASS: TestOverlayAlphaComposition\n");

    // The meter draws its background at alpha 1 so the whole box takes clicks
    // (alpha 0 lets them through): black, premultiplied, so invisible.
    BYTE meter[12] = { 0, 0, 0, 0,   0, 0, 0, 0,   200, 200, 200, 0 };
    ApplyOverlayAlpha(meter, 3, 1, 12, 1, RGB(255, 255, 255), RGB(255, 255, 255), 1);
    assert(meter[0] == 0 && meter[1] == 0 && meter[2] == 0 && meter[3] == 1);
    assert(meter[7] == 1);
    assert(meter[8] == 200 && meter[11] == 200);   // text keeps its coverage
    printf("PASS: TestOverlayAlphaComposition (clickable background)\n");
}

void TestByteTotals() {
    wchar_t buf[64];
    FormatBytes(1024ULL * 1024 * 1024 * 1023, buf, _countof(buf));
    assert(wcscmp(buf, L"1023.00 GB") == 0);
    FormatBytes(1024ULL * 1024 * 1024 * 1024, buf, _countof(buf));
    assert(wcscmp(buf, L"1.00 TB") == 0);
    FormatBytes(1024ULL * 1024 * 1024 * 1024 * 1536, buf, _countof(buf));
    assert(wcscmp(buf, L"1536.00 TB") == 0);
    FormatBytes(ULLONG_MAX, buf, _countof(buf));
    assert(wcscmp(buf, L"16777216.00 TB") == 0);
    printf("PASS: TestByteTotals\n");
}

void TestStartupCommandComparison() {
    assert(IsSameStartupCommand(L"\"C:\\Tools\\WinNetMeter.exe\"", L"\"C:\\Tools\\WinNetMeter.exe\""));
    // Paths are case-insensitive on Windows: the same exe typed differently.
    assert(IsSameStartupCommand(L"\"c:\\tools\\winnetmeter.EXE\"", L"\"C:\\Tools\\WinNetMeter.exe\""));
    assert(!IsSameStartupCommand(L"\"D:\\Other\\WinNetMeter.exe\"", L"\"C:\\Tools\\WinNetMeter.exe\""));
    assert(!IsSameStartupCommand(L"C:\\Tools\\WinNetMeter.exe", L"\"C:\\Tools\\WinNetMeter.exe\""));
    assert(!IsSameStartupCommand(nullptr, L"x") && !IsSameStartupCommand(L"x", nullptr));
    printf("PASS: TestStartupCommandComparison\n");
}

// A settings file that exists but cannot be opened must not load as a first
// run without saying so: the caller would then save the defaults over it.
void TestUnreadableSettings() {
    const wchar_t* path = L".\\test_unreadable.ini";
    DeleteFileW(path);
    AppSettings fresh;
    assert(LoadSettingsCustom(&fresh, path));                    // missing: a first run, fine

    AppSettings saved;
    saved.lifetimeDownloaded = 123456789;
    saved.fontSize = 11.0;
    assert(SaveSettingsCustom(&saved, path));
    HANDLE holder = CreateFileW(path, GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    assert(holder != INVALID_HANDLE_VALUE);
    AppSettings blocked;
    const ULONGLONG start = GetTickCount64();
    assert(!LoadSettingsCustom(&blocked, path));
    const ULONGLONG waited = GetTickCount64() - start;
    printf("INFO: gave up on a locked settings file after %llu ms\n", waited);
    assert(waited < 3000);
    assert(blocked.lifetimeDownloaded == 0 && blocked.fontSize == 8.0);   // defaults
    CloseHandle(holder);

    AppSettings loaded;
    assert(LoadSettingsCustom(&loaded, path));
    assert(loaded.lifetimeDownloaded == 123456789 && loaded.fontSize == 11.0);
    DeleteFileW(path);
    printf("PASS: TestUnreadableSettings\n");
}

// Test 9: Fullscreen geometry detection (deterministic, no live windows)
// Uses the actual production IsWindowRectFullscreen helper from overlay.h
void TestFullscreenDetection() {
    // Primary monitor 1920x1080
    const RECT mon1 = { 0, 0, 1920, 1080 };

    // Exact fullscreen match
    const RECT fullscreen1 = { 0, 0, 1920, 1080 };
    assert(IsWindowRectFullscreen(fullscreen1, mon1));

    // Fullscreen with 1px tolerance (DWM rounding)
    const RECT fullscreenTolerance = { 1, 0, 1920, 1080 };
    assert(IsWindowRectFullscreen(fullscreenTolerance, mon1));
    const RECT fullscreenTolerance2 = { 0, 0, 1919, 1080 };
    assert(IsWindowRectFullscreen(fullscreenTolerance2, mon1));

    // Normal maximized window (occupies rcWork, NOT rcMonitor)
    // Taskbar at bottom takes ~48px, so maximized leaves 0,0 -> 1920,1032
    const RECT maximized = { 0, 0, 1920, 1032 };
    assert(!IsWindowRectFullscreen(maximized, mon1));

    // Maximized with invisible borders (Win10/11 adds ~7px borders)
    const RECT maximizedBorders = { -7, 0, 1927, 1032 };
    assert(!IsWindowRectFullscreen(maximizedBorders, mon1));

    // Regular window
    const RECT regularWindow = { 100, 100, 800, 600 };
    assert(!IsWindowRectFullscreen(regularWindow, mon1));

    // Window slightly smaller than monitor (2px gap) — NOT fullscreen
    const RECT nearFullscreen = { 2, 0, 1918, 1080 };
    assert(!IsWindowRectFullscreen(nearFullscreen, mon1));

    printf("PASS: TestFullscreenDetection (primary monitor)\n");

    // Secondary monitor with negative coordinates (-1920,0 -> 0,1080)
    const RECT mon2 = { -1920, 0, 0, 1080 };
    const RECT fullscreenMon2 = { -1920, 0, 0, 1080 };
    assert(IsWindowRectFullscreen(fullscreenMon2, mon2));
    const RECT maximizedMon2 = { -1920, 0, 0, 1032 };
    assert(!IsWindowRectFullscreen(maximizedMon2, mon2));

    printf("PASS: TestFullscreenDetection (negative coordinates)\n");

    // Monitor above primary at (0, -1440, 2560, 0)
    const RECT monAbove = { 0, -1440, 2560, 0 };
    const RECT fullscreenAbove = { 0, -1440, 2560, 0 };
    assert(IsWindowRectFullscreen(fullscreenAbove, monAbove));
    const RECT maximizedAbove = { 0, -1440, 2560, -48 };
    assert(!IsWindowRectFullscreen(maximizedAbove, monAbove));

    printf("PASS: TestFullscreenDetection (monitor above)\n");

    // Cross-monitor: fullscreen on monitor 2 should NOT match monitor 1
    assert(!IsWindowRectFullscreen(fullscreenMon2, mon1));
    assert(!IsWindowRectFullscreen(fullscreenAbove, mon1));

    // Oversized window (covers more than monitor) — still fullscreen
    const RECT oversized = { -10, -10, 1930, 1090 };
    assert(IsWindowRectFullscreen(oversized, mon1));

    printf("PASS: TestFullscreenDetection (cross-monitor and oversized)\n");
}

// Regression: SaveSettingsCustom used to return void and ignore every write
// result, so a read-only or locked settings file silently discarded settings
// and accumulated traffic totals.
void TestSaveReportsFailure() {
    const wchar_t* path = L".\\test_settings_failure.ini";
    DeleteFileW(path);

    AppSettings s;
    s.lifetimeDownloaded = 1000;
    s.lifetimeUploaded = 2000;
    assert(SaveSettingsCustom(&s, path) == true);

    // A read-only target must be reported, not silently skipped.
    SetFileAttributesW(path, FILE_ATTRIBUTE_READONLY);
    AddLifetimeTraffic(&s, 5ULL * 1024 * 1024 * 1024, 900);
    assert(SaveSettingsCustom(&s, path) == false);

    // The previous contents must survive a failed save intact.
    SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
    AppSettings afterFailure;
    LoadSettingsCustom(&afterFailure, path);
    assert(afterFailure.lifetimeDownloaded == 1000);
    assert(afterFailure.lifetimeUploaded == 2000);
    printf("PASS: TestSaveReportsFailure\n");

    // Once writable again the save succeeds and round-trips.
    assert(SaveSettingsCustom(&s, path) == true);
    AppSettings reloaded;
    LoadSettingsCustom(&reloaded, path);
    assert(reloaded.lifetimeDownloaded == s.lifetimeDownloaded);
    assert(reloaded.lifetimeUploaded == s.lifetimeUploaded);
    printf("PASS: TestSaveRecoversAfterFailure\n");

    // The atomic write must not leave its temp file behind.
    std::wstring temp = std::wstring(path) + L".tmp";
    assert(GetFileAttributesW(temp.c_str()) == INVALID_FILE_ATTRIBUTES);
    printf("PASS: TestSaveLeavesNoTempFile\n");

    DeleteFileW(path);
}

// The settings file is now written by hand as UTF-16LE, and prefixes/font
// names may be non-ASCII, so verify a full non-ASCII round trip.
void TestUnicodeSettingsRoundTrip() {
    const wchar_t* path = L".\\test_settings_unicode.ini";
    DeleteFileW(path);

    AppSettings s;
    wcscpy_s(s.downPrefix, L"↓下");   // down arrow + CJK
    wcscpy_s(s.upPrefix, L"↑上");
    wcscpy_s(s.fontFamily, L"メイリオ"); // Japanese font name
    s.fontSize = 9.5;
    s.taskbarOffset = -1234;
    s.decimalPlaces = 1;
    s.minimumSpeedUnit = MinimumSpeedUnit::Megabytes;
    s.lifetimeDownloaded = 123456789012ULL;
    assert(SaveSettingsCustom(&s, path) == true);

    AppSettings r;
    LoadSettingsCustom(&r, path);
    assert(wcscmp(r.downPrefix, s.downPrefix) == 0);
    assert(wcscmp(r.upPrefix, s.upPrefix) == 0);
    assert(wcscmp(r.fontFamily, s.fontFamily) == 0);
    assert(r.taskbarOffset == -1234);
    assert(r.decimalPlaces == 1);
    assert(r.minimumSpeedUnit == MinimumSpeedUnit::Megabytes);
    assert(r.lifetimeDownloaded == 123456789012ULL);
    printf("PASS: TestUnicodeSettingsRoundTrip\n");

    DeleteFileW(path);
}

// Settings files written by earlier versions are ANSI. GetPrivateProfileString
// still reads them, so an upgrade must not lose the user's configuration.
void TestLegacyAnsiSettingsStillLoad() {
    const wchar_t* path = L".\\test_settings_legacy_ansi.ini";
    DeleteFileW(path);

    // Exactly what the previous WritePrivateProfileStringW implementation produced.
    const char* ansi =
        "[Overlay]\r\nFontFamily=Consolas\r\nDownloadPrefix=x2193\r\nUploadPrefix=x2191\r\n"
        "FontSize=10.0\r\nFontStyle=0\r\nShowWidget=0\r\nTaskbarOffset=250\r\n"
        "MinimumSpeedUnit=GB/s\r\nDecimalPlaces=0\r\nDownloadColor=255\r\nUploadColor=65280\r\n"
        "[General]\r\nShowTrayIcon=1\r\n"
        "[Totals]\r\nDownloaded=99887766\r\nUploaded=5544332211\r\nSince=2025-01-31\r\n";
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    assert(f != INVALID_HANDLE_VALUE);
    DWORD written = 0;
    WriteFile(f, ansi, static_cast<DWORD>(strlen(ansi)), &written, nullptr);
    CloseHandle(f);

    AppSettings r;
    LoadSettingsCustom(&r, path);
    assert(wcscmp(r.fontFamily, L"Consolas") == 0);
    assert(wcscmp(r.downPrefix, L"↓") == 0);
    assert(r.showWidget == 0);
    assert(r.showTrayIcon == 1);
    assert(r.taskbarOffset == 250);
    assert(r.minimumSpeedUnit == MinimumSpeedUnit::Gigabytes);
    assert(r.decimalPlaces == 0);
    assert(r.down == 255);
    assert(r.up == 65280);
    assert(r.lifetimeDownloaded == 99887766ULL);
    assert(r.lifetimeUploaded == 5544332211ULL);
    assert(wcscmp(r.lifetimeSince, L"2025-01-31") == 0);
    printf("PASS: TestLegacyAnsiSettingsStillLoad\n");

    // Re-saving upgrades it in place without losing anything.
    assert(SaveSettingsCustom(&r, path) == true);
    AppSettings upgraded;
    LoadSettingsCustom(&upgraded, path);
    assert(wcscmp(upgraded.fontFamily, L"Consolas") == 0);
    assert(upgraded.lifetimeUploaded == 5544332211ULL);
    assert(wcscmp(upgraded.lifetimeSince, L"2025-01-31") == 0);
    printf("PASS: TestLegacyAnsiSettingsUpgradeInPlace\n");

    DeleteFileW(path);
}

// Regression: the 0.1.6 atomic save (MoveFileExW replace) failed whenever any
// other handle was open on settings.ini, even one sharing delete access, while
// the older in-place write succeeded. Scanners, indexers and sync tools hold
// such handles. Expected now: delete-sharing holder -> atomic replace works;
// read/write holder -> in-place fallback works; read-only holder -> fails and
// the file is left as it was (the old code failed there too).
void TestSaveWithOpenHandles() {
    const wchar_t* path = L".\\test_settings_shared.ini";
    struct Case { DWORD share; bool expectSaved; const char* name; } cases[] = {
        { FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, true, "read|write|delete" },
        { FILE_SHARE_READ | FILE_SHARE_WRITE, true, "read|write" },
        { FILE_SHARE_READ, false, "read" },
    };
    int offset = 100;
    for (const Case& c : cases) {
        DeleteFileW(path);
        AppSettings s;
        s.taskbarOffset = offset;
        assert(SaveSettingsCustom(&s, path));
        HANDLE holder = CreateFileW(path, GENERIC_READ, c.share, nullptr, OPEN_EXISTING, 0, nullptr);
        assert(holder != INVALID_HANDLE_VALUE);
        s.taskbarOffset = offset + 1;
        bool saved = SaveSettingsCustom(&s, path);
        CloseHandle(holder);
        AppSettings loaded;
        LoadSettingsCustom(&loaded, path);
        if (saved != c.expectSaved) printf("FAIL: holder %s: saved=%d expected=%d\n", c.name, saved, c.expectSaved);
        assert(saved == c.expectSaved);
        assert(loaded.taskbarOffset == (c.expectSaved ? offset + 1 : offset));
        offset += 10;
    }
    std::wstring temp = std::wstring(path) + L".tmp";
    assert(GetFileAttributesW(temp.c_str()) == INVALID_FILE_ATTRIBUTES);
    DeleteFileW(path);
    printf("PASS: TestSaveWithOpenHandles\n");
}

// Integration tests redirect the settings file. SaveSettings, LoadSettings and
// GetSettingsPath must all follow the override, it must be absolute (the INI
// reader resolves relative names against %WINDIR%), and nullptr must restore it.
void TestSettingsPathOverride() {
    wchar_t defaultPath[MAX_PATH * 4] = {};
    GetSettingsPath(defaultPath, _countof(defaultPath));

    SetSettingsPathOverride(L".\\test_override\\settings.ini");
    wchar_t overridden[MAX_PATH * 4] = {};
    GetSettingsPath(overridden, _countof(overridden));
    assert(wcsstr(overridden, L"test_override\\settings.ini") != nullptr);
    assert(overridden[1] == L':' || (overridden[0] == L'\\' && overridden[1] == L'\\'));

    AppSettings saved;
    saved.taskbarOffset = 123;
    assert(SaveSettings(&saved));
    assert(GetFileAttributesW(overridden) != INVALID_FILE_ATTRIBUTES);
    AppSettings loaded;
    LoadSettings(&loaded);
    assert(loaded.taskbarOffset == 123);

    SetSettingsPathOverride(nullptr);
    wchar_t restored[MAX_PATH * 4] = {};
    GetSettingsPath(restored, _countof(restored));
    assert(wcscmp(restored, defaultPath) == 0);

    DeleteFileW(overridden);
    RemoveDirectoryW(L".\\test_override");
    printf("PASS: TestSettingsPathOverride\n");
}

int main() {
    // Unbuffered: a failing assert aborts without flushing, which would hide the
    // diagnostics printed just before it.
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("Running WinNetMeter Native Robustness & Regression Tests...\n");
    TestSpeedFormatting();
    TestUnchangedIndependentFormatting();
    TestPrefixesAndLifetimeTotals();
    TestNetSamplerMock();
    TestSettings();
    TestSettingsPathOverride();
    TestSaveReportsFailure();
    TestSaveWithOpenHandles();
    TestUnicodeSettingsRoundTrip();
    TestLegacyAnsiSettingsStillLoad();
    TestSpeedFormattingSettings();
    TestTaskbarOffsetSettings();
    TestLiveAdapters();
    TestHiddenAdapters();
    TestGdiResourceLeakCheck();
    TestAdapterRebindAndNoFallback();
    TestChooseAdapter();
    TestAdapterSettings();
    TestBitRateFormatting();
    TestSpeedUnitsSetting();
    TestMeterColors();
    TestIconAlpha();
    TestMeterIcon();
    TestLocalizedSinceDate();
    TestDefaultRouteLookup();
    TestTaskbarPlacement();
    TestMeterAnchors();
    TestMeterTextWidth();
    TestMoveRectInside();
    TestAnchorSettings();
    TestEmbedSetting();
    TestAllTaskbarsSetting();
    TestSecondaryTaskbarGeometry();
    TestStackedSpeedText();
    TestStackedMeterGeometry();
    TestFittingFont();
    TestTextInk();
    TestOverlayAlphaComposition();
    TestFullscreenDetection();
    TestByteTotals();
    TestStartupCommandComparison();
    TestUnreadableSettings();
    printf("ALL TESTS PASSED\n");
    return 0;
}
