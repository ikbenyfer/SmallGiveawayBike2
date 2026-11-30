/* HTTPS ophalen voor de echte NL-kaart (blokkerend; alleen aanroepen vanuit de kaart-thread).
 * Windows: WinHTTP (onderdeel van Windows). Linux/Steam Deck: het programma curl (standaard aanwezig). */
#include "nlnet.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>

int nl_http_get(const char *url, char **out, long *len) {
    *out = NULL; *len = 0;
    wchar_t wurl[2048], host[256], path[2048];
    if (!MultiByteToWideChar(CP_UTF8, 0, url, -1, wurl, 2048)) return 0;
    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof uc);
    uc.dwStructSize = sizeof uc;
    uc.lpszHostName = host; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 2048;
    wchar_t extra[2048];
    uc.lpszExtraInfo = extra; uc.dwExtraInfoLength = 2048;
    if (!WinHttpCrackUrl(wurl, 0, 0, &uc)) return 0;
    wcsncat(path, extra, 2047 - wcslen(path));
    HINTERNET s = WinHttpOpen(L"SmallGiveawayBike2/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0), c = NULL, q = NULL;
    int ok = 0;
    char *buf = NULL;
    long n = 0, cap = 0;
    if (s) {
        WinHttpSetTimeouts(s, 10000, 10000, 20000, 30000);
        c = WinHttpConnect(s, host, uc.nPort, 0);
    }
    if (c) q = WinHttpOpenRequest(c, L"GET", path, NULL, NULL, NULL, uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (q && WinHttpSendRequest(q, NULL, 0, NULL, 0, 0, 0) && WinHttpReceiveResponse(q, NULL)) {
        DWORD status = 0, sz = sizeof status;
        WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &status, &sz, NULL);
        if (status == 200) {
            ok = 1;
            for (;;) {
                DWORD avail = 0, got = 0;
                if (!WinHttpQueryDataAvailable(q, &avail) || avail == 0) break;
                if (n + (long)avail + 1 > cap) {
                    cap = (n + (long)avail + 1) * 2;
                    char *nb = (char *)realloc(buf, (size_t)cap);
                    if (!nb) { ok = 0; break; }
                    buf = nb;
                }
                if (!WinHttpReadData(q, buf + n, avail, &got)) { ok = 0; break; }
                n += (long)got;
            }
        }
    }
    if (q) WinHttpCloseHandle(q);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    if (!ok || !buf) { free(buf); return 0; }
    buf[n] = 0;
    *out = buf; *len = n;
    return 1;
}

#else

int nl_http_get(const char *url, char **out, long *len) {
    *out = NULL; *len = 0;
    if (strchr(url, '\'')) return 0;   /* url's van PDOK/3D BAG bevatten dit nooit */
    char cmd[2600];
    snprintf(cmd, sizeof cmd, "curl -sfL --max-time 40 -A SmallGiveawayBike2 '%s'", url);
    FILE *p = popen(cmd, "r");
    if (!p) return 0;
    char *buf = NULL;
    long n = 0, cap = 0;
    for (;;) {
        if (n + 65536 + 1 > cap) {
            cap = (n + 65536 + 1) * 2;
            char *nb = (char *)realloc(buf, (size_t)cap);
            if (!nb) break;
            buf = nb;
        }
        size_t got = fread(buf + n, 1, 65536, p);
        if (got == 0) break;
        n += (long)got;
    }
    int rc = pclose(p);
    if (rc != 0 || !buf || n == 0) { free(buf); return 0; }
    buf[n] = 0;
    *out = buf; *len = n;
    return 1;
}

#endif
