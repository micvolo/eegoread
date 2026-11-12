#pragma once
// Force-included into every simulator translation unit.
#ifndef CROSSPOINT_SIM
#define CROSSPOINT_SIM 1
#endif
#ifdef __cplusplus
#include <cassert>
#include <cstddef>
#include <cstdint>
#else
#include <assert.h>
#endif
#define SET_LOOP_TASK_STACK_SIZE(n)
