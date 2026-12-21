#include "engine.h"
#include "tray.h"

#include <windows.h>
#include <mfapi.h>
#include <mfmediaengine.h>
#include <mfidl.h>
#include <mfobjects.h>
#include <objbase.h>
#include <oleauto.h>
#include <d3d11.h>
#include <dxgi1_2.h>

#include <cwchar>
#include <memory>

namespace svnframe {

// ---- Media Foundation + Direct3D 11 -----------------------------------------
struct MF {
    IMFMediaEngine* engine = nullptr;
    IMFDXGIDeviceManager* dm = nullptr;
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    IDXGISwapChain1* swap = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    ID3D11Texture2D* tex = nullptr;
    HWND pane = nullptr;
    std::wstring media;
    bool loop = true;
    int w = 0, h = 0;
    int renderW = 0, renderH = 0;
    double speed = 1.0;

    void releaseRtv() { if (rtv) { rtv->Release(); rtv = nullptr; } if (tex) { tex->Release(); tex = nullptr; } }

    void buildRtv() {
        releaseRtv();
        // our own render-target texture that Media Foundation draws into
        D3D11_TEXTURE2D_DESC td{}; td.Width = (UINT)renderW; td.Height = (UINT)renderH; td.MipLevels = 1; td.ArraySize = 1;
        td.Format = DXGI_FORMAT_B8G8R8A8_UNORM; td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        if (SUCCEEDED(dev->CreateTexture2D(&td, nullptr, &tex)) && tex) dev->CreateRenderTargetView(tex, nullptr, &rtv);
    }

    void renderFrame() {
        if (!engine || !swap || !rtv || !tex) return;
        LONGLONG pts = 0;
        if (engine->OnVideoStreamTick(&pts) != S_OK) return;
        RECT dst{0, 0, renderW, renderH};
        if (FAILED(engine->TransferVideoFrame(tex, nullptr, &dst, nullptr))) return;
        ID3D11RenderTargetView* views[1] = { rtv };
        ctx->OMSetRenderTargets(1, views, nullptr);
        // blit our texture to the swap chain back buffer
        ID3D11Texture2D* back = nullptr;
        if (SUCCEEDED(swap->GetBuffer(0, IID_PPV_ARGS(&back))) && back) { ctx->CopyResource(back, tex); back->Release(); }
        swap->Present(0, 0);
    }

    void shutdown() {
        releaseRtv();
        if (swap) { swap->Release(); swap = nullptr; }
        if (engine) { engine->Shutdown(); engine->Release(); engine = nullptr; }
        if (dm) { dm->Release(); dm = nullptr; }
        if (ctx) { ctx->Release(); ctx = nullptr; }
        if (dev) { dev->Release(); dev = nullptr; }
    }
};

namespace {

const wchar_t* kClass = L"SvnFramePane";

// ---- WorkerW desktop attach -------------------------------------------------
struct FindCtx { HWND defView = nullptr; };

BOOL CALLBACK findDefView(HWND hwnd, LPARAM lp) {
    HWND defView = FindWindowExW(hwnd, nullptr, L"SHELLDLL_DefView", nullptr);
    if (defView) { reinterpret_cast<FindCtx*>(lp)->defView = defView; return FALSE; }
    return TRUE;
}

HWND findWallpaperHost() {
    HWND progman = FindWindowW(L"Progman", nullptr);
    if (!progman) return nullptr;
    SendMessageTimeoutW(progman, 0x052C, 0, 0, SMTO_NORMAL, 1000, nullptr); // spawn WorkerW
    FindCtx ctx; EnumWindows(findDefView, reinterpret_cast<LPARAM>(&ctx));
    HWND host = nullptr;
    if (ctx.defView) {
        HWND parent = GetParent(ctx.defView);
        host = FindWindowExW(nullptr, parent, L"WorkerW", nullptr);
        if (!host) host = FindWindowExW(progman, nullptr, L"WorkerW", nullptr);
    }
    if (!host) host = FindWindowExW(progman, nullptr, L"WorkerW", nullptr);
    if (!host) host = progman;
    return host;
}

int vscreenW() { return GetSystemMetrics(SM_CXVIRTUALSCREEN); }
int vscreenH() { return GetSystemMetrics(SM_CYVIRTUALSCREEN); }

void trimMemory() { SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); }

LRESULT CALLBACK paneProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) { return DefWindowProcW(hwnd, msg, wp, lp); }

std::wstring fileUrl(const std::wstring& path) { std::wstring p = path; for (auto& c : p) if (c == L'/') c = L'\\'; return p; }

bool occluded(bool pauseFull, bool pauseMax, bool pauseFocused) {
    HWND fw = GetForegroundWindow();
    if (!fw) return false;
    if (fw == GetShellWindow() || fw == FindWindowW(L"Progman", nullptr)) return false;
    wchar_t cls[64] = {0}; GetClassNameW(fw, cls, 63);
    if (std::wcscmp(cls, L"WorkerW") == 0 || std::wcscmp(cls, kClass) == 0) return false;
    if (!IsWindowVisible(fw)) return false;
    if (pauseFocused) return true; // any focused non-desktop window pauses
    if (pauseMax && IsZoomed(fw)) return true;
    RECT r; if (!GetWindowRect(fw, &r)) return false;
    int vw = vscreenW(), vh = vscreenH();
    return pauseFull && (r.right - r.left) >= vw - 2 && (r.bottom - r.top) >= vh - 2;
}

class Notify : public IMFMediaEngineNotify {
public:
    explicit Notify(MF* mf) : mf_(mf) {}
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == __uuidof(IMFMediaEngineNotify)) { *ppv = static_cast<IMFMediaEngineNotify*>(this); AddRef(); return S_OK; }
        *ppv = nullptr; return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++ref_; }
    STDMETHODIMP_(ULONG) Release() override { ULONG r = --ref_; if (!r) delete this; return r; }
    STDMETHODIMP EventNotify(DWORD ev, DWORD_PTR, DWORD) override {
        if (!mf_ || !mf_->engine) return S_OK;
        switch (ev) {
            case MF_MEDIA_ENGINE_EVENT_CANPLAY:
            case MF_MEDIA_ENGINE_EVENT_LOADEDDATA:
                mf_->engine->SetCurrentTime(0.0); mf_->engine->SetPlaybackRate(mf_->speed); mf_->engine->Play(); break;
            case MF_MEDIA_ENGINE_EVENT_ENDED:
                if (mf_->loop) { mf_->engine->SetCurrentTime(0.0); mf_->engine->Play(); } break;
            default: break;
        }
        return S_OK;
    }
private:
    MF* mf_; ULONG ref_ = 1;
};

bool createD3D11(MF* mf) {
    D3D_FEATURE_LEVEL want = D3D_FEATURE_LEVEL_11_0, got;
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_VIDEO_SUPPORT;
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, &want, 1, D3D11_SDK_VERSION, &mf->dev, &got, &mf->ctx);
    if (FAILED(hr)) hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, &want, 1, D3D11_SDK_VERSION, &mf->dev, &got, &mf->ctx);
    if (FAILED(hr) || !mf->dev) return false;

    IDXGIDevice* dxgi = nullptr;
    if (FAILED(mf->dev->QueryInterface(IID_PPV_ARGS(&dxgi))) || !dxgi) return false;
    IDXGIAdapter* adapter = nullptr; dxgi->GetAdapter(&adapter); dxgi->Release();
    IDXGIFactory2* factory = nullptr;
    if (adapter) { adapter->GetParent(IID_PPV_ARGS(&factory)); adapter->Release(); }
    if (!factory) return false;

    DXGI_SWAP_CHAIN_DESC1 sd{}; sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM; sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.BufferCount = 1; sd.Scaling = DXGI_SCALING_STRETCH; sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    sd.Scaling = DXGI_SCALING_STRETCH; sd.Width = mf->renderW; sd.Height = mf->renderH;
    HRESULT hr2 = factory->CreateSwapChainForHwnd(mf->dev, mf->pane, &sd, nullptr, nullptr, &mf->swap);
    factory->Release();
    if (FAILED(hr2) || !mf->swap) return false;
    mf->buildRtv();
    return true;
}

} // namespace

Engine::~Engine() { stop(); }

bool Engine::start() {
    if (cfg_.media.empty()) return false;
    HWND host = findWallpaperHost();
    if (!host) return false;
    host_ = host;

    HINSTANCE inst = GetModuleHandleW(nullptr);
    WNDCLASSW wc = {}; wc.lpfnWndProc = paneProc; wc.hInstance = inst; wc.lpszClassName = kClass; wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassW(&wc);

    int w = vscreenW(), h = vscreenH();
    int ox = GetSystemMetrics(SM_XVIRTUALSCREEN), oy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    POINT pt{ox, oy}; ScreenToClient(host, &pt);
    pane_ = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kClass, L"Svn.frame", WS_CHILD | WS_VISIBLE, pt.x, pt.y, w, h, host, nullptr, inst, nullptr);
    if (!pane_) return false;
    SetWindowPos(pane_, HWND_BOTTOM, pt.x, pt.y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    ShowWindow(pane_, SW_SHOWNOACTIVATE);

    if (CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED) == RPC_E_CHANGED_MODE) { /* already */ }
    if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE))) return false;

    mf_ = new MF();
    mf_->pane = pane_; mf_->w = w; mf_->h = h; mf_->media = fileUrl(cfg_.media);
    int rw = w * cfg_.renderScale / 1000; int rh = h * cfg_.renderScale / 1000; if (rw < 1) rw = 1; if (rh < 1) rh = 1;
    mf_->renderW = rw; mf_->renderH = rh; mf_->speed = cfg_.speed;
    if (!createD3D11(mf_)) return false;

    UINT token = 0;
    if (FAILED(MFCreateDXGIDeviceManager(&token, &mf_->dm)) || !mf_->dm) return false;
    mf_->dm->ResetDevice(mf_->dev, token);

    IMFMediaEngineClassFactory* factory = nullptr;
    if (FAILED(CoCreateInstance(CLSID_MFMediaEngineClassFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) || !factory) return false;

    IMFAttributes* attr = nullptr; MFCreateAttributes(&attr, 3);
    Notify* notify = new Notify(mf_);
    if (attr) {
        attr->SetUnknown(MF_MEDIA_ENGINE_CALLBACK, notify);
        attr->SetUnknown(MF_MEDIA_ENGINE_DXGI_MANAGER, mf_->dm);
        attr->SetUINT32(MF_MEDIA_ENGINE_VIDEO_OUTPUT_FORMAT, DXGI_FORMAT_B8G8R8A8_UNORM);
    }
    notify->Release();

    HRESULT hr = factory->CreateInstance(MF_MEDIA_ENGINE_REAL_TIME_MODE, attr, &mf_->engine);
    if (attr) attr->Release(); factory->Release();
    if (FAILED(hr) || !mf_->engine) return false;

    mf_->engine->SetMuted(cfg_.muted ? TRUE : FALSE); mf_->engine->SetPlaybackRate(mf_->speed);
    mf_->engine->SetLoop(TRUE);
    BSTR src = SysAllocString(mf_->media.c_str());
    mf_->engine->SetSource(src); SysFreeString(src);

    running_ = true; paused_ = false;
    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
    trimMemory();
    return true;
}

void Engine::stop() {
    running_ = false;
    if (mf_) { mf_->shutdown(); delete mf_; mf_ = nullptr; }
    if (pane_) { DestroyWindow(pane_); pane_ = nullptr; }
    MFShutdown(); trimMemory();
}

void Engine::renderFrame() { if (mf_ && !paused_) mf_->renderFrame(); }

void Engine::setPaused(bool p) {
    paused_ = p;
    if (!mf_ || !mf_->engine) return;
    if (p) mf_->engine->Pause(); else mf_->engine->Play();
    trimMemory();
}

int runEngine(const WallpaperCfg& cfg) {
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
    Engine eng(cfg);
    if (!eng.start()) return 1;

    HANDLE stopEvent = CreateEventW(nullptr, TRUE, FALSE, L"Local\\SvnFrameStop");
    // system tray icon (no GUI window for the app)
    HINSTANCE tinst = GetModuleHandleW(nullptr);
    HICON hIcon = (HICON)LoadImageW(tinst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    if (!hIcon) hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    HWND tray = trayCreate(tinst, hIcon);
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
    bool wasPaused = false; DWORD lastTrim = GetTickCount();
    const int fps = cfg.targetFps > 0 ? cfg.targetFps : 24;
    const DWORD frameMs = fps > 60 ? 8 : (1000u / (DWORD)fps);

    while (eng.running()) {
        MSG msg; while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) { if (msg.message == WM_QUIT) { if (tray) trayRemove(tray); if (stopEvent) CloseHandle(stopEvent); return 0; } TranslateMessage(&msg); DispatchMessageW(&msg); }
        if (stopEvent && WaitForSingleObject(stopEvent, 0) == WAIT_OBJECT_0) break;

        bool cov = false;
            bool pFull = cfg.pauseFullscreen; bool pMax = cfg.pauseMaximized; bool pFocus = cfg.pauseFocused;
            if (cfg.lowEndMode) { /* keep */ }
            cov = occluded(pFull, pMax, pFocus);
            if (cfg.pauseBattery) { SYSTEM_POWER_STATUS sps{}; if (GetSystemPowerStatus(&sps) && sps.ACLineStatus == 0) cov = true; }
            if (cov != wasPaused) { wasPaused = cov; eng.setPaused(cov); }

        // Render at a capped low frame rate; sleep the rest -> minimal CPU.
        DWORD now = GetTickCount();
        
        eng.renderFrame();
        Sleep(frameMs);
        if (now - lastTrim > 30000) { lastTrim = now; trimMemory(); }
    }
    if (tray) trayRemove(tray); if (stopEvent) CloseHandle(stopEvent);
    return 0;
}

}
