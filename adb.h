// SPDX-License-Identifier: BSD-2-Clause
// ADB device: keyboard. The part without hardware, so that test.c can run it on a PC against a simulated host.
#pragma once
#include <stdint.h>
#ifndef HOT
#define HOT
#endif
// provided by the environment
int adb_line(void);            // level of the data line
void adb_drive(int low);       // 1: pull to ground, 0: release
uint32_t adb_us(void);
struct adb_stat { volatile uint32_t resets, cmds, polls, sent, srq, coll, bad, listens; volatile uint8_t addr, handler, leds, lastcmd; };
extern struct adb_stat adb_stat;
void adb_init(void);
void adb_step(void);           // call for ever, on a core of its own
int adb_put(uint8_t code);     // key code, bit 7 = released; returns 0: queue full
unsigned adb_waiting(void);
void adb_clear(void);
void adb_wake(unsigned us);    // pull the data line for us µs while the bus is idle (asks the host for attention)
void adb_quiet(int on);         // 1: only listen, invisible for the host
void adb_move(uint8_t a);      // set our own address
// log: cmd = command byte, what = what happened, val = value
enum { L_CMD = 1, L_SENT, L_COLL, L_LISTEN, L_RESET, L_SRQ, L_WAKE, L_BAD, L_LOW };
struct adb_log { uint32_t us; uint8_t cmd, what; uint16_t val; };
int adb_log_get(struct adb_log *e);
