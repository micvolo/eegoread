#pragma once
// Force-included into every simulator translation unit.
#ifndef EEGOREAD_SIM
#define EEGOREAD_SIM 1
#endif
#ifdef __cplusplus
#include <cassert>
#include <cstddef>
#include <cstdint>
#else
#include <assert.h>
#endif
#define SET_LOOP_TASK_STACK_SIZE(n)
