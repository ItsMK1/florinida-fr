#pragma once
// Bounded FIFO of foreground rising edges; independent of accepted game ticks.
struct Nav56 {
 unsigned mode=0, prior=0, head=0, count=0;
 bool armed=false;
 struct Event {unsigned direction; unsigned long long at;};
 Event queue[8]{};
 void reset(){mode=prior=head=count=0;armed=false;}
 void sample(unsigned m,bool focus,unsigned down,unsigned long long now){
  if(!m||!focus){reset();return;}
  if(!armed||mode!=m){reset();mode=m;prior=down;armed=true;return;}
  unsigned edge=down&~prior;prior=down;
  if(edge&&count<8){queue[(head+count)%8]={edge&1?1u:2u,now};++count;}
 }
 void expire(unsigned long long now){while(count&&now-queue[head].at>500){head=(head+1)%8;--count;}}
 unsigned take(unsigned m,unsigned long long now){if(mode!=m)return 0;expire(now);if(!count)return 0;unsigned e=queue[head].direction;head=(head+1)%8;--count;return e;}
};
constexpr unsigned long long switchDeadline56(unsigned long long deadline,unsigned long long ack,bool on,bool pending){
 auto earliest=ack+(on?30u:20u);return pending&&earliest<deadline?earliest:deadline;
}
