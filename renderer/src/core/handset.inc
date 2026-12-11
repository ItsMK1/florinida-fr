// Original handheld housing. Dimensions use the same 450 x 1120 grid as the radio display.
void DrawHandset(ImDrawList* dl,float x,float y,float w,float h) {
    auto p=[&](float u,float v){return ImVec2(x+u*w/450.f,y+v*h/1120.f);};
    auto box=[&](float l,float t,float r,float b,ImU32 color,float radius){
        dl->AddRectFilled(p(l,t),p(r,b),color,radius*w/450.f);
    };
    constexpr auto rubber=IM_COL32(32,37,40,255),edge=IM_COL32(74,80,82,255),
        shadow=IM_COL32(15,19,21,255),metal=IM_COL32(90,95,95,255);
    // Antenna and weather seal, two rotary controls, and the recessed orange emergency key.
    box(53,12,90,276,shadow,17);box(58,16,83,268,rubber,12);
    for(int y0=217;y0<267;y0+=9) box(51,float(y0),92,float(y0+4),edge,2);
    box(40,266,102,317,shadow,9);
    for(float k:{190.f,301.f}) {
        box(k,252,k+58,315,shadow,12);box(k+4,251,k+54,294,edge,10);
        for(int i=0;i<5;++i) box(k+6+9*i,260,k+9+9*i,291,rubber,1);
        box(k+25,253,k+31,261,IM_COL32(205,209,196,255),2);
    }
    box(379,283,411,319,IM_COL32(210,100,36,255),6);
    box(32,309,418,1111,shadow,38);box(36,306,414,1102,edge,35);
    box(41,311,409,1098,rubber,30);
    box(24,422,44,552,shadow,7);box(26,432,39,542,edge,5);
    for(int y0=452;y0<525;y0+=10) box(26,float(y0),37,float(y0+3),rubber,1);
    box(39,321,411,450,IM_COL32(47,54,57,255),23);
    for(int row=0;row<7;++row) {
        float inset=float(abs(3-row))*5.f;
        box(112+inset,338.f+row*12,339-inset,344.f+row*12,shadow,3);
        box(115+inset,344.f+row*12,336-inset,345.f+row*12,metal,1);
    }
    box(351,351,365,357,IM_COL32(125,198,151,255),3);
    box(70,450,379,983,shadow,17);box(77,457,372,977,edge,11);box(81,461,368,972,shadow,8);
    box(145,994,304,1031,shadow,13);box(151,997,298,1026,edge,12);
    box(197,1009,252,1013,IM_COL32(159,174,174,255),2);
    for(int i=0;i<4;++i) box(116.f+i*4,1048.f+i*9,334.f-i*4,1051.f+i*9,shadow,2);
    for(auto side:{57.f,393.f}) for(auto top:{331.f,1070.f}) {
        dl->AddCircleFilled(p(side,top),5*w/450.f,shadow);
        dl->AddLine(p(side-2,top+2),p(side+2,top-2),edge,w/450.f);
    }
}
