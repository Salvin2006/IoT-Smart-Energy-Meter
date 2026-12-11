#pragma once
#include <stdint.h>

typedef struct __attribute__((packed)) {
  uint32_t seq;
  float supplyCurrent;   // A RMS at supply end
} SupplyPacket;