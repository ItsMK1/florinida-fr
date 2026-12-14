// Reuse the same default-heap textures on the overlay's ordered direct queue.
// The copy box and draw scissors move, the descriptors never move until resize.
constexpr UINT barCropSlot=kSrvDescriptors-4,barMaskSlot=kSrvDescriptors-3;
constexpr UINT maxBarWidth=1024,maxBarHeight=640;
void ReportBar(BarSamples& s) {
    if(!s.count)return;
    SHVI_LOG("overlay: roof level %u%s / span %.1f radius %.1f px / samples %u / dark %u / red %u blue %u amber %u white %u",
             s.level&~0x100u,(s.level&0x100u)?" Scene":"",s.span,s.radius,s.count,s.dark,s.hit[0],s.hit[1],s.hit[2],s.hit[3]);
    s.count=s.dark=0;
    for(auto& hits:s.hit)hits=0;
    s.nextReport=GetTickCount64()+4000;
}
void ReadBar(Chain& c,unsigned level) {
    auto& s=c.barSamples;
    if(s.pending) {
        const auto done=c.fence->GetCompletedValue();
        if(done<s.pending || done==UINT64_MAX)return;
        s.pending=0;
        D3D12_RANGE read{0,64},none{};
        void* raw=nullptr;
        if(SUCCEEDED(s.data->Map(0,&read,&raw))) {
            auto* values=static_cast<const unsigned char*>(raw);
            // Timestamp the source projection, never the completion of a late read.
            if(TryAcquireSRWLockExclusive(&barLock)){
                if(s.projectedAt && s.level==projectedBar.level && s.projectedAt>=barStart && s.level){
                    std::memcpy(lampPixels,values,sizeof(lampPixels));
                    lampTime=s.projectedAt;
                }
                ReleaseSRWLockExclusive(&barLock);
            }
            bool any=false;
            for(int channel=0;channel<4;++channel) {
                for(int i=0;i<16;++i)if(values[4*i+channel]){
                    ++s.hit[channel];any=true;break;
                }
            }
            s.data->Unmap(0,&none);
            ++s.count;
            if(!any)++s.dark;
        }
    }
    if(s.level!=level || GetTickCount64()>=s.nextReport)ReportBar(s);
}
bool BarResources(Chain& c) {
    if(c.barFailed)return false;
    if(c.barRtv)return true;
    D3D12_DESCRIPTOR_HEAP_DESC desc{D3D12_DESCRIPTOR_HEAP_TYPE_RTV,1};
    if(!BuildBlitPipeline(c,Blit::Detect) || !BuildBlitPipeline(c,Blit::Enhance) ||
       !PortraitTexture(c,std::min(c.width,maxBarWidth),std::min(c.height,maxBarHeight),
                        c.format,D3D12_RESOURCE_FLAG_NONE,&c.barCrop) ||
       !PortraitTexture(c,16,1,DXGI_FORMAT_R8G8B8A8_UNORM,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,&c.barMask) ||
       FAILED(c.device->CreateDescriptorHeap(&desc,IID_PPV_ARGS(&c.barRtv)))){
        c.barFailed=true;
        SHVI_LOG("overlay: light bar unavailable on this chain");
        return false;
    }
    c.device->CreateRenderTargetView(c.barMask,nullptr,c.barRtv->GetCPUDescriptorHandleForHeapStart());
    PortraitSrv(c,c.barCrop,barCropSlot);
    PortraitSrv(c,c.barMask,barMaskSlot);
    D3D12_HEAP_PROPERTIES heap{D3D12_HEAP_TYPE_READBACK};
    D3D12_RESOURCE_DESC buffer{};
    buffer.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
    buffer.Width=D3D12_TEXTURE_DATA_PITCH_ALIGNMENT;
    buffer.Height=buffer.DepthOrArraySize=buffer.MipLevels=buffer.SampleDesc.Count=1;
    buffer.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if(FAILED(c.device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&buffer,
                D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&c.barSamples.data))))
        SHVI_LOG("overlay: roof diagnostics unavailable");
    SHVI_LOG("overlay: light bar current-frame filter ready");
    return true;
}
void SkipLightBar(Chain& c){
    // Let the pending fence finish normally but never publish that old flash
    // after a portrait or an invalid projection interrupted detection.
    c.barSamples.projectedAt=0;
    AcquireSRWLockExclusive(&barLock);
    lampTime=0;
    ReleaseSRWLockExclusive(&barLock);
}
void EnhanceLightBar(Chain& c,ID3D12Resource* scene,D3D12_CPU_DESCRIPTOR_HANDLE rtv){
    if(!TryAcquireSRWLockShared(&barLock))return;
    const auto bar=projectedBar;
    ReleaseSRWLockShared(&barLock);
    // Keep the pattern bit on the readback key so switching modes invalidates old samples.
    const unsigned level=bar.level&~0x100u;
    if(!level)return ReadBar(c,0);
    if(level>3 || GetTickCount64()-bar.timestamp>120)return SkipLightBar(c);
    for(float f:{bar.x1,bar.y1,bar.x2,bar.y2})if(!(f>=0 && f<=1))return SkipLightBar(c);
    const float ax=bar.x1*c.width,ay=bar.y1*c.height,bx=bar.x2*c.width,by=bar.y2*c.height;
    const float radius=bar.radius*c.height;
    const float span=std::hypot(ax-bx,ay-by);
    if(!(radius>=1 && bar.radius<=.12f && span>=4 && span<=radius*20))return SkipLightBar(c);
    // Only local reflections close to the visible bar. Keep even close-ups
    // bounded. Never allocate a full-resolution intermediate or stall to resize.
    const float reach=std::min({radius*(1.f+2.f*level),.20f*c.height,
                               .5f*(maxBarWidth-std::abs(ax-bx))-2.f,
                               .5f*(maxBarHeight-std::abs(ay-by))-2.f});
    if(reach<radius*1.4f)return SkipLightBar(c);
    const UINT left=UINT(std::max(0.f,std::min(ax,bx)-reach));
    const UINT top=UINT(std::max(0.f,std::min(ay,by)-reach));
    const UINT right=std::min(c.width,UINT(std::ceil(std::max(ax,bx)+reach)));
    const UINT bottom=std::min(c.height,UINT(std::ceil(std::max(ay,by)+reach)));
    if(right<=left || bottom<=top || right-left>maxBarWidth || bottom-top>maxBarHeight ||
       !BarResources(c) || GetTickCount64()-bar.timestamp>120)return SkipLightBar(c);
    ReadBar(c,bar.level);
    const float constants[12]{ax-left,ay-top,bx-left,by-top,float(left),float(top),float(right-left),
                              float(bottom-top),radius,reach,float(level),(bar.level&0x100u)?1.f:0.f};
    D3D12_RESOURCE_BARRIER starts[]{
        Transition(scene,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE),
        Transition(c.barCrop,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST)};
    c.list->ResourceBarrier(2,starts);
    D3D12_TEXTURE_COPY_LOCATION dst{c.barCrop,D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
    D3D12_TEXTURE_COPY_LOCATION src{scene,D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
    D3D12_BOX box{left,top,0,right,bottom,1};
    c.list->CopyTextureRegion(&dst,0,0,0,&src,&box);
    D3D12_RESOURCE_BARRIER blit[]{
        Transition(scene,D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET),
        Transition(c.barCrop,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE),
        Transition(c.barMask,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET)};
    c.list->ResourceBarrier(3,blit);
    c.list->SetDescriptorHeaps(1,&c.srvHeap);
    c.list->SetGraphicsRootSignature(c.barRoot);
    c.list->SetGraphicsRootDescriptorTable(0,PortraitGpu(c,barCropSlot));
    c.list->SetGraphicsRootDescriptorTable(1,PortraitGpu(c,barCropSlot));
    c.list->SetGraphicsRoot32BitConstants(2,12,constants,0);
    c.list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    auto render=[&](ID3D12PipelineState* pipeline,D3D12_CPU_DESCRIPTOR_HANDLE output,D3D12_RECT rect){
        D3D12_VIEWPORT view{float(rect.left),float(rect.top),float(rect.right-rect.left),float(rect.bottom-rect.top),0,1};
        c.list->RSSetViewports(1,&view);
        c.list->RSSetScissorRects(1,&rect);
        c.list->OMSetRenderTargets(1,&output,FALSE,nullptr);
        c.list->SetPipelineState(pipeline);
        c.list->DrawInstanced(3,1,0,0);
    };
    render(c.barDetect,c.barRtv->GetCPUDescriptorHandleForHeapStart(),{0,0,16,1});
    auto toRead=Transition(c.barMask,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    c.list->ResourceBarrier(1,&toRead);
    c.list->SetGraphicsRootDescriptorTable(1,PortraitGpu(c,barMaskSlot));
    render(c.barEnhance,rtv,{LONG(left),LONG(top),LONG(right),LONG(bottom)});
    auto& s=c.barSamples;
    if(s.data && !s.pending) {
        auto copy=Transition(c.barMask,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_SOURCE);
        c.list->ResourceBarrier(1,&copy);
        D3D12_TEXTURE_COPY_LOCATION out{s.data,D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
        out.PlacedFootprint.Footprint={DXGI_FORMAT_R8G8B8A8_UNORM,16,1,1,D3D12_TEXTURE_DATA_PITCH_ALIGNMENT};
        D3D12_TEXTURE_COPY_LOCATION in{c.barMask,D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
        c.list->CopyTextureRegion(&out,0,0,0,&in,nullptr);
        std::swap(copy.Transition.StateBefore,copy.Transition.StateAfter);
        c.list->ResourceBarrier(1,&copy);
        s.pending=c.fenceLast+1;
        s.projectedAt=bar.timestamp;
        s.level=bar.level;s.radius=radius;s.span=span;
    }
}
