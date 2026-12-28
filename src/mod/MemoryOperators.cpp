// Use LeviLamina's unified allocation operators for every allocation made by
// this DLL. Without this translation unit the loader rejects native mods.
#define LL_MEMORY_OPERATORS
#include "ll/api/memory/MemoryOperators.h" // IWYU pragma: keep
