#pragma once
#include <cstdint>

namespace hook {
bool install();
void remove();
bool installed();
uint64_t calls();
}