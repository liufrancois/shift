// Copyright Liu FRANÇOIS 
// Date: 19 September 2025
// License: MIT (see LICENSE.md)

#include <metal_stdlib>
using namespace metal;

kernel void shift(device long* naxesIn    [[buffer(0)]],
                  device float* cubeIn    [[buffer(1)]],
                  device float* result    [[buffer(2)]],
                  device float* bzeroIn   [[buffer(3)]],
                  constant long& nelementIn [[buffer(4)]],
                  uint index              [[thread_position_in_grid]])
{
    uint prev = (index + nelementIn - 1) % nelementIn;
    result[index] = cubeIn[prev] - bzeroIn[0];
}

kernel void shift2(device long* naxesIn    [[buffer(0)]],
                  device float* cubeIn    [[buffer(1)]],
                  device float* result    [[buffer(2)]],
                  constant long& nelementIn [[buffer(3)]],
                  uint index              [[thread_position_in_grid]])
{
    uint prev = (index + nelementIn - 1) % nelementIn;
    result[index] = cubeIn[index] - cubeIn[prev];
}