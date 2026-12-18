#pragma once
inline constexpr int hudWidth86=400,hudHeight86=174;
struct Area77 {int l,t,r,b;};
struct Position77 {int x,y;};
constexpr Position77 place77(Area77 client,Area77 monitor,int margin,bool preview){
 int l=client.l>monitor.l?client.l:monitor.l,t=client.t>monitor.t?client.t:monitor.t;
 int r=client.r<monitor.r?client.r:monitor.r,b=client.b<monitor.b?client.b:monitor.b;
 if(r-l<hudWidth86||b-t<hudHeight86){l=monitor.l;r=monitor.r;t=monitor.t;b=monitor.b;}
 if(preview)return {l+(r-l-hudWidth86)/2,t+(b-t-hudHeight86)/2};
 int x=r-hudWidth86-margin,y=b-hudHeight86-margin;
 return {x<l?l:x,y<t?t:y};
}
