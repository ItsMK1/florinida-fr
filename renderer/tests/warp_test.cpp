// D3D12 overlay test (T7.1). No game, no GPU: a WARP device, a direct queue and
// a flip swap chain on a hidden window. The overlay draws a red rect from its
// draw list; a present callback copies the back buffer to a readback buffer
// so the test can check pixels.
//
//   shvi_overlay_warp early   overlay installed before the swap chain exists (creation hooks)
//   shvi_overlay_warp late    swap chain created first (ExecuteCommandLists fallback)
//   shvi_overlay_warp fp16    R16G16B16A16_FLOAT swap chain (scRGB composite)
//   shvi_overlay_warp fault   a second present callback faults; it is dropped, drawing goes on
//   shvi_overlay_warp bar     check actual lightbar pixels, also bar-bgra, bar-r10, bar-fp16
//   shvi_overlay_warp radial [traffic.bmp [foot.bmp [k9.bmp]]]
//                             0.8.0 wheel through the real FlorinidaRadial export: geometry, selection,
//                             muted slots, refusals; optional 1600x900 BMP screenshots for review
#include "../api.h"
#include "core/overlay_d3d12.h"
#include "core/lamp_readback.h"
#include "engine/draw.h"
#include "shvi/shvi.h"

#include <d3d12.h>
#include <dxgi1_6.h>
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>
#include <type_traits>
#include <vector>

extern "C" void FlorinidaBar(float x1,float y1,float x2,float y2,float radius,unsigned level);
extern "C" int FlorinidaRadial(const FlorinidaRadialPayload* p);
extern "C" int FlorinidaDashUnits(const FlorinidaDashPayload* p);
extern "C" void FlorinidaCameraMark(float x,float y,float w,float h);
static_assert(std::is_same<decltype(&FlorinidaRadial),FlorinidaRadialFn>::value,"GetProcAddress type");

namespace {

namespace ov = shvi::overlay;

int g_failed = 0;
#define CHECK(c)                                                                      \
    do {                                                                              \
        if (!(c)) { ++g_failed; std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } \
    } while (0)
#define REQUIRE_HR(x)                                                                        \
    do {                                                                                     \
        HRESULT hr_ = (x);                                                                   \
        if (FAILED(hr_)) { std::printf("  FATAL %s:%d: %s = 0x%08lX\n", __FILE__, __LINE__, #x, \
                                       static_cast<unsigned long>(hr_)); return 1; }          \
    } while (0)

template <class T>
void SafeRelease(T*& p) {
    if (p) { p->Release(); p = nullptr; }
}

struct Gpu {
    IDXGIFactory4* factory = nullptr;
    ID3D12Device* device = nullptr;
    ID3D12CommandQueue* queue = nullptr;
    IDXGISwapChain3* swapChain = nullptr;
    ID3D12CommandAllocator* alloc = nullptr;
    ID3D12GraphicsCommandList* list = nullptr;
    ID3D12DescriptorHeap* rtvHeap = nullptr;
    UINT rtvSize = 0;
    ID3D12Fence* fence = nullptr;
    UINT64 fenceValue = 0;
    HANDLE event = nullptr;
    HWND hwnd = nullptr;
    DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM;
    // readback, filled by the present callback
    ID3D12Resource* readback = nullptr;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    UINT64 readbackSize = 0;
};
Gpu g;

void WaitIdle() {
    g.queue->Signal(g.fence, ++g.fenceValue);
    if (g.fence->GetCompletedValue() < g.fenceValue) {
        g.fence->SetEventOnCompletion(g.fenceValue, g.event);
        WaitForSingleObject(g.event, INFINITE);
    }
}

D3D12_RESOURCE_BARRIER Transition(ID3D12Resource* r, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to) {
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = r;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = from;
    b.Transition.StateAfter = to;
    return b;
}

// Present callback: copy the back buffer (already drawn by the overlay) to the readback buffer.
void ReadbackCallback(const ov::PresentContext& ctx, void*) {
    ID3D12Resource* bb = nullptr;
    if (FAILED(ctx.swapChain->GetBuffer(ctx.backBufferIndex, IID_PPV_ARGS(&bb)))) return;
    D3D12_RESOURCE_DESC desc = bb->GetDesc();
    UINT64 total = 0;
    ctx.device->GetCopyableFootprints(&desc, 0, 1, 0, &g.footprint, nullptr, nullptr, &total);
    if (!g.readback || g.readbackSize < total) {
        SafeRelease(g.readback);
        D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_READBACK};
        D3D12_RESOURCE_DESC rd{};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        rd.Width = total;
        rd.Height = 1;
        rd.DepthOrArraySize = 1;
        rd.MipLevels = 1;
        rd.SampleDesc.Count = 1;
        rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (FAILED(ctx.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST,
                                                       nullptr, IID_PPV_ARGS(&g.readback)))) {
            bb->Release();
            return;
        }
        g.readbackSize = total;
    }
    auto b = Transition(bb, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
    ctx.list->ResourceBarrier(1, &b);
    D3D12_TEXTURE_COPY_LOCATION dst{g.readback, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
    dst.PlacedFootprint = g.footprint;
    D3D12_TEXTURE_COPY_LOCATION src{bb, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
    src.SubresourceIndex = 0;
    ctx.list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    b = Transition(bb, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
    ctx.list->ResourceBarrier(1, &b);
    bb->Release();
}

void FaultingCallback(const ov::PresentContext&, void*) { *static_cast<volatile int*>(nullptr) = 1; }

float HalfToFloat(std::uint16_t h) {
    std::uint32_t s = (h >> 15) & 1, e = (h >> 10) & 0x1F, m = h & 0x3FF;
    float v;
    if (e == 0) v = std::ldexp(static_cast<float>(m), -24);
    else if (e == 31) v = m ? NAN : INFINITY;
    else v = std::ldexp(static_cast<float>(m | 0x400), static_cast<int>(e) - 25);
    return s ? -v : v;
}

struct Pixel { float r, g, b, a; };  // 0..255 for UNORM, raw values for FP16

Pixel ReadPixel(UINT x, UINT y) {
    Pixel p{-1, -1, -1, -1};
    if (!g.readback) return p;
    void* mem = nullptr;
    D3D12_RANGE range{0, static_cast<SIZE_T>(g.readbackSize)};
    if (FAILED(g.readback->Map(0, &range, &mem))) return p;
    const auto* row = static_cast<const std::uint8_t*>(mem) + g.footprint.Offset + y * g.footprint.Footprint.RowPitch;
    if (g.format == DXGI_FORMAT_R16G16B16A16_FLOAT) {
        std::uint16_t h[4];
        std::memcpy(h, row + x * 8, 8);
        p = {HalfToFloat(h[0]), HalfToFloat(h[1]), HalfToFloat(h[2]), HalfToFloat(h[3])};
    } else {
        const std::uint8_t* c = row + x * 4;
        if(g.format==DXGI_FORMAT_R10G10B10A2_UNORM) {
            uint32_t v;
            memcpy(&v,c,sizeof(v));
            p={float(v&1023)*255/1023,float((v>>10)&1023)*255/1023,float((v>>20)&1023)*255/1023,float(v>>30)*85};
        } else if(g.format==DXGI_FORMAT_B8G8R8A8_UNORM) p={float(c[2]),float(c[1]),float(c[0]),float(c[3])};
        else p = {float(c[0]), float(c[1]), float(c[2]), float(c[3])};
    }
    D3D12_RANGE none{0, 0};
    g.readback->Unmap(0, &none);
    return p;
}

bool IsColor(const Pixel& p, float r, float gg, float b, float a) {
    return std::fabs(p.r - r) < 1.5f && std::fabs(p.g - gg) < 1.5f && std::fabs(p.b - b) < 1.5f &&
           std::fabs(p.a - a) < 1.5f;
}

void PrintPixel(const char* what, const Pixel& p) {
    std::printf("  %s = (%.3f, %.3f, %.3f, %.3f)\n", what, p.r, p.g, p.b, p.a);
}

int MakeSwapChain(HWND hwnd, UINT w, UINT h, IDXGISwapChain3** out) {
    DXGI_SWAP_CHAIN_DESC1 sd{};
    sd.Width = w;
    sd.Height = h;
    sd.Format = g.format;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    IDXGISwapChain1* sc1 = nullptr;
    REQUIRE_HR(g.factory->CreateSwapChainForHwnd(g.queue, hwnd, &sd, nullptr, nullptr, &sc1));
    HRESULT hr = sc1->QueryInterface(IID_PPV_ARGS(out));
    sc1->Release();
    REQUIRE_HR(hr);
    return 0;
}

void ClosingCallback(const ov::PresentContext& ctx, void*) { ctx.list->Close(); }  // breaks the rule: never close

int CreateGpu() {
    REQUIRE_HR(CreateDXGIFactory2(0, IID_PPV_ARGS(&g.factory)));
    IDXGIAdapter* warp = nullptr;
    REQUIRE_HR(g.factory->EnumWarpAdapter(IID_PPV_ARGS(&warp)));
    HRESULT hr = D3D12CreateDevice(warp, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&g.device));
    warp->Release();
    REQUIRE_HR(hr);
    D3D12_COMMAND_QUEUE_DESC qd{};
    qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    REQUIRE_HR(g.device->CreateCommandQueue(&qd, IID_PPV_ARGS(&g.queue)));
    REQUIRE_HR(g.device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&g.alloc)));
    REQUIRE_HR(g.device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g.alloc, nullptr, IID_PPV_ARGS(&g.list)));
    g.list->Close();
    D3D12_DESCRIPTOR_HEAP_DESC hd{D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 2};
    REQUIRE_HR(g.device->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&g.rtvHeap)));
    g.rtvSize = g.device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    REQUIRE_HR(g.device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&g.fence)));
    g.event = CreateEventW(nullptr, FALSE, FALSE, nullptr);

    WNDCLASSW wc{};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"shvi_overlay_warp";
    RegisterClassW(&wc);
    g.hwnd = CreateWindowExW(0, wc.lpszClassName, L"shvi overlay test", WS_OVERLAPPEDWINDOW, 0, 0, 640, 360, nullptr,
                             nullptr, wc.hInstance, nullptr);
    if (!g.hwnd) { std::printf("  FATAL CreateWindowExW %lu\n", GetLastError()); return 1; }

    return MakeSwapChain(g.hwnd, 640, 360, &g.swapChain);
}

// A second window and swap chain on the same queue (mode recreate).
int SecondSwapChain(IDXGISwapChain3** out) {
    HWND w = CreateWindowExW(0, L"shvi_overlay_warp", L"second", WS_OVERLAPPEDWINDOW, 0, 0, 320, 200, nullptr,
                             nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!w) return 1;
    return MakeSwapChain(w, 320, 200, out);
}

// The tick's part: re-publish the menu rect, as core_main's OnTick does every tick.
shvi::draw::DrawList* g_list = nullptr;
bool g_ticking = true;
uint64_t photoToken=0;
bool validCrop=false, greenSubject=true;
bool barScene=false, lampsLit=true;
int barLevel=0;  // -1 stops publishing the bar while the rest of the HUD keeps ticking
bool crossedEdge=false;
enum class BarPattern { RedBlue, AmberWhite, Yellow, White, Dark, Daylight, HDR, Night, Offset };
BarPattern barPattern=BarPattern::RedBlue;
// Radial wheel scene: a grey game frame, the wheel sent each tick through FlorinidaRadial.
bool radialScene=false, radialFoot=false, radialK9=false, radialRest=false;
int radialSelected=-1, radialDisabled=-1;
const char* g_bmp=nullptr;
bool SaveBmp(const char* path);
const char* g_bmpFoot=nullptr;
const char* g_bmpK9=nullptr;
const char* g_bmpRest=nullptr;

// The approved traffic example (clockwise from 12) and an on-foot set with two muted slots.
FlorinidaRadialPayload RadialExample() {
    struct Row { uint32_t icon; const wchar_t* label; };
    static const Row traffic[8]{{FlorinidaIconIdCard,L"Request ID"},{FlorinidaIconPersonOut,L"Driver Out"},
        {FlorinidaIconSearchVehicle,L"Search Vehicle"},{FlorinidaIconTowHook,L"Tow Truck"},{FlorinidaIconEndStop,L"End Stop"},
        {FlorinidaIconTablet,L"Open MDT"},{FlorinidaIconPatrolCar,L"Backup"},{FlorinidaIconPlate,L"Run Plate"}};
    static const Row foot[8]{{FlorinidaIconFreeze,L"Freeze"},{FlorinidaIconCuffs,L"Cuff"},{FlorinidaIconSearchPerson,L"Search"},
        {FlorinidaIconEscort,L"Escort"},{FlorinidaIconSeat,L"Seat"},{FlorinidaIconMedical,L"Call EMS"},
        {FlorinidaIconHelicopter,L"Air Support"},{FlorinidaIconRoadblock,L"Roadblock"}};
    FlorinidaRadialPayload p{};
    p.version=FlorinidaRadialVersion;
    p.size=sizeof(p);
    p.selected=radialSelected;
    // The K9 page with the dog out: Recall north, targetless Track/Tackle/Contain muted.
    static const Row k9[8]{{FlorinidaIconDog,L"Recall"},{FlorinidaIconPaw,L"Track"},{FlorinidaIconDogLeap,L"Tackle"},
        {FlorinidaIconFreeze,L"Contain"},{FlorinidaIconPatrolCar,L"Enter Car"},{FlorinidaIconDogLie,L"Lie Down"},
        {FlorinidaIconDogStay,L"Stay"},{FlorinidaIconDogSit,L"Sit"}};
    // Whatever the other three do not show, so every drawing is on one of the screenshots.
    static const Row rest[8]{{FlorinidaIconPullOver,L"Pull Over"},{FlorinidaIconTalk,L"Talk"},{FlorinidaIconNewSpot,L"Find a new spot"},
        {FlorinidaIconTicket,L"Serve"},{FlorinidaIconEvidence,L"Collect"},{FlorinidaIconTablet,L"Open MDT"},
        {FlorinidaIconCamera,L"Photo"},{FlorinidaIconDogLeap,L"Tackle"}};
    wcsncpy_s(p.context,radialK9?L"K9":radialFoot?L"On foot":L"Traffic stop",_TRUNCATE);
    wcsncpy_s(p.target,radialK9?L"Call the dog to heel":radialFoot?L"Pedestrian":L"Driver",_TRUNCATE);
    if(radialK9) wcsncpy_s(p.footer,L"Release to select   K Back   Esc to cancel",_TRUNCATE);
    const Row* rows=radialRest?rest:radialK9?k9:radialFoot?foot:traffic;
    for(int i=0;i<8;++i){
        p.slots[i].icon=rows[i].icon;
        const bool off=i==radialDisabled || (radialFoot && (i==4 || i==7)) || (radialK9 && i>=1 && i<=3);
        p.slots[i].flags=off?0u:uint32_t(FlorinidaRadialEnabled);
        wcsncpy_s(p.slots[i].label,rows[i].label,_TRUNCATE);
    }
    return p;
}

void DrawWarmBar(D3D12_CPU_DESCRIPTOR_HANDLE rtv) {
    const float dark[]{.06f,.06f,.07f,1},amber[]{.95f,.56f,.03f,1.f/3},yellow[]{.95f,.84f,.12f,1.f/3};
    const float white[]{.90f,.91f,.92f,2.f/3},green[]{.1f,.93f,.1f,1};
    const float warmPaint[]{.59f,.39f,.04f,1},redPaint[]{145.f/255,40.f/255,35.f/255,1};
    auto patch=[&](D3D12_RECT area,const float* color){g.list->ClearRenderTargetView(rtv,color,1,&area);};
    g.list->ClearRenderTargetView(rtv,dark,0,nullptr);
    if(barPattern==BarPattern::Night || barPattern==BarPattern::Offset) {
        // Already saturated LEDs on uncoloured bodywork. Off-centre case
        // models a slightly shifted bounds estimate, not a second source.
        const float red[]{1,0,0,1},blue[]{0,0,1,1};
        const LONG y=barPattern==BarPattern::Offset?190:180;
        if(lampsLit)patch({275,y-2,289,y+3},red);
        if(barPattern==BarPattern::Night && lampsLit)patch({351,178,365,183},blue);
        return;
    }
    if(barPattern==BarPattern::HDR){
        const float hdrWhite[]{2.45f,2.45f,2.45f,1},hdrAmber[]{2.2f,1.30f,.1f,1};
        patch({273,177,291,183},hdrAmber);
        patch({348,177,366,183},hdrWhite);
        return;
    }
    if(barPattern==BarPattern::Daylight){
        // A broad yellow panel, bright white edge, and a narrow glint on pale paint.
        const float pale[]{.82f,.82f,.82f,1};
        patch({265,140,300,220},yellow);
        patch({310,178,334,230},white);
        patch({342,140,375,220},pale);
        patch({348,177,366,183},white);
        return;
    }
    if(barPattern==BarPattern::AmberWhite || barPattern==BarPattern::Yellow)
        patch({273,177,291,183},barPattern==BarPattern::Yellow?yellow:amber);
    if(barPattern==BarPattern::AmberWhite || barPattern==BarPattern::White)
        patch({348,177,366,183},white);
    patch({314,177,326,183},green);
    patch({273,199,291,207},warmPaint);
    patch({273,210,291,218},redPaint);
    patch({348,199,366,207},white);    // white paint directly below the bar
    patch({348,230,366,236},white);    // unrelated headlamp inside the High crop
}
void Tick() {
    if (!g_ticking || !g_list) return;
    if(radialScene) {
        FlorinidaRadialPayload p=RadialExample();
        CHECK(FlorinidaRadial(&p)==1);
        std::memset(&p,0xCD,sizeof(p));  // the renderer holds its own copy from here on
        g_list->Publish();
        return;
    }
    if(barScene) {
        // A red HUD element crossing the bar must not be boosted with the scene.
        g_list->AddRect(.464f,.48f,.018f,.04f,0xD82018FFu);
        g_list->Publish();
        return;
    }
    g_list->AddRect(0.25f, 0.25f, 0.5f, 0.5f, 0xFF0000FFu);
    g_list->AddArt(shvi::draw::Item::Kind::Tablet,.25f,.25f,.5f,.5f);
    g_list->AddArt(shvi::draw::Item::Kind::Handset,0.02f,0.08f,0.20f,0.85f);
    g_list->AddArt(shvi::draw::Item::Kind::Badge,0.78f,0.24f,0.20f,0.5f);
    g_list->AddArt(shvi::draw::Item::Kind::LicensePaper,.30f,.025f,.4f,.15f);
    if(photoToken) g_list->AddPortrait(photoToken,.45f,.45f,.1f,.1f,.25f,.25f,validCrop?.05f:0.f,validCrop?.05f:0.f);
    g_list->Publish();
}

// The test's own frame: clear the back buffer to blue, then Present (the overlay draws on top).
int Frame() {
    Tick();
    UINT i = g.swapChain->GetCurrentBackBufferIndex();
    ID3D12Resource* bb = nullptr;
    REQUIRE_HR(g.swapChain->GetBuffer(i, IID_PPV_ARGS(&bb)));
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g.rtvHeap->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += SIZE_T(i) * g.rtvSize;
    g.device->CreateRenderTargetView(bb, nullptr, rtv);
    REQUIRE_HR(g.alloc->Reset());
    REQUIRE_HR(g.list->Reset(g.alloc, nullptr));
    auto b = Transition(bb, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
    g.list->ResourceBarrier(1, &b);
    const float blue[4] = {0, 0, 1, 1}, grey[4] = {128.f/255, 128.f/255, 128.f/255, 1};
    g.list->ClearRenderTargetView(rtv, radialScene ? grey : blue, 0, nullptr);
    if(barScene && barPattern!=BarPattern::RedBlue) {
        DrawWarmBar(rtv);
    } else if(barScene) {
        const float dim=lampsLit?1.f:.1f;
        const float red[]{dim*220/255,dim*28/255,dim*22/255,1.f/3};
        const float blueLamp[]{dim*15/255,dim*55/255,dim*240/255,2.f/3};
        const float redSurface[]{145.f/255,40.f/255,35.f/255,1};
        const float warmPaint[]{.59f,.39f,.04f,1};
        const D3D12_RECT warmPatch{272,209,292,216};
        const float neutral[]{.72f,.72f,.72f,1};
        const D3D12_RECT left[]{ {272,173,292,187}, {272,53,292,67} };
        const D3D12_RECT right{348,173,368,187};
        const D3D12_RECT panels[]{ {272,201,292,248}, {348,201,368,208} };
        g.list->ClearRenderTargetView(rtv,neutral,0,nullptr);
        g.list->ClearRenderTargetView(rtv,red,2,left);  // identical red lamp far outside the bar
        g.list->ClearRenderTargetView(rtv,blueLamp,1,&right);
        g.list->ClearRenderTargetView(rtv,redSurface,2,panels);
        g.list->ClearRenderTargetView(rtv,warmPaint,1,&warmPatch);
        if(crossedEdge){
            const D3D12_RECT edge{180,170,460,250};
            g.list->ClearRenderTargetView(rtv,red,1,&edge);
        }
    } else if(photoToken) {
        const auto d=bb->GetDesc();
        D3D12_RECT subject{LONG(d.Width/4),LONG(d.Height/4),LONG(d.Width/3),LONG(d.Height/3)};
        float color[]{greenSubject?0.f:.5f,greenSubject?.5f:0.f,0.f,0.f};
        if(photoToken==7)subject={LONG(d.Width*.4),LONG(d.Height*.4),LONG(d.Width*.6),LONG(d.Height*.6)};
        g.list->ClearRenderTargetView(rtv,color,1,&subject);
    }
    b = Transition(bb, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
    g.list->ResourceBarrier(1, &b);
    REQUIRE_HR(g.list->Close());
    ID3D12CommandList* lists[] = {g.list};
    g.queue->ExecuteCommandLists(1, lists);
    bb->Release();
    if(barScene && barLevel>=0) FlorinidaBar(.42f,.5f,.58f,.5f,12.f/360,static_cast<unsigned>(barLevel));
    REQUIRE_HR(g.swapChain->Present(0, 0));
    WaitIdle();
    return 0;
}

int Frames(int n) {
    for (int k = 0; k < n; ++k)
        if (int rc = Frame()) return rc;
    return 0;
}

void DelayedLampCopies(){
    ov::LampReadback ring;
    constexpr auto stride=D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT;
    unsigned char mapped[ov::LampReadback::capacity*stride]{};
    unsigned observed=0;
    auto poll=[&](UINT64 fence){
        ring.poll(fence,mapped,stride,[&](auto&,const unsigned char*){++observed;});
    };
    for(unsigned i=0;i<ring.capacity;++i){
        CHECK(ring.reserve(11+i,100+i*30,110+i*30)==i);
        mapped[i*stride]=i==2?0:255;
    }
    CHECK(ring.reserve(15,220,230)==ring.capacity);
    poll(10);CHECK(observed==0 && !ring.timestamp);
    poll(11);CHECK(observed==1 && ring.timestamp==100 && ring.pixels[0]==255);
    poll(13);CHECK(observed==3 && ring.timestamp==160 && ring.pixels[0]==0);
    // A hidden bar discards the pending flash but keeps its GPU slot fenced.
    ring.invalidate();
    CHECK(!ring.timestamp && ring.count==1);
    CHECK(ring.reserve(16,250,260)==0);
    poll(14);CHECK(!ring.timestamp && observed==3);
    poll(16);CHECK(ring.timestamp==250 && observed==4);
    CHECK(ring.reserve(17,280,290)==1);
    poll(UINT64_MAX);CHECK(!ring.timestamp && observed==4);
}

int BarPixels() {
    DelayedLampCopies();
    barScene=true;
    if(int rc=Frames(3))return rc;
    // Frame waits for queue completion. The script should see that result
    // without another Present, including a completed all-zero strip.
    constexpr unsigned lampRed=1,lampBlue=2,lampAmber=4,lampWhite=8;
    unsigned char strip[16*4];
    auto maskAbsent=[&]{CHECK(ov::ReadLampMask(strip,sizeof(strip))==0);};
    auto checkMask=[&](unsigned left,unsigned right){
        std::memset(strip,0xff,sizeof(strip));
        CHECK(ov::ReadLampMask(strip,sizeof(strip))!=0);
        unsigned halves[2]{};
        for(unsigned i=0;i<16;i++)
            for(unsigned channel=0;channel<4;channel++)
                if(strip[4*i+channel]) halves[i/8]|=1u<<channel;
        CHECK(halves[0]==left);
        CHECK(halves[1]==right);
    };
    maskAbsent();
    // Convert FP16 and UNORM readbacks to the same scale for comparisons.
    auto sample=[](UINT x,UINT y=180){
        Pixel p=ReadPixel(x,y);
        if(g.format==DXGI_FORMAT_R16G16B16A16_FLOAT)
            p={255*p.r,255*p.g,255*p.b,255*p.a};
        return p;
    };
    auto same=[](const Pixel& p,const Pixel& expected){
        const bool ok=IsColor(p,expected.r,expected.g,expected.b,expected.a);
        if(!ok){PrintPixel("expected",expected); PrintPixel("actual",p);}
        CHECK(ok);
    };
    const auto red=sample(282),blue=sample(358),hud=sample(303),gray=sample(320),panel=sample(282,204);
    const auto warmPatch=sample(282,212);
    same(red,{220,28,22,85});same(blue,{15,55,240,170});
    same(panel,{145,40,35,255});
    CHECK(hud.r>hud.g+100 && gray.r>150 && gray.r==gray.b);
    auto checkOff=[&]{
        same(sample(282),red);same(sample(358),blue);
        same(sample(282,204),panel);
    };
    Pixel lastRed=red,lastBlue=blue,lastSpill=panel;
    for(int level:{1,2,3}){
        barLevel=level;
        FlorinidaBar(.42f,.5f,.58f,.5f,12.f/360,level);
        maskAbsent(); // level transition, before the new frame is captured
        if(int rc=Frame())return rc;
        if(level>1)checkMask(lampRed,lampBlue); // first level may compile shaders
        if(int rc=Frames(2))return rc;
        checkMask(lampRed,lampBlue);
        const Pixel r=sample(282),b=sample(358),spill=sample(282,204);
        std::printf("  level %d",level);PrintPixel("red",r);PrintPixel("blue",b);PrintPixel("spill",spill);
        if(level==1){
            CHECK(r.r<red.r*.85f && b.b<blue.b*.85f && r.r>red.r*.45f && b.b>blue.b*.45f);
        } else {
            CHECK(r.r>red.r && b.b>blue.b);
            CHECK(r.r>=lastRed.r && r.r+r.g+r.b>lastRed.r+lastRed.g+lastRed.b+1.f);
            CHECK(b.b>=lastBlue.b && b.r+b.g+b.b>lastBlue.r+lastBlue.g+lastBlue.b+1.f);
        }
        CHECK(r.r>r.g && r.r>r.b && b.b>b.r && b.b>b.g);
        CHECK(r.g<=red.g*1.55f+1 && r.b<=red.b*1.55f+1);
        CHECK(b.r<=blue.r*1.55f+1 && b.g<=blue.g*1.55f+1);
        CHECK(std::fabs(r.a-red.a)<1.f && std::fabs(b.a-blue.a)<1.f);
        if(level==1)same(spill,panel);
        else CHECK(spill.r>lastSpill.r && spill.r>spill.g && spill.r>spill.b);
        // At this scale the second patch is beyond Low, the third beyond Medium.
        if(level==1)same(sample(282,224),panel);
        else CHECK(sample(282,224).r>panel.r);
        if(level<3)same(sample(282,242),panel);
        else CHECK(sample(282,242).r>panel.r);
        same(sample(358,204),panel);  // no red spill under the blue lamp
        same(sample(282,212),warmPatch); // no amber spill under red
        same(sample(320),gray);same(sample(303),hud);same(sample(282,60),red);
        lastRed=r;lastBlue=b;lastSpill=spill;
    }
    // Steady Scene must not mistake a red or blue reflection for a lamp.
    barLevel=0x103;
    if(int rc=Frames(3))return rc;
    checkMask(0,0);
    checkOff();
    // Vehicle-left can be screen-right. Reverse endpoints for one capture.
    barLevel=-1;
    FlorinidaBar(.58f,.5f,.42f,.5f,12.f/360,3);
    if(int rc=Frame())return rc;
    checkMask(lampBlue,lampRed);
    barLevel=3;
    if(int rc=Frame())return rc;
    checkMask(lampRed,lampBlue);
    // The first unlit frame after a flash must have no residual light.
    lampsLit=false;
    if(int rc=Frame())return rc;
    checkMask(0,0);
    same(sample(282),{22,2.8f,2.2f,85});same(sample(358),{1.5f,5.5f,24,170});
    same(sample(282,204),panel);
    if(int rc=Frame())return rc;
    checkMask(0,0);
    lampsLit=true;barLevel=0;
    if(int rc=Frame())return rc;
    maskAbsent();
    checkOff();
    barLevel=3;
    if(int rc=Frames(2))return rc;
    checkMask(lampRed,lampBlue);
    CHECK(ov::RequestPortrait(7)!=7);
    if(int rc=Frame())return rc;
    maskAbsent();
    CHECK(ov::RequestPortrait(0)==7);
    checkOff();
    maskAbsent();
    if(int rc=Frame())return rc;
    checkMask(lampRed,lampBlue);
    same(sample(282),lastRed);same(sample(358),lastBlue);
    // A red object crossing only half the bar must not light up like an LED.
    crossedEdge=true;
    if(int rc=Frame())return rc;
    same(sample(282),red);
    crossedEdge=false;
    barLevel=-1;
    Sleep(250);
    if(int rc=Frame())return rc;
    maskAbsent();
    checkOff();

    // A warm amber LED can also trip a simple red threshold. Check the actual
    // lamp, the matching reflection and unrelated paint in the same section.
    barPattern=BarPattern::AmberWhite;barLevel=0;
    if(int rc=Frame())return rc;
    const Pixel amber=sample(282),white=sample(358),green=sample(320),warm=sample(282,204);
    same(amber,{242.25f,142.8f,7.65f,85});same(white,{229.5f,232.05f,234.6f,170});
    same(warm,warmPatch);
    auto unchanged=[&]{
        same(sample(282,214),panel);same(sample(320),green);
        same(sample(358,204),white);same(sample(358,233),white);
    };
    auto brighter=[](Pixel p,Pixel previous){
        CHECK(p.r+p.g+p.b>previous.r+previous.g+previous.b+1.f);
        CHECK(std::fabs(p.a-previous.a)<1.f);
    };
    Pixel prevAmber=amber,prevWhite=white,prevWarm=warm;
    for(int level:{1,2,3}){
        barLevel=level;
        if(int rc=Frames(2))return rc;
        checkMask(lampAmber,lampWhite);
        const Pixel a=sample(282),w=sample(358),surface=sample(282,204);
        std::printf("  level %d",level);PrintPixel("amber",a);PrintPixel("white",w);
        if(level==1){
            CHECK(a.r<amber.r*.85f && w.g<white.g*.85f && a.r>amber.r*.45f && w.g>white.g*.45f);
            same(surface,warm);
        } else {
            brighter(a,amber);brighter(w,white);
            brighter(a,prevAmber);brighter(w,prevWhite);brighter(surface,prevWarm);
        }
        CHECK(a.r>a.g && a.g>a.b);
        CHECK(std::max({w.r,w.g,w.b})-std::min({w.r,w.g,w.b})<10.f);
        unchanged();
        prevAmber=a;prevWhite=w;prevWarm=surface;
    }
    barLevel=0x103;
    if(int rc=Frames(3))return rc;
    checkMask(lampAmber,lampWhite);
    same(sample(282),prevAmber);same(sample(358),prevWhite);unchanged();
    const Pixel dark{15.3f,15.3f,17.85f,255};
    barPattern=BarPattern::Night;
    Pixel nearRed=dark,nearBlue=dark;
    for(int level:{0,1,2,3}) {
        barLevel=level;
        if(int rc=Frame())return rc;
        const auto r=sample(282,186),b=sample(358,186),roof=sample(282,222);
        std::printf("  night %d",level);PrintPixel("red halo",r);PrintPixel("blue halo",b);PrintPixel("roof",roof);
        if(!level){same(r,dark);same(b,dark);continue;}
        if(level==1){
            same(r,dark);same(b,dark);
            CHECK(sample(282).r<210 && sample(358).b<210);
            same(roof,dark);continue;
        }
        CHECK(r.r>=nearRed.r+10 && b.b>=nearBlue.b+10);
        CHECK(r.r>r.b+8 && b.b>b.r+8);
        // Glow follows individual saturated LEDs. The gap between lamps
        // and uncoloured roof stay dark, even under a lit detector cell.
        // A saturated channel can still gain intensity on the floating-point
        // swap chain. Neither format should acquire any of the other hues.
        const float core=g.format==DXGI_FORMAT_R16G16B16A16_FLOAT?255.f*(1.f+.17f*(level==3?2.65f:2.f)):255.f;
        same(sample(282),{core,0,0,255});same(sample(358),{0,0,core,255});
        same(sample(294),dark);same(sample(320),dark);same(sample(345),dark);
        same(sample(282,188),dark);same(sample(358,188),dark);
        same(roof,dark);same(sample(282,242),dark);
        same(sample(282,60),dark);
        nearRed=r;nearBlue=b;
    }
    lampsLit=false;
    if(int rc=Frame())return rc;
    same(sample(282,186),dark);same(sample(358,186),dark);same(sample(282,222),dark);
    lampsLit=true;barPattern=BarPattern::Offset;
    if(int rc=Frame())return rc;
    CHECK(sample(282,196).r>dark.r+10);
    same(sample(282,180),dark); // glow moved with the lamp
    same(sample(358,196),dark);
    barPattern=BarPattern::Dark;
    if(int rc=Frames(2))return rc;
    checkMask(0,0);
    same(sample(282),dark);same(sample(358),dark);same(sample(282,204),warm);unchanged();
    barPattern=BarPattern::Yellow;
    if(int rc=Frame())return rc;
    brighter(sample(282),{242.25f,214.2f,30.6f,85});brighter(sample(282,204),warm);
    same(sample(358),dark);unchanged();
    barPattern=BarPattern::White;
    if(int rc=Frame())return rc;
    same(sample(358),prevWhite);same(sample(282),dark);same(sample(282,204),warm);unchanged();
    barPattern=BarPattern::Daylight;
    if(int rc=Frame())return rc;
    same(sample(282),{242.25f,214.2f,30.6f,85});same(sample(320),white);same(sample(358),white);
    if(g.format==DXGI_FORMAT_R16G16B16A16_FLOAT){
        // FP16 can carry light values above 1, including the HUD's 2.5 paper white.
        barPattern=BarPattern::HDR;barLevel=0;
        if(int rc=Frame())return rc;
        const Pixel a=sample(282),w=sample(358);
        barLevel=3;
        if(int rc=Frame())return rc;
        CHECK(sample(282).r>a.r && sample(282).g>a.g);
        CHECK(sample(358).r>w.r && sample(358).b>w.b);
    }
    // Replacing the swap-chain buffers retires the persistent mapping, even
    // with a live projection. The next chain starts on a dark interval.
    barPattern=BarPattern::RedBlue;barLevel=3;
    if(int rc=Frame())return rc;
    checkMask(lampRed,lampBlue);
    REQUIRE_HR(g.swapChain->ResizeBuffers(0,640,360,DXGI_FORMAT_UNKNOWN,0));
    maskAbsent();
    lampsLit=false;
    if(int rc=Frames(3))return rc;
    checkMask(0,0);
    CHECK(!ov::GetStatus().disabled);
    return 0;
}

// After a fault or a refused list the overlay is off; the game must keep presenting and resizing.
void CheckGameKeepsGoing() {
    CHECK(Frames(5) == 0);
    HRESULT hr = g.swapChain->ResizeBuffers(0, 320, 200, DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(hr)) std::printf("  ResizeBuffers after the fault = 0x%08lX\n", static_cast<unsigned long>(hr));
    CHECK(hr == S_OK);
    CHECK(Frames(5) == 0);
}

// The review-fix modes. Runs after the first 10 good frames; returns -1 when the mode is done
// (success decided by CHECKs), 0 to continue with the common checks, >0 on a fatal error.
int ExtraMode(const std::string& mode) {
    if (mode == "drawfault") {  // a fault inside the overlay's own step, not in a callback
        ov::testing::FaultNextFrame();
        if (int rc = Frames(1)) return rc;
        CHECK(ov::GetStatus().disabled);
        CheckGameKeepsGoing();
        return -1;
    }
    if (mode == "closefault") {  // a callback closes the open list: the overlay must not execute it
        CHECK(ov::RegisterPresent(&ClosingCallback, nullptr) == SHVI_OK);
        if (int rc = Frames(1)) return rc;
        CHECK(ov::GetStatus().disabled);
        CheckGameKeepsGoing();
        return -1;
    }
    if (mode == "disable") {  // the core went inert: no drawing, no GPU work, until enabled again
        ov::SetEnabled(false);
        std::uint64_t before = ov::GetStatus().frames;
        if (int rc = Frames(5)) return rc;
        CHECK(ov::GetStatus().frames == before);
        // The readback callback doesn't run while disabled either, so clear the evidence and re-enable.
        ov::SetEnabled(true);
        if (int rc = Frames(3)) return rc;
        CHECK(IsColor(ReadPixel(320, 180), 255, 0, 0, 255));
        CHECK(ov::GetStatus().frames == before + 3);
        return -1;
    }
    if (mode == "screen") {  // items on a quad in the world: a trapezoid, right side farther away
        const float quad[8] = {.25f, .25f, .75f, .375f, .75f, .625f, .25f, .75f};
        g_ticking = false;
        auto show = [&](const float* corners) {
            ov::ProjectScreen(corners);
            g_list->AddArt(shvi::draw::Item::Kind::ScreenBegin, .1f, .1f, .8f, .8f);
            g_list->AddRect(.1f, .1f, .8f, .8f, 0x00FF00FF);
            g_list->AddRect(.5f, .1f, .4f, .8f, 0xFF0000FF);  // right half of the source
            g_list->AddArt(shvi::draw::Item::Kind::ScreenEnd, 0, 0, 0, 0);
            g_list->AddRect(0, 0, .05f, .05f, 0xFF0000FF);    // outside the group: unchanged
            g_list->Publish();
            return Frames(3);
        };
        if (int rc = show(quad)) return rc;
        CHECK(IsColor(ReadPixel(170, 180), 0, 255, 0, 255));  // left edge of the quad
        CHECK(IsColor(ReadPixel(130, 180), 0, 0, 255, 255));  // the plain rectangle would reach here
        CHECK(IsColor(ReadPixel(470, 180), 255, 0, 0, 255));
        CHECK(IsColor(ReadPixel(470, 120), 0, 0, 255, 255));  // above the shorter right side
        CHECK(IsColor(ReadPixel(200, 120), 0, 255, 0, 255));  // inside the taller left side
        // Perspective: the halfway line sits at 2/3 of the width, not at the middle.
        CHECK(IsColor(ReadPixel(360, 180), 0, 255, 0, 255));
        CHECK(IsColor(ReadPixel(385, 180), 255, 0, 0, 255));
        CHECK(IsColor(ReadPixel(8, 5), 255, 0, 0, 255));
        const float behind[8] = {.75f, .25f, .25f, .25f, .25f, .75f, .75f, .75f};
        for (const float* bad : {static_cast<const float*>(nullptr), behind}) {
            if (int rc = show(bad)) return rc;
            CHECK(IsColor(ReadPixel(320, 180), 0, 0, 255, 255));  // no corners: nothing, never a flat copy
            CHECK(IsColor(ReadPixel(8, 5), 255, 0, 0, 255));
        }
        if (int rc = show(quad)) return rc;
        Sleep(200);
        if (int rc = Frames(2)) return rc;
        CHECK(IsColor(ReadPixel(320, 180), 0, 0, 255, 255));  // the script stopped sending corners
        g_ticking = true;
        return -1;
    }
    if (mode == "dash") {  // the radar, the plate reader and the body camera's mark
        g_ticking = false;
        CHECK(SUCCEEDED(g.swapChain->ResizeBuffers(0,1600,900,DXGI_FORMAT_UNKNOWN,0)));
        FlorinidaDashPayload unit{sizeof(unit),.05f,.45f,.775f,.15f,{47,-1},{1,0},35,88,0,-1,{L"KLX 4821",L"9ABC027"},L"KLX 4821",60};
        const auto show=[&]{CHECK(FlorinidaDashUnits(&unit)==1);
            constexpr float dx=1/1920.f,dy=1/1080.f; // placed as in body-cam.inc
            FlorinidaCameraMark(1-153*dx,12*dy,117*dx,105*dy);
            g_list->AddText("2026-12-26 02:48:26 +0300",1-715*dx,27*dy,41*dy/.06f,0xffffffff,0,shvi::draw::kFontMono);
            g_list->AddText("AXON BODY 4 X60A17082",1-715*dx,65*dy,41*dy/.06f,0xffffffff,0,shvi::draw::kFontMono);
            g_list->Publish();return Frames(4);};
        if (int rc = show()) return rc;
        if (g_bmp) CHECK(SaveBmp(g_bmp));
        // Radar units to pixels: 2 px each from (80,405). Windows: front target, rear target, front and rear lock, patrol.
        const auto lit=[](int l,int t,int r,int b,int channel){ // whether a lit segment shows in this part of the unit
            int n=0;
            for(int y=t;y<b;y+=3)for(int x=l;x<r;x+=3){
                const auto c=ReadPixel(UINT(80+(x-18)*2),UINT(405+(y-8)*2));
                const float v[]{float(c.r),float(c.g),float(c.b)};n+=v[channel]>200;
            }
            return n>3;
        };
        CHECK(lit(166,47,242,93,0) && !lit(166,113,242,160,0) && lit(322,47,400,93,0) && !lit(322,113,400,160,0) && lit(440,79,517,126,1));
        unit.locked=-1;
        if (int rc = show()) return rc;
        CHECK(!lit(322,47,400,93,0) && lit(166,47,242,93,0));
        CHECK(!FlorinidaDashUnits(nullptr));unit.size=4;CHECK(!FlorinidaDashUnits(&unit));
        g_ticking = true;
        return -1;
    }
    if (mode == "points") {  // icons over places in the world, sent by the script every frame
        g_ticking = false;
        g_list->Publish();  // an empty HUD
        const FlorinidaPoint icons[] = {{.15f, .5f, .3f, 1.f, FlorinidaPointClock}, {.33f, .5f, .3f, 1.f, FlorinidaPointPistol},
            {.5f, .5f, .3f, 1.f, FlorinidaPointShirt}, {.5f, .15f, .2f, 1.f, FlorinidaPointEvidence}, {.67f, .5f, .3f, 1.f, FlorinidaPointCar}, {.85f, .5f, .3f, 1.f, FlorinidaPointWrench},
            {NAN, .5f, .3f, 1.f, FlorinidaPointClock}, {.8f, .15f, .2f, 1.f, FlorinidaPointAlert}};
        ov::ProjectPoints(icons, 8);
        if (int rc = Frames(1)) return rc;
        if (g_bmp) CHECK(SaveBmp(g_bmp));
        CHECK(IsColor(ReadPixel(320, 190), 244, 242, 236, 255));  // the shirt
        CHECK(IsColor(ReadPixel(320, 135), 16, 29, 54, 255));     // its disc
        CHECK(IsColor(ReadPixel(265, 60), 0, 0, 255, 255));
        ov::ProjectPoints(nullptr, 0);
        if (int rc = Frames(1)) return rc;
        CHECK(IsColor(ReadPixel(320, 190), 0, 0, 255, 255));
        ov::ProjectPoints(icons, 5);
        Sleep(200);
        if (int rc = Frames(1)) return rc;
        CHECK(IsColor(ReadPixel(320, 190), 0, 0, 255, 255));  // the script stopped sending them
        g_ticking = true;
        return -1;
    }
    if (mode == "stale") {  // ticks stop: the last frame must not stay on screen
        g_ticking = false;
        Sleep(static_cast<DWORD>(ov::kStaleFrameMs) + 200);
        if (int rc = Frames(2)) return rc;
        Pixel c = ReadPixel(320, 180);
        if (!IsColor(c, 0, 0, 255, 255)) PrintPixel("centre with ticks stopped", c);
        CHECK(IsColor(c, 0, 0, 255, 255));
        g_ticking = true;
        if (int rc = Frames(2)) return rc;
        CHECK(IsColor(ReadPixel(320, 180), 255, 0, 0, 255));
        return -1;
    }
    if (mode == "recreate") {  // the game replaces its swap chain (new address); the old one stops presenting
        IDXGISwapChain3* second = nullptr;
        if (int rc = SecondSwapChain(&second)) return rc;
        IDXGISwapChain3* first = g.swapChain;
        g.swapChain = second;
        if (int rc = Frames(70)) return rc;
        ov::Status st = ov::GetStatus();
        CHECK(st.attached && !st.disabled && st.width == 320 && st.height == 200);
        Pixel c = ReadPixel(160, 100);
        if (!IsColor(c, 255, 0, 0, 255)) PrintPixel("centre on the new swap chain", c);
        CHECK(IsColor(c, 255, 0, 0, 255));
        first->Release();
        return -1;
    }
    return 0;
}

// Test only: the last read-back frame (RGBA8) as a 24-bit bottom-up BMP, for visual review.
bool SaveBmp(const char* path) {
    DXGI_SWAP_CHAIN_DESC1 d{};
    g.swapChain->GetDesc1(&d);
    if (!g.readback || g.format != DXGI_FORMAT_R8G8B8A8_UNORM || !path) return false;
    void* mem = nullptr;
    D3D12_RANGE range{0, static_cast<SIZE_T>(g.readbackSize)};
    if (FAILED(g.readback->Map(0, &range, &mem))) return false;
    const UINT w = d.Width, h = d.Height, stride = (w * 3 + 3) & ~3u;
    BITMAPFILEHEADER fh{};
    BITMAPINFOHEADER ih{};
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof(fh) + sizeof(ih);
    fh.bfSize = fh.bfOffBits + stride * h;
    ih.biSize = sizeof(ih);
    ih.biWidth = LONG(w);
    ih.biHeight = LONG(h);
    ih.biPlanes = 1;
    ih.biBitCount = 24;
    ih.biSizeImage = stride * h;
    FILE* f = nullptr;
    bool ok = !fopen_s(&f, path, "wb") && f;
    if (ok) {
        ok = fwrite(&fh, sizeof(fh), 1, f) == 1 && fwrite(&ih, sizeof(ih), 1, f) == 1;
        std::vector<std::uint8_t> row(stride, 0);
        for (UINT y = h; ok && y-- > 0;) {
            const auto* src = static_cast<const std::uint8_t*>(mem) + g.footprint.Offset + y * g.footprint.Footprint.RowPitch;
            for (UINT x = 0; x < w; ++x) { row[x*3] = src[x*4+2]; row[x*3+1] = src[x*4+1]; row[x*3+2] = src[x*4]; }
            ok = fwrite(row.data(), 1, stride, f) == stride;
        }
        ok = fclose(f) == 0 && ok;
    }
    D3D12_RANGE none{0, 0};
    g.readback->Unmap(0, &none);
    if (ok) std::printf("  saved %s (%ux%u)\n", path, w, h);
    return ok;
}

// 0.8.0 wheel: the real export, the shared sector mapping, then pixels at R-relative positions.
int RadialPixels() {
    constexpr float kPi = 3.14159265358979f;
    // api.h mapping: 12 o'clock first, clockwise, centred on each direction; dead zone and NaN select nothing.
    CHECK(FlorinidaRadialSector(0,-1,.2f)==0 && FlorinidaRadialSector(1,0,.2f)==2 &&
          FlorinidaRadialSector(0,1,.2f)==4 && FlorinidaRadialSector(-1,0,.2f)==6);
    CHECK(FlorinidaRadialSector(1,-1,.2f)==1 && FlorinidaRadialSector(-1,-1,.2f)==7 && FlorinidaRadialSector(-.01f,-1,.2f)==0);
    const float edge=kPi/8;
    CHECK(FlorinidaRadialSector(std::sin(edge-.01f),-std::cos(edge-.01f),.2f)==0);
    CHECK(FlorinidaRadialSector(std::sin(edge+.01f),-std::cos(edge+.01f),.2f)==1);
    CHECK(FlorinidaRadialSector(.1f,.1f,.2f)==-1 && FlorinidaRadialSector(NAN,0,.2f)==-1);

    // Refused payloads queue nothing.
    const auto pending=g_list->Pending();
    CHECK(FlorinidaRadial(nullptr)==0);
    auto bad=RadialExample(); bad.version=2; CHECK(FlorinidaRadial(&bad)==0);
    bad=RadialExample(); bad.size=sizeof(bad)-1; CHECK(FlorinidaRadial(&bad)==0);
    CHECK(g_list->Pending()==pending);
    // Unterminated text stays inside its array; out-of-range selection and icon are dropped.
    bad=RadialExample();
    for(auto& ch:bad.context) ch=L'W';
    for(auto& ch:bad.slots[3].label) ch=L'x';
    bad.selected=9; bad.slots[1].icon=99;
    g_list->Clear();
    CHECK(FlorinidaRadial(&bad)==1);
    g_list->Publish();
    {
        const auto front=g_list->Front();
        const bool one=front->size()==1 && front->front().kind==shvi::draw::Item::Kind::Radial && front->front().radial;
        CHECK(one);
        if(one){
            const auto& w=*front->front().radial;
            CHECK(w.context.size()==32 && w.slots[3].label.size()==32 && w.selected==-1 && w.slots[1].icon==0);
            CHECK(w.slots[0].label=="Request ID" && w.slots[0].enabled && w.target=="Driver" && w.title.empty());
        }
    }
    g_list->Clear();

    radialScene=true;radialFoot=false;radialSelected=2;radialDisabled=6;
    if(int rc=Frames(3)) return rc;
    DXGI_SWAP_CHAIN_DESC1 d{};
    float R=0,m=0;
    auto measure=[&]{g.swapChain->GetDesc1(&d);m=float((std::min)(d.Width,d.Height));R=m*.32f;};
    auto spot=[&](float deg,float rho,UINT& x,UINT& y){
        const float a=deg*kPi/180;
        x=UINT(std::lround(d.Width*.5f+std::sin(a)*rho*R));y=UINT(std::lround(d.Height*.5f-std::cos(a)*rho*R));
    };
    auto polar=[&](float deg,float rho){UINT x,y;spot(deg,rho,x,y);return ReadPixel(x,y);};
    // Brightest pixel (by its weakest channel) in a box: white glyphs and labels read near 255.
    auto brightest=[&](float cx,float cy,float hw,float hh){
        float best=0;
        for(LONG y=LONG(cy-hh);y<=LONG(cy+hh);++y)for(LONG x=LONG(cx-hw);x<=LONG(cx+hw);++x){
            if(x<0 || y<0 || x>=LONG(d.Width) || y>=LONG(d.Height))continue;
            const Pixel p=ReadPixel(UINT(x),UINT(y));
            best=(std::max)(best,(std::min)({p.r,p.g,p.b}));
        }
        return best;
    };
    auto slotInk=[&](float deg){UINT x,y;spot(deg,.745f,x,y);return brightest(float(x),float(y),.14f*R,.14f*R);};
    auto report=[](const char* what,const Pixel& p,bool ok){if(!ok)PrintPixel(what,p);return ok;};
    auto isBlue=[](const Pixel& p){return p.b>p.r+100 && p.b>150;};
    auto isSlot=[](const Pixel& p){return p.r<90 && p.g<90 && p.b<90 && p.b>=p.r;};
    auto isGrey=[](const Pixel& p){return IsColor(p,128,128,128,255);};
    measure();
    const float arcRho=1-(std::max)(2.f,R*.028f)*.5f/R;

    // Fill samples sit 19 degrees off a slot's axis at 0.56R: inside the slot, clear of its glyph and label.
    const Pixel outside=polar(0,1.2f),selected=polar(90+19,.56f),normal=polar(180+19,.56f),muted=polar(270+19,.56f);
    const Pixel gold=polar(90+12,arcRho),gap=polar(22.5f,.80f),hub=polar(180,.36f),pointer=polar(90,.445f);
    CHECK(report("outside the wheel",outside,isGrey(outside)) && isGrey(ReadPixel(5,5)));
    CHECK(report("selected slot",selected,isBlue(selected)));
    CHECK(report("normal slot",normal,isSlot(normal)));
    CHECK(report("muted slot",muted,muted.r>normal.r+15 && muted.r<110 && !isBlue(muted)));
    CHECK(report("gold arc",gold,gold.r>180 && gold.g>140 && gold.r>gold.b+50));
    CHECK(report("slot gap",gap,gap.r>95));
    CHECK(report("hub",hub,hub.b>hub.r && hub.r<40 && hub.b<70));
    CHECK(report("pointer",pointer,(std::min)({pointer.r,pointer.g,pointer.b})>200));

    // Selection moves: slot 0 now blue with the gold arc and pointer, slot 2 back to the normal fill.
    radialSelected=0;
    if(int rc=Frames(2)) return rc;
    const Pixel now0=polar(19,.56f),now2=polar(90+19,.56f),gold0=polar(12,arcRho),pointer0=polar(0,.445f);
    CHECK(report("slot 0 selected",now0,isBlue(now0)));
    CHECK(report("slot 2 released",now2,isSlot(now2)));
    CHECK(report("gold arc on slot 0",gold0,gold0.r>180 && gold0.g>140));
    CHECK(report("pointer on slot 0",pointer0,(std::min)({pointer0.r,pointer0.g,pointer0.b})>200));
    // No selection: no blue slot, no pointer (the hub-to-ring gap shows the scene).
    radialSelected=-1;
    if(int rc=Frames(2)) return rc;
    const Pixel none0=polar(19,.56f),nonePointer=polar(0,.445f);
    CHECK(report("slot 0 unselected",none0,isSlot(none0)) && !isBlue(polar(90+19,.56f)));
    CHECK(report("no pointer",nonePointer,(std::min)({nonePointer.r,nonePointer.g,nonePointer.b})<200));

    // Another size: the same wheel scaled to the shorter side, large enough for strict ink checks.
    radialSelected=0;
    CHECK(SUCCEEDED(g.swapChain->ResizeBuffers(0,1600,900,DXGI_FORMAT_UNKNOWN,0)));
    if(int rc=Frames(3)) return rc;
    measure();
    const Pixel bigHub=polar(180,.36f),bigSelected=polar(19,.56f),bigOutside=polar(0,1.2f),bigNormal=polar(180+19,.56f);
    CHECK(report("hub 1600x900",bigHub,bigHub.b>bigHub.r && bigHub.r<40));
    CHECK(report("selected 1600x900",bigSelected,isBlue(bigSelected)));
    CHECK(report("normal 1600x900",bigNormal,isSlot(bigNormal)));
    CHECK(report("outside 1600x900",bigOutside,isGrey(bigOutside)));
    // Glyph and label ink: white on enabled slots (selected included), muted on the disabled one.
    for(int i=0;i<8;++i){
        const float ink=slotInk(i*45.f);
        const bool ok=i==radialDisabled?ink<190:ink>200;
        if(!ok)std::printf("  slot %d ink %.1f\n",i,ink);
        CHECK(ok);
    }
    // Two-tone icons: a solid worn-white body with uniform blue, gold and navy parts inside each slot's icon box.
    // The muted slot keeps none of the full-strength colours.
    {
        auto count=[&](int slot,int r,int g8,int b){
            UINT x,y;spot(slot*45.f,.745f,x,y);
            int n=0;
            for(LONG py=LONG(y-.17f*R);py<=LONG(y+.09f*R);++py)for(LONG px=LONG(x-.12f*R);px<=LONG(x+.12f*R);++px){
                const Pixel p=ReadPixel(UINT(px),UINT(py));
                n+=std::fabs(p.r-r)<5 && std::fabs(p.g-g8)<5 && std::fabs(p.b-b)<5;
            }
            return n;
        };
        for(int i=0;i<8;++i){
            const int white=count(i,244,242,236),accent=count(i,224,169,46)+count(i,142,163,196);
            const bool ok=i==radialDisabled?white+accent<8:white>150 && accent>60;
            if(!ok)std::printf("  slot %d icon white %d accent %d\n",i,white,accent);
            CHECK(ok);
        }
        const int blue=count(0,142,163,196),navy=count(0,22,40,74);
        if(blue<=60 || navy<=60)std::printf("  id card blue %d navy %d\n",blue,navy);
        CHECK(blue>60 && navy>60);
    }
    // Gold context text in the upper hub, and the footer below the wheel.
    {
        const float cx=d.Width*.5f,cy=d.Height*.5f-R*.43f*.42f;
        bool found=false;
        for(LONG y=LONG(cy-R*.05f);y<=LONG(cy+R*.05f) && !found;++y)
            for(LONG x=LONG(cx-R*.3f);x<=LONG(cx+R*.3f) && !found;++x){
                const Pixel p=ReadPixel(UINT(x),UINT(y));
                found=p.r>150 && p.r>p.b+40;
            }
        CHECK(found);
        const float fy=d.Height*.5f+R+m*.045f;
        const float footer=brightest(d.Width*.5f,fy,m*.15f,m*.02f);
        if(footer<=180)std::printf("  footer ink %.1f\n",footer);
        CHECK(footer>180);
    }

    // Optional screenshots for review: the approved traffic example, then the on-foot set.
    radialDisabled=-1;
    if(g_bmp){
        if(int rc=Frames(2)) return rc;
        CHECK(SaveBmp(g_bmp));
    }
    if(g_bmpFoot){
        radialFoot=true;
        if(int rc=Frames(2)) return rc;
        CHECK(SaveBmp(g_bmpFoot));
        radialFoot=false;
    }
    if(g_bmpK9){
        const int savedSelected=radialSelected;
        radialK9=true;radialSelected=0;
        if(int rc=Frames(2)) return rc;
        CHECK(SaveBmp(g_bmpK9));
        radialK9=false;radialSelected=savedSelected;
    }
    if(g_bmpRest){
        radialRest=true;
        if(int rc=Frames(2)) return rc;
        CHECK(SaveBmp(g_bmpRest));
        radialRest=false;
    }
    radialScene=false;
    return 0;
}

int Run(const std::string& mode) {
    // The radial mode goes through the real export, which feeds the process draw list.
    shvi::draw::DrawList local;
    shvi::draw::DrawList& list = mode == "radial" || mode == "dash" ? shvi::draw::List() : local;
    const bool late = mode == "late";
    if (mode == "fp16" || mode=="photo-fp16" || mode=="bar-fp16") g.format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    if(mode=="photo-r10" || mode=="bar-r10") g.format=DXGI_FORMAT_R10G10B10A2_UNORM;
    if(mode=="photo-bgra" || mode=="bar-bgra") g.format=DXGI_FORMAT_B8G8R8A8_UNORM;

    ov::Slots slots = ov::VtableSlots();
    CHECK(slots.scPresent == 8);
    CHECK(slots.scResizeBuffers == 13);

    if (late) {
        if (int rc = CreateGpu()) return rc;
    }
    if (!ov::Install(&list)) { std::printf("  FATAL Install failed\n"); return 1; }
    if (!late) {
        if (int rc = CreateGpu()) return rc;
    }

    g_list = &list;
    if (mode == "fault") CHECK(ov::RegisterPresent(&FaultingCallback, nullptr) == SHVI_OK);
    CHECK(ov::RegisterPresent(&ReadbackCallback, nullptr) == SHVI_OK);
    if(mode.rfind("bar",0)==0)return BarPixels();
    if(mode=="radial")return RadialPixels();
    if(mode.rfind("photo",0)==0) {
        bool fp=g.format==DXGI_FORMAT_R16G16B16A16_FLOAT;
        float middle=fp?.5f:128.f, red=fp?2.5f:255.f, epsilon=fp?.02f:2.f;
        auto expect=[&](float r,float green){
            DXGI_SWAP_CHAIN_DESC1 d{};g.swapChain->GetDesc1(&d);
            auto p=ReadPixel(d.Width/2,d.Height/2);
            bool ok=std::fabs(p.r-r)<epsilon && std::fabs(p.g-green)<epsilon && std::fabs(p.b)<epsilon;
            if(!ok) PrintPixel("portrait",p);
            CHECK(ok);
        };
        photoToken=1;validCrop=true;
        if(int rc=Frames(3)) return rc;
        expect(0,middle); // scene pixels before the red menu drew over the source, ignored game alpha
        validCrop=false;greenSubject=false;
        if(int rc=Frame()) return rc;
        expect(0,middle); // a fresh game frame must not change a frozen photo
        photoToken=2;
        if(int rc=Frame()) return rc;
        expect(red,0); // no usable crop yet: only the card's underlying placeholder
        validCrop=true;
        if(int rc=Frame()) return rc;
        expect(middle,0); // different token, different subject
        validCrop=false; photoToken=1;
        if(int rc=Frame()) return rc;
        expect(red,0); // retired subject cannot be replayed as the new one
        validCrop=true;greenSubject=true;
        if(int rc=Frame()) return rc;
        expect(0,middle);
        CHECK(SUCCEEDED(g.swapChain->ResizeBuffers(0,320,200,DXGI_FORMAT_UNKNOWN,0)));
        validCrop=false;
        if(int rc=Frame()) return rc;
        expect(red,0);
        validCrop=true;
        if(int rc=Frame()) return rc;
        expect(0,middle);
        photoToken=7;validCrop=false;greenSubject=true;
        CHECK(ov::RequestPortrait(7)!=7);
        if(int rc=Frame())return rc;
        CHECK(ov::RequestPortrait(0)==7);
        greenSubject=false;
        if(int rc=Frame())return rc;
        expect(0,middle);
        return 0;
    }

    if (int rc = Frames(10)) return rc;
    if (int rc = ExtraMode(mode)) return rc < 0 ? 0 : rc;
    ov::Status st = ov::GetStatus();
    CHECK(st.attached);
    CHECK(!st.disabled);
    CHECK(st.source == (late ? ov::QueueSource::ExecuteFallback : ov::QueueSource::Creation));
    CHECK(st.width == 640 && st.height == 360 && st.format == static_cast<std::uint32_t>(g.format));
    CHECK(st.frames >= 10);

    Pixel centre = ReadPixel(320, 180), corner = ReadPixel(5, 5);
    if (g.format == DXGI_FORMAT_R16G16B16A16_FLOAT) {
        PrintPixel("fp16 centre", centre);
        CHECK(std::fabs(centre.r - 2.5f) < 0.05f && std::fabs(centre.g) < 0.05f && std::fabs(centre.b) < 0.05f);
        CHECK(std::fabs(corner.r) < 0.05f && std::fabs(corner.b - 1.0f) < 0.05f);
    } else {
        const Pixel shell = ReadPixel(31,199), crest = ReadPixel(555,176);
        const Pixel paper=ReadPixel(240,28);
        CHECK(paper.r>160 && paper.g>180 && paper.b>150);
        CHECK(shell.r > 20 && std::fabs(shell.r-shell.b) < 35);
        // The handset resource leaves the world visible beside the antenna.
        // The sample messages must never show through an empty live LCD.
        CHECK(IsColor(ReadPixel(78,70),0,0,255,255));
        const auto antenna=ReadPixel(33,70);
        CHECK(antenna.r>20 && antenna.r<140 && std::fabs(antenna.r-antenna.b)<35);
        CHECK(IsColor(ReadPixel(77,240),28,32,37,255));
        const auto bezel=ReadPixel(320,86);
        CHECK(bezel.r<25 && bezel.g<25 && bezel.b<30);
        CHECK(IsColor(ReadPixel(320,95),255,0,0,255));
        // At 640x360 the seal occupies a 128px square starting at (499,112).
        // Check the gold rim as well as the central shield to catch BGR swaps.
        CHECK(IsColor(ReadPixel(502,118),0,0,255,255));
        const Pixel rim=ReadPixel(516,176);
        if(rim.r<=rim.b || crest.b<=crest.r){PrintPixel("gold rim",rim);PrintPixel("shield",crest);}
        CHECK(rim.r>175 && rim.g>105 && rim.g<200 && rim.b<90);
        CHECK(crest.b>crest.r && crest.g>crest.r && crest.r>60);
        if (!IsColor(centre, 255, 0, 0, 255)) PrintPixel("centre", centre);
        if (!IsColor(corner, 0, 0, 255, 255)) PrintPixel("corner", corner);
        CHECK(IsColor(centre, 255, 0, 0, 255));
        CHECK(IsColor(corner, 0, 0, 255, 255));
    }

    if (mode == "fault") {
        CHECK(ov::UnregisterPresent(&FaultingCallback, nullptr) == SHVI_E_INVALID_ARG);  // already dropped
        return 0;
    }

    // Keep count and format, as games do. Fails if anyone still holds a back buffer reference.
    HRESULT hr = g.swapChain->ResizeBuffers(0, 320, 200, DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(hr)) std::printf("  ResizeBuffers = 0x%08lX\n", static_cast<unsigned long>(hr));
    CHECK(hr == S_OK);
    if (SUCCEEDED(hr)) {
        if (int rc = Frames(10)) return rc;
        st = ov::GetStatus();
        CHECK(st.width == 320 && st.height == 200 && !st.disabled);
        centre = ReadPixel(160, 100);
        if (g.format == DXGI_FORMAT_R16G16B16A16_FLOAT) {
            CHECK(std::fabs(centre.r - 2.5f) < 0.05f);
        } else {
            if (!IsColor(centre, 255, 0, 0, 255)) PrintPixel("centre after resize", centre);
            CHECK(IsColor(centre, 255, 0, 0, 255));
            CHECK(IsColor(ReadPixel(38,129),28,32,37,255));
        }
    }
    CHECK(ov::UnregisterPresent(&ReadbackCallback, nullptr) == SHVI_OK);
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    std::string mode = argc > 1 ? argv[1] : "early";
    static const char* modes[] = {"early", "late", "fp16", "fault", "drawfault", "closefault", "disable", "stale",
                                  "recreate","photo","photo-bgra","photo-fp16","photo-r10",
                                  "bar","bar-bgra","bar-r10","bar-fp16","radial","screen","points","dash"};
    if (std::find(std::begin(modes), std::end(modes), mode) == std::end(modes)) {
        std::printf("usage: shvi_overlay_warp");
        for(auto choice:modes)std::printf(" %s",choice);
        std::printf("\n");
        return 2;
    }
    if ((mode == "radial" || mode == "points" || mode == "dash") && argc > 2) g_bmp = argv[2];      // test only: optional screenshots
    if (mode == "radial" && argc > 3) g_bmpFoot = argv[3];
    if (mode == "radial" && argc > 4) g_bmpK9 = argv[4];
    if (mode == "radial" && argc > 5) g_bmpRest = argv[5];
    int rc = Run(mode);
    std::printf("%s: %s (%d failed checks)\n", mode.c_str(), rc || g_failed ? "FAIL" : "PASS", g_failed);
    return rc || g_failed ? 1 : 0;
}
