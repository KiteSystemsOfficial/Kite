#pragma once
#include <stdint.h>
#define PACKET_CAP 1600u
typedef struct {uint32_t out,size,allowed;uint8_t bytes[PACKET_CAP];} Packet;
