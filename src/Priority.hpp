#pragma once
#include <cstddef>
#include <initializer_list>
namespace undead
{
// Reorder only our own entries. Keep the relative order of other packs.
// The supplied stack is the transient merged view, never the saved pack list.
template<class Stack,class Kind,class Exchange>
int prioritize(Stack &stack,Kind kind,Exchange exchange,bool visuals,bool voices,bool front)
{
    int seen=0;
    for (size_t i=0;i<stack.size();)
    {
        int k=kind(stack[i]);
        if (!k) { ++i; continue; }
        if ((k==1 && !visuals) || (k==2 && !voices) || (seen&k))
        {
            for (size_t j=i;j+1<stack.size();++j) exchange(stack[j],stack[j+1]);
            stack.pop_back();
            continue;
        }
        seen|=k;
        ++i;
    }
    size_t placed=0;
    for (int k:{1,2,4})
    {
        if (!(seen&k)) continue;
        size_t target=front?placed:stack.size()-1-placed;
        for (size_t i=0;i<stack.size();++i)
            if (kind(stack[i])==k)
            {
                while (i>target) { exchange(stack[i],stack[i-1]); --i; }
                while (i<target) { exchange(stack[i],stack[i+1]); ++i; }
                break;
            }
        ++placed;
    }
    return seen;
}
}
