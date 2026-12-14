// The supplied photo is a resource in both the HUD and the offline WARP test.
// Decode once per UI context. The atlas owns the texture across swap-chain resizes.
static ImFontAtlasRectId LoadHudArt(ImFontAtlas& atlas, int resource) {
    using Microsoft::WRL::ComPtr;
    constexpr auto missing = ImFontAtlasRectId_Invalid;
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&LoadHudArt), &module)) return missing;
    HRSRC res = FindResourceW(module, MAKEINTRESOURCEW(resource), RT_RCDATA);
    if (!res) return missing;
    auto* bytes = static_cast<BYTE*>(LockResource(LoadResource(module, res)));
    if (!bytes) return missing;
    struct Apartment {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        ~Apartment() { if (SUCCEEDED(hr)) CoUninitialize(); }
    } com;
    if (FAILED(com.hr) && com.hr != RPC_E_CHANGED_MODE) return missing;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICBitmapSource> rgba;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromMemory(bytes, SizeofResource(module, res))) ||
        FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame))) return missing;

    // At 1440p the 228 px source crop fills 535 px. Use a cubic reconstruction
    // once, before the GPU's bilinear sampler. Keep the live screen at display resolution.
    const bool handset = resource == 101;
    constexpr int scale=3;
    const WICRect crop=handset ? WICRect{186,18,228,564} : WICRect{0,0,512,512};
    const int w=handset ? crop.Width*scale : 128, h=handset ? crop.Height*scale : 128;
    ComPtr<IWICBitmapClipper> clip;
    ComPtr<IWICBitmapScaler> scaled;
    std::vector<BYTE> pixels(w*h*4);
    if (FAILED(factory->CreateBitmapClipper(&clip)) || FAILED(clip->Initialize(frame.Get(), &crop)) ||
        FAILED(factory->CreateBitmapScaler(&scaled)) ||
        FAILED(scaled->Initialize(clip.Get(),w,h,handset ? WICBitmapInterpolationModeCubic : WICBitmapInterpolationModeFant)) ||
        // The scaler can return premultiplied BGRA even for an RGBA source.
        FAILED(WICConvertBitmapSource(GUID_WICPixelFormat32bppRGBA, scaled.Get(), &rgba)) ||
        FAILED(rgba->CopyPixels(nullptr,w*4,static_cast<UINT>(pixels.size()),pixels.data())) ||
        atlas.TexDesiredFormat != ImTextureFormat_RGBA32) return missing;
    ImFontAtlasRect rect;
    auto id = atlas.AddCustomRect(w,h,&rect);
    if (id == missing) return missing;
    atlas.TexPixelsUseColors = true;
    for (int y=0; y<h; ++y) {
        auto* row = static_cast<ImU32*>(atlas.TexData->GetPixelsAt(rect.x,rect.y+y));
        for (int x=0; x<w; ++x) {
            const BYTE* p = pixels.data()+4*(y*w+x);
            if (!handset) {
                row[x]=IM_COL32(p[0],p[1],p[2],p[3]);
                continue;
            }
            // Cover the sample contacts, including their edges under bilinear filtering.
            if (x>=45*scale && x<183*scale && y>=256*scale && y<486*scale) {
                row[x]=IM_COL32(28,32,37,255);
                continue;
            }
            // Key the white studio background. Unblend edge pixels to avoid a white fringe at night.
            // Use the dark housing colour only near the white backdrop, preserving
            // the silver trim and the small highlights inside the photo.
            const auto white=[&](int i,int j) {
                return i<0 || i>=w || j<0 || j>=h || pixels[4*(j*w+i)+1]>=248;
            };
            const int r=scale*2;
            const bool edge=white(x-r,y)||white(x+r,y)||white(x,y-r)||white(x,y+r);
            const int alpha=std::clamp((250-int(p[1]))*255/(edge?192:90),0,255);
            auto channel=[&](int v) { return alpha ? std::clamp(255-(255-v)*255/alpha,0,255) : 36; };
            row[x]=IM_COL32(channel(p[0]),channel(p[1]),channel(p[2]),alpha);
        }
    }
    return id;
}

static void DrawHandset(Chain& c,ImDrawList* dl,float x,float y,float w,float h) {
    auto& atlas = *ImGui::GetIO().Fonts;
    ImFontAtlasRect rect;
    // Adding a glyph may have repacked the atlas since the previous frame.
    if (c.handset!=ImFontAtlasRectId_Invalid && atlas.GetCustomRect(c.handset,&rect))
        dl->AddImage(atlas.TexRef,{x,y},{x+w,y+h},rect.uv0,rect.uv1);
    else
        dl->AddRectFilled({x+.15f*w,y+.43f*h},{x+.85f*w,y+.91f*h},IM_COL32(24,27,31,255),.045f*w);
}
