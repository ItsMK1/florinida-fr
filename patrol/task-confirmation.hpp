#pragma once
// Bounded confirm-and-retry decision for one game write (today: putting a prisoner back in their seat).
// No natives: the caller passes the time and what it read, and keeps the state (so it survives hand-offs).
// An episode opens when the target is first missing. It ends on the same occupant's readback (confirmed)
// or after windowMs (expired), also when the target stayed reserved throughout. Writes go only to a free
// target, at least spacingMs apart, and the episode is charged once: on its first actual write.
namespace taskRetry {
constexpr unsigned long long windowMs=3000,spacingMs=500;
enum class Step { Wait, Write, Expired, Exhausted };
// Opens an episode if none is running. True when it just opened.
inline bool open(unsigned long long& until,unsigned long long& nextAt,bool& issued,unsigned long long now){
    if(until)return false;
    until=now+windowMs;nextAt=0;issued=false;
    return true;
}
// free: the target can be written now. budgetLeft: a new episode may still be charged.
// Exhausted: free, nothing written this episode and no budget left; give up without a write.
inline Step step(unsigned long long now,unsigned long long until,unsigned long long nextAt,bool issued,bool free,bool budgetLeft){
    if(now>=until)return Step::Expired;
    if(!free)return Step::Wait;
    if(!issued && !budgetLeft)return Step::Exhausted;
    return now>=nextAt?Step::Write:Step::Wait;
}
// Records a write. True for the episode's first one, the one to charge.
inline bool wrote(unsigned long long now,unsigned long long& nextAt,bool& issued){
    nextAt=now+spacingMs;
    const bool first=!issued;
    issued=true;
    return first;
}
inline void close(unsigned long long& until,unsigned long long& nextAt,bool& issued){until=nextAt=0;issued=false;}
}
