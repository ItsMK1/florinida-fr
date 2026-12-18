#pragma once
#include "state.hpp"
// Distinguish a lost owner from an attempted write that could not be verified.
// Never authorize writes to a stale pointer. A live unresolved owner is isolated;
// every subsequent acquisition still needs its own exact stock layout and rate.
enum class Restore63 { Restored, AlreadyStock, OwnerGone, Unresolved, WriteFailed };
struct Handoff63 {
 Handle isolated[16]{}; unsigned count=0; bool fatal=false;
 bool blocked(Handle h)const {for(unsigned i=0;i<count;++i)if(isolated[i]==h)return true;return false;}
 bool releaseVerified(Handle h){if(fatal)return false;for(unsigned i=0;i<count;++i)if(isolated[i]==h){isolated[i]=isolated[--count];isolated[count]={};return true;}return false;}
 bool finish(Handle h,Restore63 result){
  if(result==Restore63::WriteFailed){fatal=true;return false;}
  if(result!=Restore63::Unresolved||!h.valid()||blocked(h))return !fatal;
  if(count==16){fatal=true;return false;}
  isolated[count++]=h;return true;
 }
};
// The only conditions that allow rebinding an old live owner for a restore:
// same model, same original definition and payload, exact current applied bytes.
inline bool rebind63(bool sameModel,bool layoutValid,bool sameDef,bool samePayload,bool appliedExact){return sameModel&&layoutValid&&sameDef&&samePayload&&appliedExact;}
