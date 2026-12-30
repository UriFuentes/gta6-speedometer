#pragma once

// The title's code is Win64 (Microsoft x64) code. Game function pointers and callbacks the
// game calls must use that calling convention, which GCC exposes as ms_abi.
#define PG_WIN64 __attribute__((ms_abi))
