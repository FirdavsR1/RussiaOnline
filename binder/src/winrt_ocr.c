#include "app.h"
#include <inspectable.h>
#include <asyncinfo.h>
#include <roapi.h>
#include <winstring.h>
#include <windows.storage.streams.h>

/* A tiny raw-WinRT bridge for Windows.Media.Ocr.  It is loaded dynamically:
   Windows 7 simply reports OCR as unavailable and the caller uses its
   built-in digit recognizer.  No C++/WinRT runtime or app package is needed. */

#ifndef RO_INIT_MULTITHREADED
#define RO_INIT_MULTITHREADED 1
#endif

typedef HRESULT (WINAPI *pfn_RoInitialize)(int);
typedef void (WINAPI *pfn_RoUninitialize)(void);
typedef HRESULT (WINAPI *pfn_RoGetActivationFactory)(HSTRING, REFIID, void **);
typedef HRESULT (WINAPI *pfn_WindowsCreateString)(LPCWSTR, UINT32, HSTRING *);
typedef HRESULT (WINAPI *pfn_WindowsDeleteString)(HSTRING);
typedef PCWSTR (WINAPI *pfn_WindowsGetStringRawBuffer)(HSTRING, UINT32 *);

static HMODULE g_winrtLib;
static HMODULE g_stringLib;
static pfn_RoInitialize pRoInitialize;
static pfn_RoUninitialize pRoUninitialize;
static pfn_RoGetActivationFactory pRoGetActivationFactory;
static pfn_WindowsCreateString pWindowsCreateString;
static pfn_WindowsDeleteString pWindowsDeleteString;
static pfn_WindowsGetStringRawBuffer pWindowsGetStringRawBuffer;
static int g_winrtTried;
static int g_winrtAvailable;
static int g_engineTried;
static int g_engineAvailable;
static INIT_ONCE g_ocrLockOnce = INIT_ONCE_STATIC_INIT;
static CRITICAL_SECTION g_ocrLock;

static BOOL CALLBACK init_ocr_lock(PINIT_ONCE once, PVOID param, PVOID *context) {
    (void)once;
    (void)param;
    (void)context;
    InitializeCriticalSection(&g_ocrLock);
    return TRUE;
}

static void lock_ocr(void) {
    InitOnceExecuteOnce(&g_ocrLockOnce, init_ocr_lock, NULL, NULL);
    EnterCriticalSection(&g_ocrLock);
}

static void unlock_ocr(void) {
    LeaveCriticalSection(&g_ocrLock);
}

/* ---- minimal ABI declarations (Windows SDK winmd vtable order) ---- */
typedef struct ISoftwareBitmap ISoftwareBitmap;
typedef struct ISoftwareBitmapFactory ISoftwareBitmapFactory;
typedef struct IOcrEngine IOcrEngine;
typedef struct IOcrEngineStatics IOcrEngineStatics;
typedef struct ILanguageFactory ILanguageFactory;
typedef struct IOcrResult IOcrResult;
typedef struct IOcrAsyncOperation IOcrAsyncOperation;

typedef struct ISoftwareBitmapVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ISoftwareBitmap *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(ISoftwareBitmap *);
    ULONG (STDMETHODCALLTYPE *Release)(ISoftwareBitmap *);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ISoftwareBitmap *, ULONG *, IID **);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ISoftwareBitmap *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ISoftwareBitmap *, TrustLevel *);
    HRESULT (STDMETHODCALLTYPE *get_BitmapPixelFormat)(ISoftwareBitmap *, int *);
    HRESULT (STDMETHODCALLTYPE *get_BitmapAlphaMode)(ISoftwareBitmap *, int *);
    HRESULT (STDMETHODCALLTYPE *get_PixelWidth)(ISoftwareBitmap *, INT32 *);
    HRESULT (STDMETHODCALLTYPE *get_PixelHeight)(ISoftwareBitmap *, INT32 *);
    HRESULT (STDMETHODCALLTYPE *get_IsReadOnly)(ISoftwareBitmap *, boolean *);
    HRESULT (STDMETHODCALLTYPE *put_DpiX)(ISoftwareBitmap *, double);
    HRESULT (STDMETHODCALLTYPE *get_DpiX)(ISoftwareBitmap *, double *);
    HRESULT (STDMETHODCALLTYPE *put_DpiY)(ISoftwareBitmap *, double);
    HRESULT (STDMETHODCALLTYPE *get_DpiY)(ISoftwareBitmap *, double *);
    HRESULT (STDMETHODCALLTYPE *LockBuffer)(ISoftwareBitmap *, int, void **);
    HRESULT (STDMETHODCALLTYPE *CopyTo)(ISoftwareBitmap *, ISoftwareBitmap *);
    HRESULT (STDMETHODCALLTYPE *CopyFromBuffer)(ISoftwareBitmap *, void *);
    HRESULT (STDMETHODCALLTYPE *CopyToBuffer)(ISoftwareBitmap *, void *);
    HRESULT (STDMETHODCALLTYPE *GetReadOnlyView)(ISoftwareBitmap *, ISoftwareBitmap **);
} ISoftwareBitmapVtbl;
struct ISoftwareBitmap { const ISoftwareBitmapVtbl *lpVtbl; };

typedef struct ISoftwareBitmapFactoryVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ISoftwareBitmapFactory *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(ISoftwareBitmapFactory *);
    ULONG (STDMETHODCALLTYPE *Release)(ISoftwareBitmapFactory *);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ISoftwareBitmapFactory *, ULONG *, IID **);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ISoftwareBitmapFactory *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ISoftwareBitmapFactory *, TrustLevel *);
    HRESULT (STDMETHODCALLTYPE *Create)(ISoftwareBitmapFactory *, int, INT32, INT32, ISoftwareBitmap **);
    HRESULT (STDMETHODCALLTYPE *CreateWithAlpha)(ISoftwareBitmapFactory *, int, INT32, INT32, int, ISoftwareBitmap **);
} ISoftwareBitmapFactoryVtbl;
struct ISoftwareBitmapFactory { const ISoftwareBitmapFactoryVtbl *lpVtbl; };

typedef struct IOcrEngineVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IOcrEngine *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(IOcrEngine *);
    ULONG (STDMETHODCALLTYPE *Release)(IOcrEngine *);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IOcrEngine *, ULONG *, IID **);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IOcrEngine *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IOcrEngine *, TrustLevel *);
    HRESULT (STDMETHODCALLTYPE *RecognizeAsync)(IOcrEngine *, ISoftwareBitmap *, IOcrAsyncOperation **);
    HRESULT (STDMETHODCALLTYPE *get_RecognizerLanguage)(IOcrEngine *, void **);
} IOcrEngineVtbl;
struct IOcrEngine { const IOcrEngineVtbl *lpVtbl; };

typedef struct IOcrEngineStaticsVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IOcrEngineStatics *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(IOcrEngineStatics *);
    ULONG (STDMETHODCALLTYPE *Release)(IOcrEngineStatics *);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IOcrEngineStatics *, ULONG *, IID **);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IOcrEngineStatics *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IOcrEngineStatics *, TrustLevel *);
    HRESULT (STDMETHODCALLTYPE *get_MaxImageDimension)(IOcrEngineStatics *, UINT32 *);
    HRESULT (STDMETHODCALLTYPE *get_AvailableRecognizerLanguages)(IOcrEngineStatics *, void **);
    HRESULT (STDMETHODCALLTYPE *IsLanguageSupported)(IOcrEngineStatics *, void *, boolean *);
    HRESULT (STDMETHODCALLTYPE *TryCreateFromLanguage)(IOcrEngineStatics *, void *, IOcrEngine **);
    HRESULT (STDMETHODCALLTYPE *TryCreateFromUserProfileLanguages)(IOcrEngineStatics *, IOcrEngine **);
} IOcrEngineStaticsVtbl;
struct IOcrEngineStatics { const IOcrEngineStaticsVtbl *lpVtbl; };

typedef struct ILanguageFactoryVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ILanguageFactory *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(ILanguageFactory *);
    ULONG (STDMETHODCALLTYPE *Release)(ILanguageFactory *);
    HRESULT (STDMETHODCALLTYPE *GetIids)(ILanguageFactory *, ULONG *, IID **);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(ILanguageFactory *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(ILanguageFactory *, TrustLevel *);
    HRESULT (STDMETHODCALLTYPE *CreateLanguage)(ILanguageFactory *, HSTRING, void **);
} ILanguageFactoryVtbl;
struct ILanguageFactory { const ILanguageFactoryVtbl *lpVtbl; };

typedef struct IOcrResultVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IOcrResult *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(IOcrResult *);
    ULONG (STDMETHODCALLTYPE *Release)(IOcrResult *);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IOcrResult *, ULONG *, IID **);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IOcrResult *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IOcrResult *, TrustLevel *);
    HRESULT (STDMETHODCALLTYPE *get_Lines)(IOcrResult *, void **);
    HRESULT (STDMETHODCALLTYPE *get_TextAngle)(IOcrResult *, void **);
    HRESULT (STDMETHODCALLTYPE *get_Text)(IOcrResult *, HSTRING *);
} IOcrResultVtbl;
struct IOcrResult { const IOcrResultVtbl *lpVtbl; };

typedef struct IOcrAsyncOperationVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IOcrAsyncOperation *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(IOcrAsyncOperation *);
    ULONG (STDMETHODCALLTYPE *Release)(IOcrAsyncOperation *);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IOcrAsyncOperation *, ULONG *, IID **);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IOcrAsyncOperation *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IOcrAsyncOperation *, TrustLevel *);
    HRESULT (STDMETHODCALLTYPE *put_Completed)(IOcrAsyncOperation *, void *);
    HRESULT (STDMETHODCALLTYPE *get_Completed)(IOcrAsyncOperation *, void **);
    HRESULT (STDMETHODCALLTYPE *GetResults)(IOcrAsyncOperation *, IOcrResult **);
} IOcrAsyncOperationVtbl;
struct IOcrAsyncOperation { const IOcrAsyncOperationVtbl *lpVtbl; };

typedef struct IBufferByteAccess IBufferByteAccess;
typedef struct IBufferByteAccessVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IBufferByteAccess *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(IBufferByteAccess *);
    ULONG (STDMETHODCALLTYPE *Release)(IBufferByteAccess *);
    HRESULT (STDMETHODCALLTYPE *Buffer)(IBufferByteAccess *, BYTE **);
} IBufferByteAccessVtbl;
struct IBufferByteAccess { const IBufferByteAccessVtbl *lpVtbl; };

static const GUID IID_IAsyncInfo_local = {0x00000036,0x0000,0x0000,{0xc0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
static const GUID IID_IBufferFactory_local = {0x71af914d,0xc10f,0x484b,{0xbc,0x50,0x14,0xbc,0x62,0x3b,0x3a,0x27}};
static const GUID IID_ISoftwareBitmapFactory_local = {0xc99feb69,0x2d62,0x4d47,{0xa6,0xb3,0x4f,0xdb,0x6a,0x07,0xfd,0xf8}};
static const GUID IID_IOcrEngineStatics_local = {0x5bffa85a,0x3384,0x3540,{0x99,0x40,0x69,0x91,0x20,0xd4,0x28,0xa8}};
static const GUID IID_ILanguageFactory_local = {0x9b0252ac,0x0c27,0x44f8,{0xb7,0x92,0x97,0x93,0xfb,0x66,0xc6,0x3e}};
static const GUID IID_IBufferByteAccess_local = {0x905a0fef,0xbc53,0x11df,{0x8c,0x49,0x00,0x1e,0x4f,0xc6,0x86,0xda}};

static int load_winrt(void) {
    if (g_winrtTried) return g_winrtAvailable;
    g_winrtTried = 1;
    g_winrtLib = LoadLibraryW(L"combase.dll");
    if (!g_winrtLib) g_winrtLib = LoadLibraryW(L"api-ms-win-core-winrt-l1-1-0.dll");
    if (!g_winrtLib) return 0;
    g_stringLib = LoadLibraryW(L"api-ms-win-core-winrt-string-l1-1-0.dll");
    pRoInitialize = (pfn_RoInitialize)GetProcAddress(g_winrtLib, "RoInitialize");
    pRoUninitialize = (pfn_RoUninitialize)GetProcAddress(g_winrtLib, "RoUninitialize");
    pRoGetActivationFactory = (pfn_RoGetActivationFactory)GetProcAddress(g_winrtLib, "RoGetActivationFactory");
    pWindowsCreateString = (pfn_WindowsCreateString)GetProcAddress(g_winrtLib, "WindowsCreateString");
    pWindowsDeleteString = (pfn_WindowsDeleteString)GetProcAddress(g_winrtLib, "WindowsDeleteString");
    pWindowsGetStringRawBuffer = (pfn_WindowsGetStringRawBuffer)GetProcAddress(g_winrtLib, "WindowsGetStringRawBuffer");
    if (g_stringLib) {
        if (!pWindowsCreateString) pWindowsCreateString = (pfn_WindowsCreateString)GetProcAddress(g_stringLib, "WindowsCreateString");
        if (!pWindowsDeleteString) pWindowsDeleteString = (pfn_WindowsDeleteString)GetProcAddress(g_stringLib, "WindowsDeleteString");
        if (!pWindowsGetStringRawBuffer) pWindowsGetStringRawBuffer = (pfn_WindowsGetStringRawBuffer)GetProcAddress(g_stringLib, "WindowsGetStringRawBuffer");
    }
    g_winrtAvailable = pRoInitialize && pRoUninitialize && pRoGetActivationFactory
        && pWindowsCreateString && pWindowsDeleteString && pWindowsGetStringRawBuffer;
    return g_winrtAvailable;
}

static HSTRING make_hstring(const wchar_t *text) {
    HSTRING value = NULL;
    UINT32 len = (UINT32)wcslen(text);
    if (FAILED(pWindowsCreateString(text, len, &value))) return NULL;
    return value;
}

static int create_buffer(const unsigned char *data, UINT32 bytes, void **buffer_out) {
    __x_ABI_CWindows_CStorage_CStreams_CIBufferFactory *factory = NULL;
    __x_ABI_CWindows_CStorage_CStreams_CIBuffer *buffer = NULL;
    IBufferByteAccess *access = NULL;
    HSTRING cls = make_hstring(L"Windows.Storage.Streams.Buffer");
    HRESULT hr;
    BYTE *dst = NULL;
    int ok = 0;
    *buffer_out = NULL;
    if (!cls) return 0;
    hr = pRoGetActivationFactory(cls, &IID_IBufferFactory_local, (void **)&factory);
    pWindowsDeleteString(cls);
    if (FAILED(hr) || !factory) return 0;
    hr = factory->lpVtbl->Create(factory, bytes, &buffer);
    if (SUCCEEDED(hr) && buffer) {
        buffer->lpVtbl->put_Length(buffer, bytes);
        if (SUCCEEDED(buffer->lpVtbl->QueryInterface(buffer, &IID_IBufferByteAccess_local, (void **)&access)) && access) {
            if (SUCCEEDED(access->lpVtbl->Buffer(access, &dst)) && dst) {
                memcpy(dst, data, bytes);
                ok = 1;
            }
            access->lpVtbl->Release(access);
        }
    }
    if (buffer) {
        if (ok) {
            *buffer_out = buffer;
            buffer->lpVtbl->AddRef(buffer);
        }
        buffer->lpVtbl->Release(buffer);
    }
    factory->lpVtbl->Release(factory);
    return ok;
}

static int try_ocr_language(IOcrEngineStatics *statics, IOcrEngine **engine, const wchar_t *tag_text) {
    ILanguageFactory *language_factory = NULL;
    void *language = NULL;
    HSTRING cls = make_hstring(L"Windows.Globalization.Language");
    HSTRING tag;
    HRESULT hr;
    if (!cls) return 0;
    hr = pRoGetActivationFactory(cls, &IID_ILanguageFactory_local, (void **)&language_factory);
    pWindowsDeleteString(cls);
    if (FAILED(hr) || !language_factory) return 0;
    tag = make_hstring(tag_text);
    if (tag) {
        hr = language_factory->lpVtbl->CreateLanguage(language_factory, tag, &language);
        pWindowsDeleteString(tag);
    }
    if (SUCCEEDED(hr) && language) {
        hr = statics->lpVtbl->TryCreateFromLanguage(statics, language, engine);
    }
    if (language) ((IUnknown *)language)->lpVtbl->Release((IUnknown *)language);
    language_factory->lpVtbl->Release(language_factory);
    return SUCCEEDED(hr) && *engine != NULL;
}

static int create_ocr_engine(IOcrEngineStatics *statics, IOcrEngine **engine) {
    HRESULT hr;
    *engine = NULL;
    /* Игровой раздел «Обращения» русский. На английской Windows язык
       профиля давал английский OCR, который не видел кириллицу, поэтому
       сначала явно запрашиваем русский распознаватель. Если его нет,
       сохраняем прежние варианты. Для Static ID цифры работают в любом
       из этих языков. */
    if (try_ocr_language(statics, engine, L"ru-RU")) return 1;
    hr = statics->lpVtbl->TryCreateFromUserProfileLanguages(statics, engine);
    if (SUCCEEDED(hr) && *engine) return 1;
    if (*engine) {
        (*engine)->lpVtbl->Release(*engine);
        *engine = NULL;
    }
    return try_ocr_language(statics, engine, L"en-US");
}

int winrt_ocr_is_available(void) {
    int available;
    lock_ocr();
    available = load_winrt();
    unlock_ocr();
    return available;
}

static int ocr_engine_available_locked(void) {
    HRESULT init_hr;
    HSTRING cls = NULL;
    IOcrEngineStatics *statics = NULL;
    IOcrEngine *engine = NULL;
    int initialized = 0;
    int ok = 0;
    if (g_engineTried) return g_engineAvailable;
    g_engineTried = 1;
    if (!load_winrt()) return 0;
    init_hr = pRoInitialize(RO_INIT_MULTITHREADED);
    if (SUCCEEDED(init_hr)) initialized = 1;
    else if (init_hr != (HRESULT)0x80010106L) return 0;
    cls = make_hstring(L"Windows.Media.Ocr.OcrEngine");
    if (cls) {
        HRESULT hr = pRoGetActivationFactory(cls, &IID_IOcrEngineStatics_local, (void **)&statics);
        pWindowsDeleteString(cls);
        if (SUCCEEDED(hr) && statics && create_ocr_engine(statics, &engine)) ok = 1;
    }
    if (engine) engine->lpVtbl->Release(engine);
    if (statics) statics->lpVtbl->Release(statics);
    if (initialized) pRoUninitialize();
    g_engineAvailable = ok;
    return ok;
}

int winrt_ocr_engine_available(void) {
    int available;
    lock_ocr();
    available = ocr_engine_available_locked();
    unlock_ocr();
    return available;
}

static int recognize_bgra_locked(const unsigned char *bgra, int width, int height, wchar_t *out, int out_cap) {
    HRESULT hr;
    HRESULT init_hr;
    int initialized = 0;
    HSTRING cls = NULL;
    IOcrEngineStatics *statics = NULL;
    IOcrEngine *engine = NULL;
    ISoftwareBitmapFactory *bitmap_factory = NULL;
    ISoftwareBitmap *bitmap = NULL;
    IOcrAsyncOperation *operation = NULL;
    IAsyncInfo *info = NULL;
    IOcrResult *result = NULL;
    void *buffer = NULL;
    HSTRING text_h = NULL;
    PCWSTR text_w = NULL;
    UINT32 text_len = 0;
    int ok = 0;
    int waited = 0;

    if (out_cap > 0) out[0] = 0;
    if (!bgra || width <= 0 || height <= 0 || !load_winrt()) return 0;
    init_hr = pRoInitialize(RO_INIT_MULTITHREADED);
    if (SUCCEEDED(init_hr)) initialized = 1;
    else if (init_hr != (HRESULT)0x80010106L /* RPC_E_CHANGED_MODE */) return 0;

    cls = make_hstring(L"Windows.Media.Ocr.OcrEngine");
    if (!cls) goto cleanup;
    hr = pRoGetActivationFactory(cls, &IID_IOcrEngineStatics_local, (void **)&statics);
    pWindowsDeleteString(cls);
    cls = NULL;
    if (FAILED(hr) || !statics) goto cleanup;
    if (!create_ocr_engine(statics, &engine)) goto cleanup;

    cls = make_hstring(L"Windows.Graphics.Imaging.SoftwareBitmap");
    if (!cls) goto cleanup;
    hr = pRoGetActivationFactory(cls, &IID_ISoftwareBitmapFactory_local, (void **)&bitmap_factory);
    pWindowsDeleteString(cls);
    cls = NULL;
    if (FAILED(hr) || !bitmap_factory) goto cleanup;
    if (!create_buffer(bgra, (UINT32)width * (UINT32)height * 4u, &buffer)) goto cleanup;
    /* BitmapPixelFormat::Bgra8 = 87, BitmapAlphaMode::Premultiplied = 0. */
    hr = bitmap_factory->lpVtbl->CreateWithAlpha(bitmap_factory, 87, width, height, 0, &bitmap);
    if (FAILED(hr) || !bitmap) goto cleanup;
    hr = bitmap->lpVtbl->CopyFromBuffer(bitmap, buffer);
    if (FAILED(hr)) goto cleanup;
    hr = engine->lpVtbl->RecognizeAsync(engine, bitmap, &operation);
    if (FAILED(hr) || !operation) goto cleanup;
    hr = operation->lpVtbl->QueryInterface(operation, &IID_IAsyncInfo_local, (void **)&info);
    if (FAILED(hr) || !info) goto cleanup;
    while (waited < 4000) {
        AsyncStatus status = Started;
        if (FAILED(info->lpVtbl->get_Status(info, &status))) goto cleanup;
        if (status == Completed) break;
        if (status == Canceled || status == Error) goto cleanup;
        Sleep(10);
        waited += 10;
    }
    if (waited >= 4000) {
        info->lpVtbl->Cancel(info);
        goto cleanup;
    }
    hr = operation->lpVtbl->GetResults(operation, &result);
    if (FAILED(hr) || !result) goto cleanup;
    hr = result->lpVtbl->get_Text(result, &text_h);
    if (FAILED(hr) || !text_h) goto cleanup;
    text_w = pWindowsGetStringRawBuffer(text_h, &text_len);
    if (text_w) {
        wcsncpy(out, text_w, (size_t)out_cap - 1);
        out[out_cap - 1] = 0;
        ok = 1;
    }

cleanup:
    if (text_h) pWindowsDeleteString(text_h);
    if (result) result->lpVtbl->Release(result);
    if (info) info->lpVtbl->Release(info);
    if (operation) operation->lpVtbl->Release(operation);
    if (bitmap) bitmap->lpVtbl->Release(bitmap);
    if (buffer) ((IUnknown *)buffer)->lpVtbl->Release((IUnknown *)buffer);
    if (bitmap_factory) bitmap_factory->lpVtbl->Release(bitmap_factory);
    if (engine) engine->lpVtbl->Release(engine);
    if (statics) statics->lpVtbl->Release(statics);
    if (initialized) pRoUninitialize();
    if (ok) {
        g_engineTried = 1;
        g_engineAvailable = 1;
    }
    return ok;
}

int winrt_ocr_recognize_bgra(const unsigned char *bgra, int width, int height, wchar_t *out, int out_cap) {
    int result;
    lock_ocr();
    result = recognize_bgra_locked(bgra, width, height, out, out_cap);
    unlock_ocr();
    return result;
}
