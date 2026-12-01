#pragma once
#include <cstdint>

namespace hook {
bool install();
void remove();
bool installed();
uint64_t calls();
uint64_t assemblies();
uint64_t module_base();
}