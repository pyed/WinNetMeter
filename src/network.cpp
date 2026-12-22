#include "network.h"
#include <stdio.h>
#include <stdlib.h>
#include <climits>
#include <cmath>
#include <cwchar>

static void FormatBitRate(ULONGLONG bytesPerSecond, MinimumSpeedUnit minimumUnit,
                          int decimalPlaces, wchar_t* out, size_t maxLen) {
    const double bitsPerSecond = static_cast<double>(bytesPerSecond) * 8.0;
    int unit = 0;
    if (bitsPerSecond >= 1e9) {
        unit = 3;
    } else if (bitsPerSecond >= 1e6) {
        unit = 2;
    } else if (bitsPerSecond >= 1e3) {
        unit = 1;
    }

    int floor = static_cast<int>(minimumUnit);
    if (floor < 0 || floor > 3) floor = 0;
    if (floor > unit) unit = floor;

    if (unit == 0) {
        // Below 1 Kbps the byte count is under 125, so this cannot overflow.
        swprintf_s(out, maxLen, L"%llu bps", static_cast<unsigned long long>(bytesPerSecond) * 8ULL);
        return;
    }

    static constexpr double divisors[] = { 1.0, 1e3, 1e6, 1e9 };
    static constexpr const wchar_t* suffixes[] = { L"bps", L"Kbps", L"Mbps", L"Gbps" };
    int precision = ClampSpeedDecimalPlaces(decimalPlaces);
    double scale = precision == 0 ? 1.0 : (precision == 1 ? 10.0 : 100.0);
    double value = std::round(bitsPerSecond / divisors[unit] * scale) / scale;
    swprintf_s(out, maxLen, L"%.*f %s", precision, value, suffixes[unit]);
}

void FormatSpeed(ULONGLONG bytesPerSecond, MinimumSpeedUnit minimumUnit,
                 int decimalPlaces, wchar_t* out, size_t maxLen, bool bits) {
    if (bits) {
        FormatBitRate(bytesPerSecond, minimumUnit, decimalPlaces, out, maxLen);
        return;
    }
    int unit = 0;
    if (bytesPerSecond >= 1024ULL * 1024 * 1024) {
        unit = 3;
    } else if (bytesPerSecond >= 1024ULL * 1024) {
        unit = 2;
    } else if (bytesPerSecond >= 1024) {
        unit = 1;
    }

    int floor = static_cast<int>(minimumUnit);
    if (floor < 0 || floor > 3) floor = 0;
    if (floor > unit) unit = floor;

    if (unit == 0) {
        swprintf_s(out, maxLen, L"%llu B/s", static_cast<unsigned long long>(bytesPerSecond));
        return;
    }

    static constexpr double divisors[] = { 1.0, 1024.0, 1024.0 * 1024.0,
                                           1024.0 * 1024.0 * 1024.0 };
    static constexpr const wchar_t* suffixes[] = { L"B/s", L"KB/s", L"MB/s", L"GB/s" };
    int precision = ClampSpeedDecimalPlaces(decimalPlaces);
    double scale = precision == 0 ? 1.0 : (precision == 1 ? 10.0 : 100.0);
    double value = static_cast<double>(bytesPerSecond) / divisors[unit];
    value = std::round(value * scale) / scale;
    swprintf_s(out, maxLen, L"%.*f %s", precision, value, suffixes[unit]);
}

void FormatBytes(ULONGLONG bytes, wchar_t* out, size_t maxLen) {
    if (bytes < 1024) {
        swprintf_s(out, maxLen, L"%llu B", static_cast<unsigned long long>(bytes));
    } else if (bytes < 1024ULL * 1024) {
        swprintf_s(out, maxLen, L"%.2f KB", static_cast<double>(bytes) / 1024.0);
    } else if (bytes < 1024ULL * 1024 * 1024) {
        swprintf_s(out, maxLen, L"%.2f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    } else if (bytes < 1024ULL * 1024 * 1024 * 1024) {
        swprintf_s(out, maxLen, L"%.2f GB", static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
    } else {
        // Saved totals reach terabytes in a year or two of normal use.
        swprintf_s(out, maxLen, L"%.2f TB", static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0 * 1024.0));
    }
}

void FormatCompact(ULONGLONG bytesPerSecond, wchar_t* out, size_t maxLen, bool bits) {
    if (bits) {
        // Same shape as bytes, decimal multiples; a lowercase b marks plain bits.
        const unsigned long long rate = bytesPerSecond > ULLONG_MAX / 8 ? ULLONG_MAX : bytesPerSecond * 8ULL;
        if (rate < 1000ULL) {
            swprintf_s(out, maxLen, L"%llub", rate);
        } else if (rate < 1000000ULL) {
            swprintf_s(out, maxLen, L"%lluK", rate / 1000ULL);
        } else if (rate < 1000000000ULL) {
            swprintf_s(out, maxLen, L"%lluM", rate / 1000000ULL);
        } else {
            swprintf_s(out, maxLen, L"%lluG", rate / 1000000000ULL);
        }
        return;
    }
    if (bytesPerSecond < 1024) {
        swprintf_s(out, maxLen, L"%lluB", static_cast<unsigned long long>(bytesPerSecond));
    } else if (bytesPerSecond < 1024ULL * 1024) {
        swprintf_s(out, maxLen, L"%lluK", static_cast<unsigned long long>(bytesPerSecond / 1024ULL));
    } else if (bytesPerSecond < 1024ULL * 1024 * 1024) {
        swprintf_s(out, maxLen, L"%lluM", static_cast<unsigned long long>(bytesPerSecond / (1024ULL * 1024ULL)));
    } else {
        swprintf_s(out, maxLen, L"%lluG", static_cast<unsigned long long>(bytesPerSecond / (1024ULL * 1024ULL * 1024ULL)));
    }
}

void FormatPrefixedSpeed(const wchar_t* prefix, const wchar_t* speed, wchar_t* out, size_t maxLen) {
    if (!out || maxLen == 0) return;
    const wchar_t* safeSpeed = speed ? speed : L"";
    if (prefix && prefix[0]) {
        _snwprintf_s(out, maxLen, _TRUNCATE, L"%s  %s", prefix, safeSpeed);
    } else {
        wcsncpy_s(out, maxLen, safeSpeed, _TRUNCATE);
    }
}

void FormatStackedSpeed(const wchar_t* prefix, const wchar_t* speed, int decimalPlaces,
                        std::wstring* head, std::wstring* unit, std::wstring* widestHead) {
    const std::wstring text = speed ? speed : L"";
    const size_t space = text.rfind(L' ');
    std::wstring lead;
    if (prefix && prefix[0]) {
        lead = prefix;
        lead += L' ';
    }
    *head = lead + (space == std::wstring::npos ? text : text.substr(0, space));
    *unit = space == std::wstring::npos ? std::wstring() : text.substr(space + 1);
    // Values stay below 10000 in their unit (the next unit takes over first), so
    // four integer digits bound the width; 8 is as wide as any digit.
    *widestHead = lead + L"8888";
    if (decimalPlaces > 0) {
        *widestHead += L'.';
        widestHead->append(static_cast<size_t>(decimalPlaces), L'8');
    }
}

// Retrieves live row by stable NET_LUID
static bool FetchRowByLuid(NET_LUID luid, MIB_IF_ROW2* row) {
    if (luid.Value == 0) return false;
    memset(row, 0, sizeof(MIB_IF_ROW2));
    row->InterfaceLuid = luid;
    if (GetIfEntry2(row) == NO_ERROR) {
        return !row->InterfaceAndOperStatusFlags.FilterInterface;
    }
    return false;
}

bool IsHiddenAdapter(const wchar_t* alias, IF_OPER_STATUS status, ULONGLONG octets) {
    // Windows' own mark (NCF_HIDDEN, in the driver's registry entry) is not in the
    // interface table; these names and states stand in for it.
    if (octets != 0) return false;
    return status == IfOperStatusNotPresent ||
           (alias && (wcschr(alias, L'*') || wcsncmp(alias, L"vSwitch (", 9) == 0));
}

int GetAdapters(AdapterInfo* out, int maxCount) {
    MIB_IF_TABLE2* table = nullptr;
    int count = 0;
    if (GetIfTable2(&table) == NO_ERROR && table) {
        for (DWORD i = 0; i < table->NumEntries && count < maxCount; ++i) {
            const auto& r = table->Table[i];
            if (r.InterfaceAndOperStatusFlags.FilterInterface) {
                continue;
            }
            bool isSupported = (r.Type == ADAPTER_TYPE_ETHERNET ||
                                r.Type == ADAPTER_TYPE_WIFI ||
                                r.Type == ADAPTER_TYPE_GIGABIT ||
                                r.Type == ADAPTER_TYPE_PPP ||
                                r.Type == ADAPTER_TYPE_VIRTUAL ||
                                r.Type == ADAPTER_TYPE_TUNNEL ||
                                r.Type == ADAPTER_TYPE_WWANPP ||
                                r.Type == ADAPTER_TYPE_WWANPP2);
            if (isSupported) {
                out[count].luid = r.InterfaceLuid;
                out[count].ifIndex = r.InterfaceIndex;
                out[count].status = r.OperStatus;
                out[count].type = r.Type;
                out[count].hidden = IsHiddenAdapter(r.Alias, r.OperStatus, r.InOctets + r.OutOctets);
                wcsncpy_s(out[count].name, _countof(out[count].name), r.Alias, _TRUNCATE);
                ++count;
            }
        }
        FreeMibTable(table);
    }
    return count;
}

bool GetDefaultRouteLuid(NET_LUID* luid) {
    if (!luid) return false;
    luid->Value = 0;
    // Public resolver addresses, written without htonl/inet_pton so the exe does
    // not gain a ws2_32 dependency. 1.1.1.1 reads the same in either byte order.
    SOCKADDR_IN v4 = {};
    v4.sin_family = AF_INET;
    v4.sin_addr.S_un.S_addr = 0x01010101;
    DWORD index = 0;
    if (GetBestInterfaceEx(reinterpret_cast<SOCKADDR*>(&v4), &index) != NO_ERROR) {
        static const BYTE address[16] = { 0x26, 0x06, 0x47, 0x00, 0x47, 0x00, 0, 0,
                                          0, 0, 0, 0, 0, 0, 0x11, 0x11 };  // 2606:4700:4700::1111
        SOCKADDR_IN6 v6 = {};
        v6.sin6_family = AF_INET6;
        memcpy(&v6.sin6_addr, address, sizeof(address));
        if (GetBestInterfaceEx(reinterpret_cast<SOCKADDR*>(&v6), &index) != NO_ERROR) return false;
    }
    return ConvertInterfaceIndexToLuid(index, luid) == NO_ERROR && luid->Value != 0;
}

int ChooseAdapter(const AdapterInfo* list, int count, bool automatic, NET_LUID defaultRoute,
                  NET_LUID savedLuid, const wchar_t* savedAlias) {
    if (!list || count <= 0) return -1;
    if (automatic) {
        if (defaultRoute.Value == 0) return -1;
        for (int i = 0; i < count; ++i) {
            if (list[i].luid.Value == defaultRoute.Value) return i;
        }
        return -1;
    }
    if (savedLuid.Value != 0) {
        for (int i = 0; i < count; ++i) {
            if (list[i].luid.Value == savedLuid.Value) return i;
        }
    }
    int match = -1;
    int matches = 0;
    if (savedAlias && savedAlias[0]) {
        for (int i = 0; i < count; ++i) {
            if (wcscmp(list[i].name, savedAlias) == 0) {
                match = i;
                ++matches;
            }
        }
    }
    return matches == 1 ? match : -1;
}

static LARGE_INTEGER GetQpcFrequency() {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return f;
}

void NetSampler::UpdateMock(ULONGLONG inBytes, ULONGLONG outBytes, LARGE_INTEGER now,
                            LARGE_INTEGER freq, IF_OPER_STATUS operStatus,
                            ULONGLONG* outDownBps, ULONGLONG* outUpBps) {
    *outDownBps = 0;
    *outUpBps = 0;

    if (operStatus != IfOperStatusUp) {
        return;
    }

    if (!valid) {
        lastIn = inBytes;
        lastOut = outBytes;
        lastQpc = now;
        valid = true;
        return;
    }

    double secs = static_cast<double>(now.QuadPart - lastQpc.QuadPart) / static_cast<double>(freq.QuadPart);
    if (secs < 0.001) {
        secs = 0.001;
    }

    ULONGLONG dIn = (inBytes >= lastIn) ? (inBytes - lastIn) : 0;
    ULONGLONG dOut = (outBytes >= lastOut) ? (outBytes - lastOut) : 0;

    lastIn = inBytes;
    lastOut = outBytes;
    lastQpc = now;

    totalIn += dIn;
    totalOut += dOut;

    *outDownBps = static_cast<ULONGLONG>(static_cast<double>(dIn) / secs);
    *outUpBps = static_cast<ULONGLONG>(static_cast<double>(dOut) / secs);
}

bool NetSampler::Sample(NET_LUID luid, ULONGLONG* outDownBps, ULONGLONG* outUpBps) {
    MIB_IF_ROW2 row;
    if (!FetchRowByLuid(luid, &row)) {
        *outDownBps = 0;
        *outUpBps = 0;
        return false;
    }

    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    LARGE_INTEGER freq = GetQpcFrequency();

    UpdateMock(row.InOctets, row.OutOctets, now, freq, row.OperStatus, outDownBps, outUpBps);
    return true;
}
