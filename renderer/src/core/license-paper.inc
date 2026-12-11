// Department-issued game artwork. All identifying print and the portrait are drawn separately.
static void DrawLicensePaper(ImDrawList* dl,float x,float y,float w,float h) {
    auto p=[&](float u,float v){return ImVec2(x+u*w,y+v*h);};
    const float radius=.035f*h;
    dl->AddRectFilled(p(0,0),p(1,1),IM_COL32(237,246,231,255),radius);
    dl->PushClipRect(p(.012f,.02f),p(.988f,.98f),true);
    // Fine offset curves suggest coastal contour lines on the printed paper.
    for(int band=0;band<3;++band) {
        const float base=.27f+band*.27f;
        const ImU32 color=band==1?IM_COL32(70,157,155,35):IM_COL32(185,111,136,40);
        for(int strand=0;strand<12;++strand) {
            ImVec2 points[65];
            for(int i=0;i<65;++i) {
                const float u=i/64.f;
                const float v=base+.006f*strand+.095f*sinf(7.f*u+band)+.04f*sinf(17.f*u+.065f*strand);
                points[i]=p(u,v);
            }
            dl->AddPolyline(points,65,color,0,(std::max)(.7f,h/650.f));
        }
    }
    // Sun and water seal in the header.
    const auto center=p(.94f,.094f);
    const float r=.049f*h;
    dl->AddCircleFilled(center,r,IM_COL32(190,144,42,255),40);
    dl->AddCircleFilled({center.x,center.y-r*.16f},r*.44f,IM_COL32(255,242,187,255),32);
    for(int i=0;i<3;++i) {
        const float span=r*(.7f-.10f*i), lineY=center.y+r*(.16f+.19f*i);
        dl->AddLine({center.x-span,lineY},{center.x+span,lineY},IM_COL32(255,242,187,255),h/240.f);
    }
    dl->PopClipRect();
    dl->AddRect(p(.008f,.012f),p(.992f,.988f),IM_COL32(102,153,142,185),radius,0,(std::max)(1.f,h/380.f));
}
