#include "internal/arch_interface.h"
#include "play.h"

__attribute__((noinline)) int hello_world()
{
    return hello_world_impl();
}
