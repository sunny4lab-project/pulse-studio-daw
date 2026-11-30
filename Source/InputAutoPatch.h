#pragma once
#include <vector>

namespace pulse {
// Returns a free hardware input index only for fully unassigned mono channels.
// Existing L/R assignments reserve their slots, and never appear in the plan.
inline std::vector<int> planInputAutoPatch(const std::vector<int>& left,
                                           const std::vector<int>& right,
                                           int availableInputs) {
 std::vector<int> plan(left.size(),-1);
 if(left.size()!=right.size()||availableInputs<=0)return plan;
 std::vector<bool> reserved((size_t)availableInputs,false);
 for(size_t i=0;i<left.size();++i){
  if(left[i]>=0&&left[i]<availableInputs)reserved[(size_t)left[i]]=true;
  if(right[i]>=0&&right[i]<availableInputs)reserved[(size_t)right[i]]=true;
 }
 int next=0;
 for(size_t i=0;i<left.size();++i){
  if(left[i]>=0||right[i]>=0)continue;
  while(next<availableInputs&&reserved[(size_t)next])++next;
  if(next==availableInputs)break;
  plan[i]=next;reserved[(size_t)next]=true;++next;
 }
 return plan;
}
}
