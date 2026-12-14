// Capture on the same direct queue as Present. Keep a small opaque portrait on
// the GPU and copy only the requested region of the incoming scene.
D3D12_GPU_DESCRIPTOR_HANDLE PortraitGpu(const Chain& c, UINT index) {
    auto h=c.srvHeap->GetGPUDescriptorHandleForHeapStart();
    h.ptr+=UINT64(index)*c.srvSize;
    return h;
}
void PortraitSrv(const Chain& c,ID3D12Resource* texture,UINT index) {
    auto h=c.srvHeap->GetCPUDescriptorHandleForHeapStart();
    h.ptr+=SIZE_T(index)*c.srvSize;
    c.device->CreateShaderResourceView(texture,nullptr,h);
}
bool PortraitTexture(Chain& c,UINT w,UINT h,DXGI_FORMAT format,D3D12_RESOURCE_FLAGS flags,ID3D12Resource** out) {
    D3D12_HEAP_PROPERTIES heap{D3D12_HEAP_TYPE_DEFAULT};
    D3D12_RESOURCE_DESC d{};
    d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    d.Width=w; d.Height=h; d.DepthOrArraySize=1; d.MipLevels=1; d.Format=format;
    d.SampleDesc.Count=1; d.Flags=flags;
    return SUCCEEDED(c.device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&d,
                        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,nullptr,IID_PPV_ARGS(out)));
}
constexpr UINT portraitWidth=192,portraitHeight=240;
bool PortraitResources(Chain& c,UINT w,UINT h) {
    if(!BuildBlitPipeline(c,Blit::Photo)) return false;
    if(!c.portraitRtv) {
        D3D12_DESCRIPTOR_HEAP_DESC d{D3D12_DESCRIPTOR_HEAP_TYPE_RTV,1};
        if(FAILED(c.device->CreateDescriptorHeap(&d,IID_PPV_ARGS(&c.portraitRtv)))) return false;
    }
    if(!c.portrait) {
        if(!PortraitTexture(c,portraitWidth,portraitHeight,DXGI_FORMAT_R8G8B8A8_UNORM,
                            D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,&c.portrait)) return false;
        c.device->CreateRenderTargetView(c.portrait,nullptr,c.portraitRtv->GetCPUDescriptorHandleForHeapStart());
        PortraitSrv(c,c.portrait,kSrvDescriptors-1);
    }
    if(c.cropTexture) {
        const auto existing=c.cropTexture->GetDesc();
        if(existing.Width==w && existing.Height==h) return true;
        // Only the source descriptor changes. Prior command lists may still reference it.
        WaitAll(c);
        SafeRelease(c.cropTexture);
    }
    if(!PortraitTexture(c,w,h,c.format,D3D12_RESOURCE_FLAG_NONE,&c.cropTexture)) return false;
    PortraitSrv(c,c.cropTexture,kSrvDescriptors-2);
    return true;
}
void CapturePortrait(Chain& c,ID3D12Resource* scene,const draw::Item& it) {
    if(it.token!=c.requestedPortrait) {
        c.capturedPortrait=0;
        c.requestedPortrait=it.token;
    }
    if(!it.token || c.capturedPortrait==it.token || !(it.cropW>0 && it.cropH>0)) return;
    const float right=it.cropX+it.cropW,bottom=it.cropY+it.cropH;
    if(!std::isfinite(it.cropX) || !std::isfinite(it.cropY) || !std::isfinite(right) || !std::isfinite(bottom)) return;
    const auto edge=[](float t,UINT size){return UINT(std::clamp(t,0.f,1.f)*size+.5f);};
    D3D12_BOX box{edge(it.cropX,c.width),edge(it.cropY,c.height),0,edge(right,c.width),edge(bottom,c.height),1};
    if(box.right<=box.left || box.bottom<=box.top || !PortraitResources(c,box.right-box.left,box.bottom-box.top)) return;
    D3D12_RESOURCE_BARRIER starts[]{
        Transition(scene,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE),
        Transition(c.cropTexture,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST)};
    c.list->ResourceBarrier(2,starts);
    D3D12_TEXTURE_COPY_LOCATION dst{c.cropTexture,D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
    D3D12_TEXTURE_COPY_LOCATION src{scene,D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
    c.list->CopyTextureRegion(&dst,0,0,0,&src,&box);
    D3D12_RESOURCE_BARRIER blit[]{
        Transition(scene,D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET),
        Transition(c.cropTexture,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE),
        Transition(c.portrait,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET)};
    c.list->ResourceBarrier(3,blit);
    auto rtv=c.portraitRtv->GetCPUDescriptorHandleForHeapStart();
    c.list->OMSetRenderTargets(1,&rtv,FALSE,nullptr);
    D3D12_VIEWPORT view{0,0,float(portraitWidth),float(portraitHeight),0,1};
    D3D12_RECT scissor{0,0,portraitWidth,portraitHeight};
    c.list->RSSetViewports(1,&view); c.list->RSSetScissorRects(1,&scissor);
    c.list->SetDescriptorHeaps(1,&c.srvHeap);
    c.list->SetGraphicsRootSignature(c.compositeRoot);
    c.list->SetPipelineState(c.portraitPso);
    c.list->SetGraphicsRootDescriptorTable(0,PortraitGpu(c,kSrvDescriptors-2));
    c.list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c.list->DrawInstanced(3,1,0,0);
    auto end=Transition(c.portrait,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    c.list->ResourceBarrier(1,&end);
    c.capturedPortrait=it.token;
    SHVI_LOG("overlay: ID portrait token %llu captured, source crop %u x %u",
             static_cast<unsigned long long>(it.token),box.right-box.left,box.bottom-box.top);
}
