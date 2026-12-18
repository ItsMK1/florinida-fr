#pragma once
// Requested bank gating rhythms; factory emitter animations still determine visible output.
// Bank bits: A=1, B=2, auxiliary=4. No catch-up pulses.
struct BankPulse { unsigned mask, ms; };
struct BankPattern { unsigned flashes, on, gap, rest; const char* name; };
static constexpr BankPattern bankPatterns[]={{2,200,100,250,"Double 80"},{3,150,100,350,"Triple 60"},{4,125,100,200,"Quad 60"},{1,500,0,500,"Slow Alternate"}};
static constexpr unsigned bankStepCount(unsigned preset,unsigned cycles){return 4*bankPatterns[preset-1].flashes*cycles;}
static constexpr BankPulse bankPulse(unsigned preset,unsigned step,bool auxiliary){
 const auto p=bankPatterns[preset-1];unsigned n=2*p.flashes, i=step%n, bank=(step/n)%2?2:1;
 if(i%2)return {0,i==n-1?p.rest:p.gap};
 return {bank|((auxiliary&&i==n-2)?4u:0u),p.on};
}
