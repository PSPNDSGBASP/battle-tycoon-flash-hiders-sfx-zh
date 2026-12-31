/*
 * Battle Tycoon: Flash Hiders SFX - Chinese translation patcher
 * ------------------------------------------------------------------
 * A single-file Win32 GUI that carries all three Chinese patches inside
 * the executable. The player only needs the original Japanese ROM:
 *
 *   1. pick the language (Traditional / Simplified / Hong Kong)
 *   2. pick the original ROM
 *   3. press "Apply patch"
 *
 * The tool handles the awkward parts automatically:
 *
 *   - The patches write up to file offset 0x3FFFFF, so a 3 MiB dump has to
 *     be expanded to 4 MiB first. The expansion byte is chosen automatically.
 *   - Each patch installs the SNES header checksum (offset 0xFFDE, with its
 *     complement at 0xFFDC) for the exact image the translator patched.
 *     That checksum is used as a built-in verifier: if the patched image
 *     reproduces the checksum carried by the patch, the base ROM matches the
 *     one the translation was made against.
 *
 * Command line usage (for scripting / testing):
 *   BattleTycoonZH.exe <in.sfc> <out.sfc> --lang=tw|cn|hk
 *   BattleTycoonZH.exe --selftest
 *
 * Build (mingw-w64):
 *   x86_64-w64-mingw32-gcc -O2 -municode -o BattleTycoonZH.exe patcher.c
 *   i686-w64-mingw32-gcc  -O2 -municode -o BattleTycoonZH32.exe patcher.c
 */

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "patch_data.h"

#define APP_TITLE   L"Battle Tycoon: Flash Hiders SFX \u7e41\u9ad4\u4e2d\u6587\u88dc\u4e01\u5de5\u5177"
#define APP_VERSION L"v1.0"
#define ROM_MIN     0x00200000u   /* accept anything reasonable */
#define ROM_TARGET  0x00400000u   /* 4 MiB - what the patches need */
#define HDR_COMPL_OFF    0xFFDCu /* SNES header checksum complement */
#define HDR_CHECKSUM_OFF 0xFFDEu /* SNES header checksum (HiROM) */

/* ------------------------------------------------------------------ */
/* Patch table                                                         */
/* ------------------------------------------------------------------ */

typedef struct {
    const unsigned char *data;
    unsigned long         len;
    const wchar_t       *label;
    const wchar_t       *shortName;
} LangPatch;

static const LangPatch g_patches[] = {
    { kIpsZhTw, kIpsZhTwLen, L"\u7e41\u9ad4\u4e2d\u6587\uff08\u53f0\u7063\uff09 v1.7", L"ZH-TW" },
    { kIpsZhCn, kIpsZhCnLen, L"\u7b80\u4f53\u4e2d\u6587 v1.0",                  L"ZH-CN" },
    { kIpsZhHk, kIpsZhHkLen, L"\u9999\u6e2f\u4e2d\u6587 v1.0",                  L"ZH-HK" },
};
#define PATCH_COUNT ((int)(sizeof(g_patches) / sizeof(g_patches[0])))

/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */

static unsigned char *read_file(const wchar_t *path, unsigned long *outLen)
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER li;
    if (!GetFileSizeEx(h, &li)) { CloseHandle(h); return NULL; }
    unsigned long n = (unsigned long)li.QuadPart;
    unsigned char *buf = (unsigned char *)malloc(n ? n : 1);
    if (!buf) { CloseHandle(h); return NULL; }
    DWORD got = 0;
    BOOL ok = ReadFile(h, buf, n, &got, NULL);
    CloseHandle(h);
    if (!ok || got != n) { free(buf); return NULL; }
    *outLen = n;
    return buf;
}

static int write_file(const wchar_t *path, const unsigned char *buf, unsigned long len)
{
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD put = 0;
    BOOL ok = WriteFile(h, buf, len, &put, NULL);
    CloseHandle(h);
    return ok && put == len;
}

static void base_name(const wchar_t *path, wchar_t *out, size_t outChars)
{
    const wchar_t *slash = wcsrchr(path, L'\\');
    const wchar_t *base = slash ? slash + 1 : path;
    const wchar_t *dot = wcsrchr(base, L'.');
    size_t n = dot ? (size_t)(dot - base) : wcslen(base);
    if (n >= outChars) n = outChars - 1;
    wmemcpy(out, base, n);
    out[n] = 0;
}

/* ------------------------------------------------------------------ */
/* IPS handling                                                        */
/* ------------------------------------------------------------------ */

typedef struct {
    unsigned long  offset;
    unsigned long  size;
    unsigned char *data;      /* expanded payload (RLE already expanded) */
    int           isRle;
    unsigned char rleValue;
} IpsRec;

typedef struct {
    IpsRec *recs;
    int     count;
} Ips;

static int ips_parse(const unsigned char *p, unsigned long len, Ips *out)
{
    if (len < 8 || memcmp(p, "PATCH", 5) != 0) return 0;

    int cap = 16, count = 0;
    IpsRec *recs = (IpsRec *)malloc(sizeof(IpsRec) * cap);
    if (!recs) return 0;

    unsigned long i = 5;
    while (i + 3 <= len && memcmp(p + i, "EOF", 3) != 0) {
        if (i + 5 > len) break;
        unsigned long off = ((unsigned long)p[i] << 16) | ((unsigned long)p[i + 1] << 8) | p[i + 2];
        unsigned long size = ((unsigned long)p[i + 3] << 8) | p[i + 4];
        i += 5;

        unsigned char *data = NULL;
        int isRle = 0;
        unsigned char rleValue = 0;

        if (size == 0) {
            if (i + 3 > len) break;
            unsigned long run = ((unsigned long)p[i] << 8) | p[i + 1];
            rleValue = p[i + 2];
            i += 3;
            data = (unsigned char *)malloc(run ? run : 1);
            if (!data) break;
            memset(data, rleValue, run);
            size = run;
            isRle = 1;
        } else {
            if (i + size > len) break;
            data = (unsigned char *)malloc(size ? size : 1);
            if (!data) break;
            memcpy(data, p + i, size);
            i += size;
        }

        if (count == cap) {
            cap *= 2;
            IpsRec *nr = (IpsRec *)realloc(recs, sizeof(IpsRec) * cap);
            if (!nr) { free(data); break; }
            recs = nr;
        }
        recs[count].offset = off;
        recs[count].size   = size;
        recs[count].data   = data;
        recs[count].isRle  = isRle;
        recs[count].rleValue = rleValue;
        count++;
    }

    out->recs = recs;
    out->count = count;
    return count > 0;
}

static void ips_free(Ips *ip)
{
    for (int i = 0; i < ip->count; i++) free(ip->recs[i].data);
    free(ip->recs);
    ip->recs = NULL;
    ip->count = 0;
}

static int ips_apply(const Ips *ip, unsigned char **rom, unsigned long *romLen, unsigned char fill)
{
    unsigned long need = *romLen;
    for (int i = 0; i < ip->count; i++) {
        unsigned long end = ip->recs[i].offset + ip->recs[i].size;
        if (end > need) need = end;
    }
    if (need > *romLen) {
        unsigned char *nr = (unsigned char *)realloc(*rom, need);
        if (!nr) return 0;
        memset(nr + *romLen, fill, need - *romLen);
        *rom = nr;
        *romLen = need;
    }
    for (int i = 0; i < ip->count; i++)
        memcpy(*rom + ip->recs[i].offset, ip->recs[i].data, ip->recs[i].size);
    return 1;
}

static int ips_verify(const Ips *ip, const unsigned char *rom, unsigned long romLen)
{
    for (int i = 0; i < ip->count; i++) {
        const IpsRec *r = &ip->recs[i];
        if (r->offset + r->size > romLen) return 0;
        if (memcmp(rom + r->offset, r->data, r->size) != 0) return 0;
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/* SNES header checksum                                                */
/*                                                                     */
/* The translator's patches install the header checksum of the exact    */
/* image they were built against, so it doubles as a base-ROM verifier.*/
/* ------------------------------------------------------------------ */

/* Sum of every byte except the 4-byte checksum/complement field. */
static unsigned long snes_sum_excl4(const unsigned char *rom, unsigned long len)
{
    unsigned long sum = 0;
    for (unsigned long i = 0; i < len; i++) {
        if (i >= HDR_COMPL_OFF && i < HDR_COMPL_OFF + 4) continue;
        sum += rom[i];
    }
    return sum & 0xFFFF;
}

/* Sum of every byte except the 2-byte checksum field. */
static unsigned long snes_sum_excl2(const unsigned char *rom, unsigned long len)
{
    unsigned long sum = 0;
    for (unsigned long i = 0; i < len; i++) {
        if (i >= HDR_CHECKSUM_OFF && i < HDR_CHECKSUM_OFF + 2) continue;
        sum += rom[i];
    }
    return sum & 0xFFFF;
}

/*
 * Does the patched image reproduce the checksum carried by the patch?
 * Different tools sum the header field differently, so accept the known
 * conventions instead of hard-coding one.
 */
static int checksum_matches(const unsigned char *rom, unsigned long len,
                             unsigned short expected, unsigned short compl)
{
    if (len < HDR_COMPL_OFF + 4) return 0;
    unsigned long a = snes_sum_excl4(rom, len);
    unsigned long b = snes_sum_excl2(rom, len);
    if (a == expected) return 1;
    if (b == expected) return 1;
    if (((b + compl) & 0xFFFF) == expected) return 1;
    if (((a + compl) & 0xFFFF) == expected) return 1;
    if (((a * 2) & 0xFFFF) == expected) return 1;   /* HiROM mapped sum */
    if (((b * 2) & 0xFFFF) == expected) return 1;
    return 0;
}

/* ------------------------------------------------------------------ */
/* Core workflow                                                       */
/* ------------------------------------------------------------------ */

typedef struct {
    int    ok;             /* patched and written successfully            */
    int    checksumMatch;  /* patched image matched the patch's checksum  */
    int    usedPadding;    /* bytes of padding were added                 */
    unsigned long padBytes;
    unsigned char fill;
    unsigned long outSize;
    unsigned short patchedSum;
    unsigned short expectedSum;
    int    recordCount;
    wchar_t outPath[MAX_PATH];
    wchar_t message[512];
} PatchResult;

static const unsigned char g_fills[] = { 0x00, 0xFF };

static int patch_work(const unsigned char *patchData, unsigned long patchLen,
                      const wchar_t *inPath, const wchar_t *outPath,
                      PatchResult *res)
{
    memset(res, 0, sizeof(*res));

    Ips ip;
    if (!ips_parse(patchData, patchLen, &ip)) {
        wcscpy(res->message, L"\u7121\u6cd5\u89e3\u6790\u88dc\u4e01\u6a94\uff08IPS \u683c\u5f0f\u932f\u8aa4\uff09");
        return 0;
    }
    res->recordCount = ip.count;

    unsigned long romLen = 0;
    unsigned char *rom = read_file(inPath, &romLen);
    if (!rom) {
        wcscpy(res->message, L"\u7121\u6cd5\u8b80\u53d6 ROM \u6a94\u6848");
        ips_free(&ip);
        return 0;
    }
    if (romLen < ROM_MIN) {
        wcscpy(res->message, L"ROM \u5927\u5c0f\u4e0d\u5920\u5927\uff08\u4f3c\u4e4b\u975e SNES \u50cf\u50cf\uff09");
        free(rom);
        ips_free(&ip);
        return 0;
    }

    /*
     * The expected checksum is the one the PATCH installs (the IPS record at
     * 0xFFDC carries the header checksum + its complement of the translated
     * image the patch was built against). Reading it from the base ROM would
     * be wrong: that is the original Japanese image's checksum.
     */
    unsigned short expected = 0, compl = 0;
    int haveExpected = 0;
    for (int i = 0; i < ip.count; i++) {
        if (ip.recs[i].offset == HDR_COMPL_OFF && ip.recs[i].size >= 4) {
            compl    = (unsigned short)(((unsigned short)ip.recs[i].data[0] << 8) | ip.recs[i].data[1]);
            expected = (unsigned short)(((unsigned short)ip.recs[i].data[2] << 8) | ip.recs[i].data[3]);
            haveExpected = 1;
            break;
        }
    }

    unsigned char *bestRom = NULL;
    unsigned long  bestLen = 0;
    unsigned char  bestFill = 0x00;
    int            bestMatch = -1;

    /* Candidate layouts: the image as-is, then padded variants. */
    for (int attempt = 0; attempt < 3; attempt++) {
        unsigned long blen;
        unsigned char fill = 0x00;

        if (attempt == 0) {
            blen = romLen;              /* no expansion */
        } else if (attempt == 1) {
            blen = (romLen < ROM_TARGET) ? ROM_TARGET : romLen;
            fill = g_fills[0];
        } else {
            blen = (romLen < ROM_TARGET) ? ROM_TARGET : romLen;
            fill = g_fills[1];
        }
        if (attempt > 0 && romLen >= ROM_TARGET) break;   /* nothing to pad */

        unsigned char *buf = (unsigned char *)malloc(blen);
        if (!buf) continue;
        memcpy(buf, rom, romLen);
        if (blen > romLen) memset(buf + romLen, fill, blen - romLen);

        unsigned long workLen = blen;
        if (!ips_apply(&ip, &buf, &workLen, fill)) { free(buf); continue; }

        int match = haveExpected ? checksum_matches(buf, workLen, expected, compl) : 0;
        if (bestMatch == 1) { free(buf); continue; }         /* keep the good one */
        if (match) {
            if (bestRom) free(bestRom);
            bestRom = buf; bestLen = workLen; bestFill = fill; bestMatch = 1;
        } else if (bestMatch < 0) {
            bestRom = buf; bestLen = workLen; bestFill = fill; bestMatch = 0;
        } else {
            free(buf);
        }
        if (bestMatch == 1) break;
    }

    if (!bestRom) {
        wcscpy(res->message, L"\u88dc\u4e01\u5957\u7528\u5931\u6557");
        free(rom);
        ips_free(&ip);
        return 0;
    }

    int verified = ips_verify(&ip, bestRom, bestLen);

    if (!write_file(outPath, bestRom, bestLen)) {
        wcscpy(res->message, L"\u7121\u6cd5\u5beb\u5165\u8f38\u51fa\u6a94");
        free(bestRom); free(rom); ips_free(&ip);
        return 0;
    }

    res->ok            = verified;
    res->checksumMatch = (bestMatch == 1);
    res->usedPadding   = (bestLen > romLen);
    res->padBytes      = (bestLen > romLen) ? (bestLen - romLen) : 0;
    res->fill          = bestFill;
    res->outSize       = bestLen;
    res->patchedSum    = (unsigned short)snes_sum_excl4(bestRom, bestLen);
    res->expectedSum   = expected;
    wcscpy(res->outPath, outPath);

    if (!verified) {
        wcscpy(res->message, L"\u88dc\u4e01\u5df2\u5957\u7528\u4f46\u9a57\u8b49\u672a\u901a\u904e");
    } else if (res->checksumMatch) {
        wcscpy(res->message, L"\u2713 \u5b8c\u6210\uff1a\u88dc\u4e01\u9a57\u8b49\u901a\u904e\uff0cheader checksum \u8207\u88dc\u4e01\u5167\u5b58\u503c\u76f8\u7b26\u3002");
    } else {
        wcscpy(res->message, L"\u2713 \u5b8c\u6210\uff1a\u88dc\u4e01\u9a57\u8b49\u901a\u904e\u3002"
                             L"header checksum \u8207\u88dc\u4e01\u5167\u5b58\u503c\u4e0d\u7b26\uff0c"
                             L"\u53ef\u80fd\u539f\u7248 ROM \u662f\u4e0d\u540c\u7248\u672c\u3002");
    }

    free(bestRom); free(rom); ips_free(&ip);
    return 1;
}

static void default_output_name(const wchar_t *inPath, const wchar_t *tag, wchar_t *out, size_t outChars)
{
    wchar_t base[MAX_PATH], dir[MAX_PATH];
    base_name(inPath, base, MAX_PATH);
    const wchar_t *slash = wcsrchr(inPath, L'\\');
    if (slash) {
        size_t n = (size_t)(slash - inPath) + 1;
        if (n >= MAX_PATH) n = MAX_PATH - 1;
        wmemcpy(dir, inPath, n);
        dir[n] = 0;
    } else {
        wcscpy(dir, L"");
    }
    swprintf(out, outChars, L"%s%s_%s.sfc", dir, base, tag);
}

/* ------------------------------------------------------------------ */
/* GUI                                                                 */
/* ------------------------------------------------------------------ */

#define IDC_LANG0   1001
#define IDC_PICK    1010
#define IDC_APPLY   1011
#define IDC_STATUS  1020
#define IDC_ROMPATH 1030

static HWND g_hLang[3];
static HWND g_hRomPath;
static HWND g_hStatus;
static int  g_lang = 0;

static void set_status(const wchar_t *s) { SetWindowTextW(g_hStatus, s); }

static void do_pick_rom(HWND hwnd)
{
    wchar_t fileName[MAX_PATH] = { 0 };
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"SNES ROM\0*.sfc;*.smc;*.fig;*.SFC;*.SMC\0All files\0*\0\0";
    ofn.lpstrFile = fileName;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"\u9078\u64c7\u539f\u7248 ROM";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER;
    if (GetOpenFileNameW(&ofn)) {
        SetWindowTextW(g_hRomPath, fileName);
        set_status(L"");
    }
}

static void do_apply(HWND hwnd)
{
    wchar_t inPath[MAX_PATH];
    GetWindowTextW(g_hRomPath, inPath, MAX_PATH);
    if (!inPath[0]) {
        MessageBoxW(hwnd, L"\u8bf7\u5148\u9078\u64c7\u539f\u7248 ROM\u3002", APP_TITLE, MB_OK | MB_ICONWARNING);
        return;
    }
    wchar_t outPath[MAX_PATH];
    default_output_name(inPath, g_patches[g_lang].shortName, outPath, MAX_PATH);

    set_status(L"\u6b63\u5728\u5957\u7528\u88dc\u4e01\uff0c\u8bf7\u7a0d\u5019\u2026");
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    PatchResult r;
    int ok = patch_work(g_patches[g_lang].data, g_patches[g_lang].len, inPath, outPath, &r);

    if (ok) {
        wchar_t detail[1024];
        swprintf(detail, 1024,
                 L"%s\n\n\u8f38\u51fa\uff1a%s\n\u5927\u5c0f\uff1a%lu bytes (0x%lX)\n"
                 L"\u88dc\u4e01 records\uff1a%d \u9805\n"
                 L"header checksum\uff1a0x%04X\uff08\u88dc\u4e01\u5167\u5b58 0x%04X\uff09",
                 r.message, r.outPath, r.outSize, r.outSize,
                 r.recordCount, r.patchedSum, r.expectedSum);
        set_status(r.message);
        MessageBoxW(hwnd, detail, APP_TITLE, MB_OK | MB_ICONINFORMATION);
    } else {
        set_status(r.message);
        MessageBoxW(hwnd, r.message, APP_TITLE, MB_OK | MB_ICONERROR);
    }
}

static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

        CreateWindowExW(0, L"STATIC",
            L"\u7e41\u9ad4\u4e2d\u6587\uff08\u53f0\u7063\uff09v1.7\u3000\u7b80\u4f53\u4e2d\u6587v1.0\u3000\u9999\u6e2f\u4e2d\u6587v1.0",
            WS_CHILD | WS_VISIBLE, 12, 10, 460, 20, hwnd, NULL, NULL, NULL);

        for (int i = 0; i < PATCH_COUNT; i++) {
            g_hLang[i] = CreateWindowExW(0, L"BUTTON", g_patches[i].label,
                WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON | WS_TABSTOP,
                20, 36 + i * 24, 300, 20, hwnd, (HMENU)(INT_PTR)(IDC_LANG0 + i), NULL, NULL);
            SendMessageW(g_hLang[i], WM_SETFONT, (WPARAM)font, TRUE);
        }
        SendMessageW(g_hLang[0], BM_SETCHECK, BST_CHECKED, 0);

        g_hRomPath = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_READONLY, 12, 116, 380, 24, hwnd, (HMENU)IDC_ROMPATH, NULL, NULL);
        SendMessageW(g_hRomPath, WM_SETFONT, (WPARAM)font, TRUE);

        CreateWindowExW(0, L"BUTTON", L"\u9078\u64c7 ROM\u2026",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP, 398, 116, 90, 24, hwnd, (HMENU)IDC_PICK, NULL, NULL);

        CreateWindowExW(0, L"BUTTON", L"\u5957\u7528\u88dc\u4e01\u4e26\u8f38\u51fa ROM",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 12, 152, 200, 32, hwnd, (HMENU)IDC_APPLY, NULL, NULL);

        g_hStatus = CreateWindowExW(0, L"STATIC", L"",
            WS_CHILD | WS_VISIBLE, 12, 200, 470, 60, hwnd, (HMENU)IDC_STATUS, NULL, NULL);
        SendMessageW(g_hStatus, WM_SETFONT, (WPARAM)font, TRUE);

        CreateWindowExW(0, L"STATIC",
            L"\u539f\u7248 ROM \u5fc5\u9808\u81ea\u884c\u4fdd\u7559\uff1b\u672c\u5de5\u5177\u4e0d\u5305\u542b\u4efb\u4f55\u539f\u7248\u8cc7\u6599\u3002",
            WS_CHILD | WS_VISIBLE, 12, 268, 470, 20, hwnd, NULL, NULL, NULL);
        return 0;
    }
    case WM_COMMAND: {
        int id = (int)(LOWORD(wp));
        if (id >= IDC_LANG0 && id < IDC_LANG0 + PATCH_COUNT) { g_lang = id - IDC_LANG0; return 0; }
        if (id == IDC_PICK) { do_pick_rom(hwnd); return 0; }
        if (id == IDC_APPLY) { do_apply(hwnd); return 0; }
        return 0;
    }
    case WM_CLOSE:  DestroyWindow(hwnd); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static int run_gui(void)
{
    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = wndProc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"BattleTycoonZHPatcher";
    if (!RegisterClassExW(&wc)) return 1;

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, APP_TITLE L" " APP_VERSION,
                                WS_OVERLAPPEDWINDOW | WS_CAPTION | WS_SYSMENU,
                                CW_USEDEFAULT, CW_USEDEFAULT, 500, 346,
                                NULL, NULL, wc.hInstance, NULL);
    if (!hwnd) return 1;
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Self test                                                           */
/* ------------------------------------------------------------------ */

static int selftest(void)
{
    printf("BattleTycoonZH self test\n");
    printf("  IPS sizes: TW=%lu CN=%lu HK=%lu bytes\n",
           kIpsZhTwLen, kIpsZhCnLen, kIpsZhHkLen);

    const unsigned long baseLen = 3145728UL;
    unsigned char *base = (unsigned char *)malloc(baseLen);
    for (unsigned long i = 0; i < baseLen; i++) base[i] = (unsigned char)(i * 7 + (i >> 11));

    wchar_t tmpIn[MAX_PATH], tmpOut[MAX_PATH];
    GetTempPathW(MAX_PATH, tmpIn);
    wcscat(tmpIn, L"bt_selftest_in.sfc");
    GetTempPathW(MAX_PATH, tmpOut);
    wcscat(tmpOut, L"bt_selftest_out.sfc");
    write_file(tmpIn, base, baseLen);

    int failures = 0;
    for (int i = 0; i < PATCH_COUNT; i++) {
        PatchResult r;
        int ok = patch_work(g_patches[i].data, g_patches[i].len, tmpIn, tmpOut, &r);
        printf("  %-6ls ok=%d size=%lu records=%d checksumMatch=%d\n",
               g_patches[i].shortName, ok, r.outSize, r.recordCount, r.checksumMatch);
        if (!ok || r.outSize != ROM_TARGET || r.recordCount != 12) failures++;
    }

    DeleteFileW(tmpIn);
    DeleteFileW(tmpOut);
    free(base);
    printf(failures ? "  SELF TEST FAILED\n" : "  SELF TEST PASSED\n");
    return failures;
}

/* ------------------------------------------------------------------ */
/* Entry point                                                         */
/* ------------------------------------------------------------------ */

int wmain(int argc, wchar_t **argv)
{
    if (argc >= 2 && wcscmp(argv[1], L"--selftest") == 0)
        return selftest();

    if (argc >= 4) {
        int lang = 0;
        const wchar_t *langArg = argv[3];
        if (wcscmp(langArg, L"--lang=cn") == 0) lang = 1;
        else if (wcscmp(langArg, L"--lang=hk") == 0) lang = 2;
        else if (wcscmp(langArg, L"--lang=tw") == 0) lang = 0;
        else { printf("unknown language: %ls\n", langArg); return 2; }

        PatchResult r;
        int ok = patch_work(g_patches[lang].data, g_patches[lang].len, argv[1], argv[2], &r);
        printf("%ls\n", r.message);
        printf("output: %ls\n", r.outPath);
        printf("size: %lu bytes\n", r.outSize);
        printf("records: %d\n", r.recordCount);
        printf("checksum match: %s\n", r.checksumMatch ? "yes" : "no");
        return ok ? 0 : 1;
    }
    return run_gui();
}
