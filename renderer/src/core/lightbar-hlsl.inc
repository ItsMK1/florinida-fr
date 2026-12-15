// Both passes sample the same pre-HUD pixels. The short strip is overwritten
// on every active frame and contains no colour history or animation clock.
constexpr char kBarHlsl[]=R"(
Texture2D<float4> scene : register(t0);
Texture2D<float4> mask : register(t1);
cbuffer Crop : register(b0) {
    float4 segment; // endpoints relative to the copied area
    float4 crop;    // screen origin and size in pixels
    float radius, reach, level, workLights;
};
float3 readScene(float2 p) {
    return scene.Load(int3(clamp(p,0,crop.zw-1),0)).rgb;
}
// RGBA in the intermediate mask means red, blue, amber/yellow and white.
// Separate amber from red by the green fraction above the blue floor.
// Use the same separation on dimmer reflections as on the lamp itself.
float4 colours(float3 c, bool source) {
    float redSpan=max(c.r-c.b,.001);
    float warm=smoothstep(.24*redSpan,.42*redSpan,c.g-c.b);
    float2 rb=c.rb-max(c.br,c.gg);
    float amber=min(c.r,c.g)-c.b;
    float hi=max(max(c.r,c.g),c.b),lo=min(min(c.r,c.g),c.b);
    float4 strength=float4(c.rb,c.r,lo);
    float4 saturation=float4(rb,amber,hi-lo);
    float4 intensity=source?smoothstep(float4(.62,.62,.65,.78),float4(.84,.84,.86,.90),strength)
                           :smoothstep(float4(.25,.25,.30,.68),float4(.53,.53,.56,.85),strength);
    float4 select=source?smoothstep(float4(.18,.18,.19,.05),float4(.36,.36,.34,.15),saturation)
                        :smoothstep(float4(.09,.09,.10,.05),float4(.24,.24,.25,.15),saturation);
    select.r*=1-warm;
    select.b*=warm*(1-smoothstep(.015,.09,c.g-c.r));
    select.a=1-select.a;
    return intensity*select;
}
// A white peak must clear both surrounding edges, including near-white
// bodywork below the lamp. Brightness alone admits sunlit roof panels.
float4 detect(float4 position : SV_Position) : SV_Target {
    float2 axis=segment.zw-segment.xy;
    float2 normal=normalize(float2(-axis.y,axis.x))*radius;
    float4 seen=0;
    [loop] for(int i=-5;i<=5;i++) {
        float2 center=segment.xy+axis*saturate(position.x/16.0+i*.019);
        float3 above=readScene(center+normal*1.35),below=readScene(center-normal*1.35);
        float4 background=max(colours(above,true),colours(below,true));
        float surround=max(max(above.r,above.g),max(below.r,below.g));
        surround=max(surround,max(above.b,below.b));
        [unroll] for(int j=-3;j<=3;j++) {
            float3 c=readScene(center+normal*(j*.30));
            float4 peak=saturate(colours(c,true)-background);
            peak.a*=smoothstep(.12,.28,min(c.r,min(c.g,c.b))-surround);
            seen+=peak;
        }
    }
    if(workLights>0) seen.rg=0;
    return smoothstep(1.0,4.0,seen);
}
// The detector strip gives confidence, not an image to stretch across the
// car. Take the hue and position from nearby bright pixels in this frame.
float4 glowTap(float2 p, float weight) {
    float3 c=saturate(readScene(p));
    return float4(c,1)*(weight*smoothstep(.70,.95,max(c.r,max(c.g,c.b))));
}
float3 glow(float3 c, float2 p, float4 on, float dist) {
    float value=max(c.r,max(c.g,c.b));
    float chroma=value-min(c.r,min(c.g,c.b));
    float dim=(1-smoothstep(.18,.52,value))*(1-smoothstep(.075,.20,chroma));
    dim*=1-smoothstep(radius+4,radius+6,dist);
    float3 halo=0;
    [branch] if(dim>0) {
        // Four pixels of optical glow at most, even on High. Only dark pixels
        // immediately around the bar need the neighbourhood reads.
        float4 light=0;
        float2 a=float2(1,0);
        [unroll] for(int i=0;i<4;i++) {
            float2 b=float2(-a.y,a.x);
            light+=glowTap(p+a,1)+glowTap(p+a+b,.9);
            light+=glowTap(p+2*a+b,.65)+glowTap(p+2*a-b,.65);
            light+=glowTap(p+2*a+2*b,.50)+glowTap(p+3*a,.45)+glowTap(p+4*a,.35);
            a=b;
        }
        float3 lamp=light.rgb/max(light.a,.0001);
        float4 kind=on*colours(lamp,true);
        float confidence=max(max(kind.r,kind.g),max(kind.b,kind.a*.30));
        halo=lamp*(dim*confidence*level*.11*light.a/(light.a+.5));
    }
    return halo;
}
float4 enhance(float4 position : SV_Position) : SV_Target {
    float2 p=position.xy-crop.xy;
    float2 axis=segment.zw-segment.xy;
    float t=saturate(dot(p-segment.xy,axis)/max(dot(axis,axis),.000001));
    float dist=length(p-(segment.xy+t*axis));
    if(dist>=reach) discard;
    // Blend adjacent detector cells instead of drawing their column edges.
    float cell=clamp(t*16-.5,0,15);
    int i=(int)cell;
    float4 on=lerp(mask.Load(int3(i,0,0)),mask.Load(int3(min(i+1,15),0,0)),
                   smoothstep(0,1,frac(cell)));
    [branch] if(!any(on>0)) discard;
    float3 c=readScene(p);
    // Low needs negative gain even on a clipped UNORM bulb. Suppress only
    // confirmed lamp pixels inside the housing, never the pavement or HUD.
    [branch] if(level<1.5) {
        float4 lamp=on*colours(c,true);
        float dim=max(max(lamp.r,lamp.g),max(lamp.b,lamp.a));
        dim*=1-smoothstep(.55*radius,.95*radius,dist);
        return float4(c*(1-.38*dim),1);
    }
    float3 halo=glow(c,p,on,dist);
    float4 local=on*colours(c,false);
    // White has no distinctive hue. Keep its gain tight to the bar so that
    // headlamps, paint, windows and signs below it stay at normal exposure.
    local.a*=1-smoothstep(.45*radius,(.70+.10*level)*radius,dist);
    if(!any(local>0) && !any(halo>0)) discard;
    float core=1-smoothstep(.55*radius,1.40*radius,dist);
    float fade=1-smoothstep(radius,reach,dist);
    // Add no white to saturated emitters. Their adjacent pixels show the glow.
    // Keep the full reflection radius on High while reserving headroom
    // in the lamp itself for already bright amber and white pixels.
    float intensity=min(level,2.65);
    float gain=max(local.r,local.g)*intensity*fade;
    float3 boost=max(c,0)*(.11+.06*core);
    // scRGB lights can exceed 1.0. Use proportional gain there, and leave
    // headroom for all three levels on UNORM targets.
#if LINEAR_PHOTO
    float3 warmGain=max(c,0)*.11;
    float3 whiteGain=max(c,0)*.09;
#else
    boost=min(boost,max(1-c,0)*.30);
    float3 warmGain=min(max(c,0)*.11,max(1-c,0)*.30);
    float3 whiteGain=max(1-c,0)*.30;
#endif
    return float4(c+halo+gain*boost+intensity*fade*(local.b*warmGain+local.a*whiteGain),1);
}
)";
