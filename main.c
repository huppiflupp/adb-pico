// SPDX-License-Identifier: BSD-2-Clause
// Pico as an ADB keyboard: GP2 data line, GP3 power-on line (both through a level shifter, only pulled or released), GP25 LED.
// Core 1 serves the ADB, core 0 takes lines from USB:  d HH / u HH press/release a key (hex) | p MS power-on line to ground for MS ms
// w US pull the data line for US µs (wake) | a H set the address | q 1/0 silent | l next entry of the log
// c clear the queue | s state | n levels of both lines | t self-test | b Pico into programming mode
#include <stdio.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/bootrom.h"
#include "hardware/timer.h"
#include "adb.h"
#define DATA 2
#define PSW 3
#define LED 25
int HOT adb_line(void) { return gpio_get(DATA); }
void HOT adb_drive(int low) { gpio_set_dir(DATA, low); }
uint32_t HOT adb_us(void) { return timer_hw->timerawl; }
static void core1(void) { for (;;) adb_step(); }
static void pin(int p) { gpio_init(p); gpio_put(p, 0); gpio_set_dir(p, GPIO_IN); gpio_disable_pulls(p); gpio_set_drive_strength(p, GPIO_DRIVE_STRENGTH_12MA); }
static void line(char *l) {
	unsigned long v = strtoul(l + 1, 0, l[0] == 'p' ? 10 : 16);
	switch (l[0]) {
	case 'd': case 'u': puts(v < 0x80 && adb_put((uint8_t)(v | (l[0] == 'u' ? 0x80 : 0))) ? "ok" : "full"); break;
	case 'p': if (v < 1 || v > 10000) { puts("error"); break; } gpio_set_dir(PSW, 1); sleep_ms(v); gpio_set_dir(PSW, 0); puts("ok"); break;
	case 'c': adb_clear(); puts("ok"); break;
	case 'w': if (v > 5000) { puts("error"); break; } adb_wake(strtoul(l + 1, 0, 10)); puts("ok"); break;
	case 'q': adb_quiet(v == 1); puts("ok"); break;
	case 'a': adb_move(v & 15); puts("ok"); break;
	case 'l': { static const char *N[] = { "?", "command", "sent", "collision", "listen", "reset", "srq", "wake", "broken", "low" }; struct adb_log e;
		if (adb_log_get(&e)) printf("%lu %02x %s %04x\n", e.us, e.cmd, N[e.what], e.val); else puts("-"); break; }
	case 'n': printf("data %d power-on %d\n", gpio_get(DATA), gpio_get(PSW)); break;
	case 's': printf("address %u handler %u waiting %u resets %lu commands %lu polls %lu sent %lu srq %lu collisions %lu listens %lu errors %lu last %02x\n", adb_stat.addr, adb_stat.handler, adb_waiting(),
		adb_stat.resets, adb_stat.cmds, adb_stat.polls, adb_stat.sent, adb_stat.srq, adb_stat.coll, adb_stat.listens, adb_stat.bad, adb_stat.lastcmd); break;
	case 't': {	// self-test with a bridge HV1-HV2 (no computer connected): pull each line, read both, measure the rise time
		int r0 = gpio_get(DATA) << 1 | gpio_get(PSW);
		gpio_set_dir(PSW, 1); sleep_ms(1); int r1 = gpio_get(DATA) << 1 | gpio_get(PSW);
		gpio_set_dir(PSW, 0); uint32_t a = adb_us(); while (!gpio_get(DATA) && adb_us() - a < 1000) ; a = adb_us() - a; sleep_ms(1);
		gpio_set_dir(DATA, 1); sleep_ms(1); int r2 = gpio_get(DATA) << 1 | gpio_get(PSW);
		gpio_set_dir(DATA, 0); uint32_t b = adb_us(); while (!gpio_get(PSW) && adb_us() - b < 1000) ; b = adb_us() - b;
		printf("idle %d%d power-on-pulled %d%d (+%lu us) data-pulled %d%d (+%lu us)\n", r0 >> 1, r0 & 1, r1 >> 1, r1 & 1, a, r2 >> 1, r2 & 1, b); break; }
	case 'b': puts("ok"); stdio_flush(); sleep_ms(50); reset_usb_boot(0, 0); break;
	default: puts("error");
	}
}
int main(void) {
	pin(DATA); pin(PSW); gpio_init(LED); gpio_set_dir(LED, 1);
	stdio_init_all(); adb_init(); multicore_launch_core1(core1);
	char l[32]; unsigned n = 0; uint32_t seen = 0;
	for (;;) {
		int c = getchar_timeout_us(20000);
		gpio_put(LED, adb_stat.cmds == seen ? (time_us_32() >> 20 & 1) : 1); seen = adb_stat.cmds;   // blinks without ADB traffic, steady with it
		if (c < 0) continue;
		if (c == '\n' || c == '\r') { l[n] = 0; if (n) line(l); n = 0; }
		else if (n < sizeof l - 1) l[n++] = (char)c;
	}
}
