// x,y,w,h are the existing MDT display in framebuffer pixels. On a narrow
// window reduce the casing alone so the records and controls stay put.
static void DrawTablet(ImDrawList* dl,float x,float y,float w,float h) {
    const float scale=(std::min)(h/648.f,x/35.f);
    if(!(scale>0.f && w>0.f))return;
    // All rings share a corner centre. Each stroke sits inside its outer
    // boundary, with a slight overlap to avoid seams at fractional DPI.
    auto ring=[&](float outer,float inner,ImU32 color,float drop=0.f){
        const float edge=outer*scale,dy=drop*scale;
        dl->AddRect({x-edge,y-edge+dy},{x+w+edge,y+h+edge+dy},color,
                    (22.f+outer)*scale,(outer-inner)*scale,ImDrawFlags_StrokeInside);
    };
    // Soft contact shadow, satin violet titanium rim and black cover glass.
    ring(41,23,IM_COL32(0,0,0,29),7);
    ring(37,22,IM_COL32(0,0,0,49),5);
    ring(34,20,IM_COL32(0,0,0,91),2);
    ring(33.5f,24,IM_COL32(65,60,82,255));
    ring(33,25,IM_COL32(145,141,167,255),-.6f);
    ring(31.9f,22,IM_COL32(78,74,100,255));
    ring(29.6f,21,IM_COL32(36,34,48,255));
    ring(28.8f,-.5f,IM_COL32(3,3,5,255));
    ring(1.2f,-.5f,IM_COL32(14,15,21,225));
    // Recessed camera on the short edge, with a small lens reflection.
    const ImVec2 lens{x-14.6f*scale,y+h*.5f};
    dl->AddCircleFilled(lens,6.5f*scale,IM_COL32(35,34,44,255));
    dl->AddCircleFilled(lens,5.5f*scale,IM_COL32(18,18,26,255));
    dl->AddCircleFilled(lens,3.2f*scale,IM_COL32(5,7,14,255));
    dl->AddCircleFilled({lens.x-scale,lens.y-1.4f*scale},.9f*scale,IM_COL32(86,94,127,185));
}
