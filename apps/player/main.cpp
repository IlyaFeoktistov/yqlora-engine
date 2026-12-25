#include "yqlora/core/DiscreteGpu.hpp"
#include "yqlora/runtime/Player.hpp"

YQLORA_PREFER_DISCRETE_GPU()

int main(int argc, char** argv)
{
    return yqlora::runPlayer(argc, argv);
}
