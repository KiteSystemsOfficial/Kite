#pragma once
#include "kernel/platform.h"
#include <stddef.h>
#include "gpu.h"
#include "link_port.h"
static U wifiPort;
static U accelerated;
#define MIB (1ULL<<20)
#define MMIO(addr) (*(volatile U *)(N)(addr))
#define RD(reg) ({ N _val; __asm__ volatile("mrs %0," #reg:"=r"(_val));_val; })
#define WR(reg,val) __asm__ volatile("msr " #reg ",%0"::"r"((N)(val)):"memory")
#define sync() __asm__ volatile("dsb sy; isb":::"memory")
#define fence() __asm__ volatile("dmb sy":::"memory")
#define BIOS_BASE 0x40400000ULL
#define MEM_END 0x58000000ULL // 384 MiB for Kite, followed by the guest area
#define SEED_PHYS 0x100000000ULL
#define MODEL_PHYS (SEED_PHYS+64*MIB)
#define DISPLAY 0x54000000ULL
#define WIDTH 2560
#define HEIGHT 1600
extern void *memcpy(void *,const void *,size_t);
extern void *memset(void *,int,size_t);
static inline void print(const char *s){while(*s)MMIO(0x09000000)=(Byte)*s++;}
static inline void trace(const char *s){print(s);print("\n");}
static inline void hex(N x){for(int j=60;j>=0;j-=4)MMIO(0x09000000)="0123456789abcdef"[(x>>j)&15];print(" ");}
static inline __attribute__((noreturn)) void halt(const char *s){trace(s);for(;;)__asm__ volatile("wfe");}
static inline N ticks(void){return RD(cntpct_el0);}
static inline N milliseconds(void){return ticks()/(RD(cntfrq_el0)/1000);}
