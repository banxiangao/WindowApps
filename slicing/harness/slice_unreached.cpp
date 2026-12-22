#include <cstdio>
#include <cstdlib>
#include "slice_unreached.h"
void slice_unreached(const char *function)
{
    std::fprintf(stderr, "slice_unreached: %s\n", function);
    std::fflush(stderr);
    std::_Exit(86);
}
