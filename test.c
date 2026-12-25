// SPDX-License-Identifier: BSD-2-Clause
// test.c: adb.c against a simulated host (and a second device) in steps of one microsecond
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>
#include "adb.h"
static ucontext_t host, dev; static uint32_t now; static int hl, dl, xl; static char st1[1 << 16];
static int skew = 100;                       // clock deviation of the host in percent
static int LINE(void) { return !(hl | dl | xl); }
int adb_line(void) { return LINE(); }
void adb_drive(int l) { dl = l; }
uint32_t adb_us(void) { swapcontext(&dev, &host); return now; }
static void tick(void) { now++; swapcontext(&host, &dev); }
static void w(int us) { for (int i = 0; i < us * skew / 100; i++) tick(); }
static void devmain(void) { adb_init(); for (;;) { adb_step(); adb_us(); } }
static void hbit(int b) { hl = 1; w(b ? 35 : 65); hl = 0; w(b ? 65 : 35); }
static int srq;
static void cmd(int c) { hl = 1; w(800); hl = 0; w(65); for (int i = 7; i >= 0; i--) hbit(c >> i & 1); hl = 1; w(65); hl = 0; int n = 0; w(2); while (!LINE() && n < 400) { tick(); n++; } srq = n > 100; }
static int xv = -1;                          // a second device answers with this value
static int talk(void) {                      // -1: no answer
	int n = 0, xt = 0, seq[36], k = 0; if (xv >= 0) { int bits[18]; bits[0] = 1; for (int i = 0; i < 16; i++) bits[i + 1] = xv >> (15 - i) & 1; bits[17] = 0; for (int i = 0; i < 18; i++) { seq[k++] = bits[i] ? 35 : 65; seq[k++] = bits[i] ? 65 : 35; } }
	int t0 = 0, last = 1, low = 0, bits = 0; unsigned v = 0; int idx = 0, left = 182;
	for (n = 0; n < 3500; n++) {
		if (xv >= 0) { if (--left == 0) { if (idx < k) { xl = !(idx & 1); left = seq[idx++]; } else xl = 0; } }
		tick(); int l = LINE();
		if (last && !l) t0 = n; if (!last && l) { low = n - t0; if (bits++ < 17) v = v << 1 | (low < 50); }
		if (bits >= 18) break; if (!bits && n > 300) return -1; last = l; (void)xt;
	}
	xl = 0; w(200); return bits == 18 ? (int)(v & 0xffff) : -2;
}
static void listen(int v) { w(200); hbit(1); for (int i = 15; i >= 0; i--) hbit(v >> i & 1); hl = 1; w(65); hl = 0; w(200); }
static int bad; static void ck(const char *s, int got, int want) { int ok = got == want; bad += !ok; printf("%s %-46s %x (expected %x)\n", ok ? "ok    " : "WRONG ", s, got, want); }
int main(void) {
	getcontext(&dev); dev.uc_stack.ss_sp = st1; dev.uc_stack.ss_size = sizeof st1; dev.uc_link = 0; makecontext(&dev, devmain, 0); tick();
	for (int s = 95; s <= 105; s += 5) {
		skew = s; printf("-- host clock %d %%\n", s); hl = 1; w(3200); hl = 0; w(500); w(500);
		cmd(0x2c); ck("Talk 0 without a key: silence", talk(), -1);
		cmd(0x2f); ck("Talk 3: handler 2", talk() & 0xf0ff, 0x6002);
		adb_put(0x12); cmd(0x3c); ck("SRQ when another device is asked", srq, 1); ck("  and no answer", talk(), -1);
		cmd(0x2c); ck("Talk 0: key 1 pressed", talk(), 0x12ff); cmd(0x3c); ck("no SRQ any more", srq, 0); talk();
		adb_put(0x92); adb_put(0x0c); cmd(0x2c); ck("two events together", talk(), 0x920c);
		adb_put(0x7f); adb_put(0xff); cmd(0x2c); ck("power key", talk(), 0x7f7f); cmd(0x2c); ck("  released", talk(), 0xffff);
		cmd(0x2a); listen(0x0005); cmd(0x2e); ck("LEDs written and read", talk(), 0xfffd);
		cmd(0x2b); listen(0x0003); cmd(0x2f); ck("handler 3 accepted", talk() & 0xff, 3);
		// second device at address 2: the one that notices the collision stays
		xv = 0x0002; cmd(0x2f); talk(); xv = -1; cmd(0x2b); listen(0x6efe); cmd(0x2f); ck("after a collision: stays at 2", talk() & 0xf000, 0x6000); 
		cmd(0x2b); listen(0x6efe); cmd(0x2f); ck("without a collision: moved, 2 is silent", talk(), -1); cmd(0xef); ck("  answers at 14", talk() & 0xf0ff, 0x6003);
		adb_put(0x24); cmd(0xec); ck("key at address 14", talk(), 0x24ff);
		adb_put(0x24); xv = 0x1212; cmd(0xec); talk(); xv = -1; cmd(0xec); ck("key not lost after a collision", talk(), 0x24ff);
		adb_put(0x24); cmd(0xe1); w(300); cmd(0xec); ck("Flush clears", talk(), -1);
		cmd(0x00); w(3000); cmd(0x2f); ck("SendReset: address 2, handler 2 again", talk() & 0xf0ff, 0x6002);
		for (int i = 0; i < 300; i++) if (!adb_put((uint8_t)i & 0x7e)) { ck("queue full at", i, 255); break; }
		adb_wake(300); { int n = 0; for (int i = 0; i < 4000; i++) { tick(); n += !LINE(); } ck("wake: low for about 300", n >= 295 && n <= 310, 1); }
		adb_move(5); w(50); adb_clear(); w(50); adb_put(1); cmd(0x5c); ck("address 5 set by hand", talk(), 0x01ff); adb_move(2); w(50);
		adb_quiet(1); adb_put(1); cmd(0x2c); ck("silent: no answer", talk(), -1); cmd(0x3c); ck("  no SRQ", srq, 0); talk(); adb_quiet(0); cmd(0x2c); ck("  audible again", talk(), 0x01ff);
		{ struct adb_log e; int n = 0; while (adb_log_get(&e)) n++; ck("log filled", n > 40, 1); }
		adb_clear(); cmd(0x2c); talk(); cmd(0x2c); ck("cleared", talk(), -1);
	}
	printf(bad ? "%d WRONG\n" : "all ok\n", bad); return !!bad;
}
