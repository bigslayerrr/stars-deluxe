#pragma once
#include <cstdint>
namespace OneScreen {
// Only captured menu observations. Raw pad forwarding is a separate concern.
inline bool MenuPadFresh(bool seen,uint32_t now,uint32_t sample) {
    return seen && now-sample < 12u;
}
}
