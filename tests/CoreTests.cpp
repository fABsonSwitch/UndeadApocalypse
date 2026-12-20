#include "Core.hpp"
#include <cstdlib>
using namespace undead;
void check(bool b)
{
    if (!b)
        std::abort();
}
int main()
{
    Config c;
    HordeState h;
    check(!h.begin(9, true, c));
    check(!h.begin(10, false, c));
    check(h.begin(10, true, c));
    check(!h.begin(10, true, c));
    check(!h.begin(19, true, c));
    check(h.begin(20, true, c));
    check(!h.begin(10, true, c));
    c.interval = 0;
    check(!h.begin(30, true, c));
    check(spawnBudget(90, c) == 10);
    check(spawnBudget(100, c) == 0);
    check(spawnBudget(0, c) == 24);
    for (uint64_t i = 0; i < 1000; ++i)
    {
        check(appearanceIndex(i, 3588) < 3588);
        check(appearanceIndex(i, 3588) == appearanceIndex(i, 3588));
    }
    bool threw = false;
    try
    {
        appearanceIndex(0, 0);
    }
    catch (const std::invalid_argument &)
    {
        threw = true;
    }
    check(threw);
}
