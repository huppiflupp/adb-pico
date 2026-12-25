// SPDX-License-Identifier: BSD-2-Clause
#include "adb.h"
struct adb_stat adb_stat;
static volatile uint8_t q[256];
static volatile uint32_t head, tail;           // head is written by the USB core only, tail by the ADB core only
static volatile uint32_t clear_to; static volatile uint8_t clear_req;
static uint8_t addr, handler, collided;
static uint32_t rnd = 0x2545F491;

int adb_put(uint8_t c) { if (head - tail >= 255) return 0; q[head & 255] = c; __sync_synchronize(); head++; return 1; }
unsigned adb_waiting(void) { return head - tail; }
void adb_clear(void) { clear_to = head; __sync_synchronize(); clear_req = 1; }
static void HOT defaults(void) { addr = 2; handler = 2; collided = 0; adb_stat.addr = addr; adb_stat.handler = handler; }
static struct adb_log lg[2048]; static volatile uint32_t lh, lt;
static void HOT note(uint8_t cmd, uint8_t what, uint16_t v) { if (lh - lt >= 2048) return; struct adb_log *e = &lg[lh & 2047]; e->us = adb_us(); e->cmd = cmd; e->what = what; e->val = v; __sync_synchronize(); lh++; }
int adb_log_get(struct adb_log *e) { if (lt == lh) return 0; *e = lg[lt & 2047]; __sync_synchronize(); lt++; return 1; }
static volatile uint32_t wake; static volatile uint8_t move;
void adb_wake(unsigned us) { wake = us; }
static volatile uint8_t quiet;
void adb_quiet(int on) { quiet = (uint8_t)on; }
void adb_move(uint8_t a) { move = a | 0x80; }
void adb_init(void) { adb_drive(0); defaults(); }

// waits until the line has the level; duration in µs, or -1 after max
static int HOT until(int level, uint32_t max) {
	uint32_t t0 = adb_us(), t;
	do { t = adb_us() - t0; if (adb_line() == level) return (int)t; } while (t < max);
	return -1;
}
static void HOT hold(uint32_t us) { uint32_t t0 = adb_us(); while (adb_us() - t0 < us) ; }
// a bit from the host: short low (35) = 1, long low (65) = 0
static int HOT rbit(void) {
	if (until(0, 130) < 0) return -1;
	int l = until(1, 130);
	return l < 0 ? -1 : l < 50;
}
// a bit of our own; -1: another device pulls while we have released the line
static int HOT wbit(int b) {
	uint32_t t0 = adb_us(), low = b ? 35 : 65;
	adb_drive(1); while (adb_us() - t0 < low) ;
	adb_drive(0); while (adb_us() - t0 < low + 5) ;   // rise time
	int r = 0;
	while (adb_us() - t0 < 100) if (!adb_line() && adb_us() - t0 < 92) { r = -1; break; }
	return r;
}
static int HOT talk(uint16_t v) {
	uint32_t t0 = adb_us();
	while (adb_us() - t0 < 180) if (!adb_line()) { collided = 1; adb_stat.coll++; note(adb_stat.lastcmd, L_COLL, 0); return -1; }  // somebody was faster
	if (wbit(1)) goto coll;
	for (int i = 15; i >= 0; i--) if (wbit(v >> i & 1)) goto coll;
	adb_drive(1); hold(65); adb_drive(0);
	adb_stat.sent++; note(adb_stat.lastcmd, L_SENT, v);
	return 0;
coll:
	adb_drive(0); collided = 1; adb_stat.coll++; note(adb_stat.lastcmd, L_COLL, 1);
	return -1;
}
static int32_t HOT listen(void) {
	if (until(0, 400) < 0 || until(1, 130) < 0) return -1;     // start bit
	uint32_t v = 0;
	for (int i = 0; i < 16; i++) { int b = rbit(); if (b < 0) return -1; v = v << 1 | (uint32_t)b; }
	until(0, 130); until(1, 130);                              // stop bit
	return (int32_t)v;
}
void HOT adb_step(void) {
	if (clear_req) { clear_req = 0; tail = clear_to; }
	if (move) { addr = move & 15; move = 0; adb_stat.addr = addr; }
	if (wake && adb_line()) {
		uint32_t t0 = adb_us(); while (adb_us() - t0 < 1500) if (!adb_line()) goto busy;   // only in a pause
		uint32_t w = wake; wake = 0; adb_drive(1); hold(w); adb_drive(0); note(0, L_WAKE, (uint16_t)w); hold(5);
	}
busy:
	if (adb_line()) { return; }
	int low = until(1, 4000);
	if (low < 0) { if (until(1, 1000000) >= 0) { adb_stat.resets++; note(0, L_RESET, 9999); defaults(); } return; }
	if (low >= 2000) { note(0, L_RESET, (uint16_t)low); adb_stat.resets++; defaults(); return; }
	if (low < 500 || low > 1100) { if (low > 1) note(0, L_LOW, (uint16_t)low); return; }                       // not an Attention
	uint32_t c = 0;
	for (int i = 0; i < 8; i++) { int b = rbit(); if (b < 0) { adb_stat.bad++; note((uint8_t)c, L_BAD, (uint16_t)i); return; } c = c << 1 | (uint32_t)b; }
	if (until(0, 130) < 0) { adb_stat.bad++; return; }          // stop bit begins
	int mine = !quiet && c >> 4 == addr, op = c >> 2 & 3, reg = c & 3, data = !quiet && head != tail;
	adb_stat.cmds++; adb_stat.lastcmd = (uint8_t)c;
	note((uint8_t)c, L_CMD, (uint16_t)data);
	if (op == 0 && reg == 0) { until(1, 5000); adb_stat.resets++; defaults(); return; }
	if (!mine) {
		if (data) { adb_stat.srq++; note((uint8_t)c, L_SRQ, 0); adb_drive(1); hold(290); adb_drive(0); }  // SRQ: extend the stop bit
		until(1, 400);
		return;
	}
	if (until(1, 400) < 0) return;
	if (op == 0) { if (reg == 1) tail = head; return; }         // Flush
	if (op == 3) {
		if (reg == 0) {
			adb_stat.polls++;
			if (!data) return;
			uint8_t a = q[tail & 255], b = 0xff; uint32_t n = 1;
			if ((a & 0x7f) == 0x7f) b = a;                      // power key: both bytes the same
			else if (head - tail > 1 && (q[(tail + 1) & 255] & 0x7f) != 0x7f) { b = q[(tail + 1) & 255]; n = 2; }
			if (!talk((uint16_t)(a << 8 | b))) tail += n;
		} else if (reg == 2) talk((uint16_t)(0xfff8 | (adb_stat.leds & 7)));
		else if (reg == 3) {
			rnd = rnd * 1664525u + 1013904223u + adb_us();
			if (!talk((uint16_t)(0x6000 | (rnd >> 20 & 0xf) << 8 | handler))) collided = 0;
		}
		return;
	}
	if (op == 2) {
		int32_t v = listen();
		if (v < 0) { adb_stat.bad++; return; }
		adb_stat.listens++; note(adb_stat.lastcmd, L_LISTEN, (uint16_t)v);
		if (reg == 2) adb_stat.leds = v & 7;
		else if (reg == 3) {
			uint8_t h = v & 0xff, a = v >> 8 & 0xf;
			if (h == 0x00) addr = a;
			else if (h == 0xfe) { if (!collided) addr = a; }
			else if (h == 2 || h == 3) handler = h;
			collided = 0; adb_stat.addr = addr; adb_stat.handler = handler;
		}
	}
}
