// Minimal host test shim for the RAM storage module only.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>
struct HostSerial {
    template <typename T> void print(T) {}
    template <typename T> void println(T) {}
};
inline HostSerial Serial;
